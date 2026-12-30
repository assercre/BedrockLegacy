// Run only scheduled block updates and block entities in the band just outside
// the server's simulation offsets. Do not touch mLastTick: unloaded entities,
// mob spawns, random ticks and gateway queues must retain vanilla semantics.
using LazyKey=std::array<int,3>;
// Ephemeral server areas. Persist only ownership records so an interrupted
// session can remove its own named areas on the next world load.
struct PortalArea {
    int radius;
    uint64_t until,nonce=0;
    bool java;
    unsigned attempts=0;
};
static std::map<LazyKey,PortalArea> tickets;
static std::string const ticketKey="BedrockLegacy:temporary-areas:v1";
static uint64_t lastAreaTick=0;
static std::string ticketWorld;
static std::string areaName(uint64_t nonce){return "blwk_"+std::to_string(nonce);}
static bool areaCommand(Level& level,int d,std::string const& command){
    ServerCommandOrigin origin("BedrockLegacy",static_cast<ServerLevel&>(level),CommandPermissionLevel::GameDirectors,DimensionType(d));
    auto result=ll::command::CommandRegistrar::getServerInstance().executeCommand(command,origin);
    return result.mSuccessCount>0;
}
static void saveAreas(Level& level){
    auto& db=level.getLevelStorage();
    if(db.isShuttingDown())return;
    Config rows=Config::array();
    for(auto& [key,t]:tickets)if(t.nonce)rows.push_back({key[0],t.nonce});
    if(rows.empty())db.deleteData(ticketKey,gateCategory);
    else db.saveData(ticketKey,rows.dump(),gateCategory);
}
static void restoreAreas(Level& level){
    tickets.clear();
    auto& db=level.getLevelStorage();
    lastAreaTick=level.getCurrentTick().tickID;
    ticketWorld=db.getFullPath().value;
    std::string data;
    if(!db.loadData(ticketKey,data,gateCategory) || data.size()>2048)return;
    auto rows=Config::parse(data,nullptr,false);
    if(!rows.is_array() || rows.size()>10)return;
    for(auto& row:rows){
        if(!row.is_array() || row.size()!=2 || !row[0].is_number_unsigned() ||
           row[0].get<uint64_t>()>2 || !row[1].is_number_unsigned())continue;
        auto nonce=row[1].get<uint64_t>();
        if(nonce)areaCommand(level,row[0].get<int>(),"tickingarea remove "+areaName(nonce));
    }
    saveAreas(level);
}
static void requestArea(Level& level,int d,BlockPos exit,int radius,int duration,bool java){
    if(level.isClientSide() || d<0 || d>2 || exit.x< -29999900 || exit.x>29999900 ||
       exit.z< -29999900 || exit.z>29999900)return;
    auto now=level.getCurrentTick().tickID;
    ChunkPos cp(exit);
    LazyKey key{d,cp.x,cp.z};
    auto it=tickets.find(key);
    if(it!=tickets.end()){
        auto& t=it->second;
        if(t.attempts && !t.nonce && now<t.until)return;
        // An arriving portal may supersede a smaller pearl area.
        if(radius>t.radius && t.nonce){
            if(!areaCommand(level,d,"tickingarea remove "+areaName(t.nonce)))return;
            t.nonce=0;
        }
        t.radius=std::max(t.radius,radius);
        t.until=std::max(t.until,now+duration);
        t.java|=java;
        return;
    }
    if(tickets.size()>=10)return;
    tickets.emplace(key,PortalArea{radius,now+duration,0,java});
}
static void portalTicket(Level& level,int d,BlockPos exit){
    requestArea(level,d,exit,1,300,true);
}
static void areaStep(Level& level,std::set<LazyKey>& cells,bool stop=false){
    const auto now=level.getCurrentTick().tickID;
    lastAreaTick=now;
    bool changed=false;
    for(auto it=tickets.begin();it!=tickets.end();){
        auto cur=it++;
        auto [d,x,z]=cur->first;
        auto& t=cur->second;
        if(stop || now>=t.until || !enabled(t.java?Feature::javaWeakLoading:Feature::riderPortal)){
            if(t.nonce){
                bool removed=areaCommand(level,d,"tickingarea remove "+areaName(t.nonce));
                if(!removed && ++t.attempts<4){t.until=now;continue;}
                note("Weak | release "+areaName(t.nonce)+" ok="+std::to_string(removed));
                changed=true;
            }
            tickets.erase(cur);
            continue;
        }
        if(!t.nonce){
            if(t.attempts)continue;
            auto nonce=mce::UUID::random().a;
            if(!nonce)continue;
            auto corner=[](int cx,int cz){return std::to_string(cx*16)+" 64 "+std::to_string(cz*16);};
            auto cmd="tickingarea add "+corner(x-t.radius,z-t.radius)+" "+corner(x+t.radius,z+t.radius)+" "+areaName(nonce)+" true";
            if(!areaCommand(level,d,cmd)){
                note("Weak | area unavailable, keep vanilla loading");
                ++t.attempts;t.until=now+40;continue;
            }
            t.nonce=nonce;
            changed=true;
            note("Weak | open "+areaName(nonce)+" d="+std::to_string(d)+" at "+std::to_string(x)+","+std::to_string(z)+" radius="+std::to_string(t.radius));
        }
        if(t.java){
            int r=t.radius+1;
            for(int i=-r;i<=r;++i){
                cells.insert({d,x+i,z-r});cells.insert({d,x+i,z+r});
                cells.insert({d,x-r,z+i});cells.insert({d,x+r,z+i});
            }
        }
    }
    if(changed)saveAreas(level);
}

static void tickLazy(Level& level,std::set<LazyKey>& cells){
    auto const tick=level.getCurrentTick();
    auto radius=level.getChunkTickRange();
    auto const& offsets=level.getTickingOffsets();
    if(!radius || radius>64 || offsets.empty() || offsets.size()>20000)return;
    static std::vector<ChunkPos> inside,edge;
    if(inside!=offsets){
        inside=offsets;
        edge.clear();
        std::set<std::pair<int,int>> band;
        for(auto const& c:inside)
            for(int x=c.x-1;x<=c.x+1;++x)for(int z=c.z-1;z<=c.z+1;++z)band.emplace(x,z);
        for(auto const& c:inside)band.erase({c.x,c.z});
        for(auto [x,z]:band)edge.emplace_back(x,z);
    }
    std::set<LazyKey> centers;
    level.forEachPlayer([&](Player& p){
        auto c=ChunkPos(p.getPosition());
        int d=int(p.getDimensionId());
        if(d>=0 && d<=2 && centers.insert({d,c.x,c.z}).second)
            for(auto off:edge)cells.insert({d,c.x+off.x,c.z+off.z});
        return true;
    });
    // Exclude overlap with another player's active area, including on the
    // first tick after a teleport when the chunk's previous tick is stale.
    for(auto [d,x,z]:centers)
        for(auto const& o:inside)cells.erase({d,x+o.x,z+o.z});
    // A pearl may sit on the perimeter of another ticket. An entity area
    // wins even during its first tick, before mLastTick has been refreshed.
    for(auto const& [k,t]:tickets)if(t.nonce){
        for(int x=-t.radius;x<=t.radius;++x)for(int z=-t.radius;z<=t.radius;++z)
            cells.erase({k[0],k[1]+x,k[2]+z});
    }
    for(auto [d,x,z]:cells){
        auto dim=level.getDimension(d).lock();
        if(!dim)continue;
        auto& r=dim->getBlockSourceFromMainChunkSource();
        auto* c=r.getChunk(ChunkPos(x,z));
        if(!c || c->mLoadState->load()!=ChunkState::Loaded ||
           exitTicked(tick.tickID,c->mLastTick->tickID))continue;
        if(c->mTickQueue.get())c->getTickQueue().tickPendingTicks(r,tick,100,false);
        c->tickBlockEntities(r);
    }
}
