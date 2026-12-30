// Included in Machines.h. Watch a normal expansion, then re-check both moved
// blocks before producing output. Never keep an engine pointer to a moving block.
using AirKey=std::array<int,4>;
struct AirJob {
    int dx,dz;
    std::string sample;
    Feature mode;
    int waiting;
    int sleep=0;
    bool lower=false;
    uint64_t watchPortalUntil=0;
    // Absent on old sources. Never persist a game pointer or block-entity data.
    std::optional<uint16_t> sampleData;
    bool delayedPortal=false;
    // Bound on a confirmed stroke. Pre-existing generators stay immediate.
    bool pistonRecovery=false;
};
static std::map<AirKey,AirJob> airJobs;
static LevelStorage* airStorage=nullptr;
static const std::string airKey="BedrockLegacy:air-sources:v1";
static constexpr size_t airLimit=128;
static void resetAir(){airJobs.clear();airStorage=nullptr;}
static void saveAir(LevelStorage& db){
    if(db.isShuttingDown())return;
    Config list=Config::array();
    for(auto const& [k,s]:airJobs){
        if(s.waiting || s.mode!=Feature::infiniteBlock)continue;
        Config row=Config::array({k[0],k[1],k[2],k[3],s.dx,s.dz,s.sample,s.lower});
        if(s.sampleData)row.push_back(*s.sampleData);
        else if(s.pistonRecovery)row.push_back(nullptr);
        if(s.pistonRecovery)row.push_back(true);
        list.push_back(std::move(row));
    }
    if(list.empty())db.deleteData(airKey,gateCategory);
    else db.saveData(airKey,list.dump(),gateCategory);
}
static void syncAir(Level& level){
    static std::string world;
    static uint64_t previous=0;
    auto& db=level.getLevelStorage();
    auto const& name=db.getFullPath().value;
    auto tick=level.getCurrentTick().tickID;
    bool reload=airStorage!=&db || name!=world || tick<previous;
    previous=tick;
    if(!reload)return;
    resetAir();airStorage=&db;world=name;
    std::string text;
    if(!db.loadData(airKey,text,gateCategory) || text.size()>65536)return;
    auto list=Config::parse(text,nullptr,false);
    if(!list.is_array() || list.size()>airLimit)return;
    for(auto const& a:list){
        if(!a.is_array() || a.size()<7 || a.size()>10 || !a[6].is_string() || (a.size()>=8 && !a[7].is_boolean()))continue;
        if(!std::all_of(a.begin(),a.begin()+6,[](Config const& v){
            return v.is_number_integer() && std::abs(v.get<double>())<=30000000;
        }))continue;
        int id=a[0].get<int>(),y=a[2].get<int>(),dx=a[4].get<int>(),dz=a[5].get<int>();
        if(id<0 || id>2 || y< -64 || y>318 || std::abs(dx)+std::abs(dz)!=1)continue;
        std::string sample=a[6].get<std::string>();
        if(sample.size()>128 || !copyable(sample))continue;
        AirKey key{id,a[1].get<int>(),y,a[3].get<int>()};
        AirJob job{dx,dz,sample,Feature::infiniteBlock,0,4,a.size()>=8 && a[7].get<bool>()};
        if(a.size()==10){
            if(!a[9].is_boolean() || !a[9].get<bool>())continue;
            job.pistonRecovery=true;
        }
        if(a.size()>=9 && !(job.pistonRecovery && a[8].is_null())){
            if(!a[8].is_number_integer() || a[8].get<double>()<0 || a[8].get<double>()>65535)continue;
            job.sampleData=a[8].get<uint16_t>();
        }
        airJobs.emplace(key,std::move(job));
    }
    if(enabled(Feature::diagnostics) && !airJobs.empty())note("Air | restored "+std::to_string(airJobs.size()));
}
static bool validSample(BlockSource& r,BlockPos const& pos,Block const& b){
    return copyable(b.getTypeName()) && !r.getBlockEntity(pos) &&
           b.getBlockType().mBlockEntityType==BlockActorType::Undefined;
}
// Only re-create an ordinary palette state that round-trips exactly. Blocks
// with inventories, ticking components or a different ID are never replayed.
static Block const* snapshotBlock(std::string const& name,uint16_t data){
    auto* base=lookup(name.c_str());
    if(!base || base->getTypeName()!=name ||
       base->getBlockType().mBlockEntityType!=BlockActorType::Undefined)return nullptr;
    // getData() identifies a modern permutation, not the legacy item damage.
    // Resolve by matching a registered state. Never index with untrusted data.
    if(base->getData()==data)return base;
    Block const* result=nullptr;
    base->getBlockType().forEachBlockPermutation([&](Block const& state){
        if(state.getData()!=data || state.getTypeName()!=name)return true;
        result=&state;return false;
    });
    return result;
}
static void startAir(BlockSource& r,BlockPos const& p,BlockPos const& d,auto const& attached,auto const& broken){
    if(d.y!=0 || attached.size()!=2 || broken.size()!=2)return;
    auto base=offset(p,d),anchor=offset(p,d,2),out=offset(p,d,3);
    auto sample=base,upper=anchor;
    ++sample.y;++upper.y;
    auto pair=[](auto const& list,auto const& a,auto const& b){
        return (samePos(list.front(),a) && samePos(list.back(),b)) ||
               (samePos(list.front(),b) && samePos(list.back(),a));
    };
    bool lower=pair(attached,base,offset(base,{0,-1,0}));
    if(lower){
        // Compact generator: the slime is above the sample. The two
        // liquids touch the lower half of the tall plant from opposite sides.
        --anchor.y;--out.y;--upper.y;
        sample.y-=2;
        auto left=offset(anchor,{d.z,0,-d.x}),right=offset(anchor,{-d.z,0,d.x});
        auto liquid=[&](BlockPos q,std::string_view a,std::string_view b){
            if(!r.areChunksFullyLoaded(q,0))return false;
            auto const& n=r.getBlock(q).getTypeName();
            return n==a || n==b;
        };
        if(!liquid(left,"minecraft:water","minecraft:flowing_water"))std::swap(left,right);
        if(!liquid(left,"minecraft:water","minecraft:flowing_water") ||
           !liquid(right,"minecraft:lava","minecraft:flowing_lava") ||
           (right.x>>4)!=(p.x>>4) || (right.z>>4)!=(p.z>>4))return;
    }
    if(!pair(attached,base,sample) || !pair(broken,anchor,upper) || !slimeAt(r,base))return;
    auto const& twin=r.getBlock(anchor).getTypeName();
    if(!isTwin(twin) || twin!=r.getBlock(upper).getTypeName() || !r.areChunksFullyLoaded(out,0))return;
    auto const& seed=r.getBlock(sample);
    if(!validSample(r,sample,seed) || r.getBlockEntity(out))return;
    auto const& target=r.getBlock(out);
    auto const& name=target.getTypeName();
    Feature mode;
    if(lower && !target.isAir())return;
    bool watch=target.isAir() && !lower && enabled(Feature::portalBlock);
    if(target.isAir())mode=watch && !enabled(Feature::infiniteBlock)?Feature::portalBlock:Feature::infiniteBlock;
    else if(name=="minecraft:bedrock")mode=Feature::airBedrock;
    else if(name=="minecraft:portal")mode=Feature::portalBlock;
    else return;
    int id=int(r.getDimensionId());
    auto& level=r.getLevel();
    if(!enabled(mode) || id<0 || id>2 || level.getLevelStorage().isShuttingDown())return;
    syncAir(level);
    AirKey key{id,anchor.x,anchor.y,anchor.z};
    // A confirmed two-block plant/door at the anchor proves any old source
    // at that position has been dismantled, even if its toggle is now off.
    auto old=airJobs.find(key);
    if(old!=airJobs.end()){
        if(old->second.waiting)return;
        airJobs.erase(old);
        saveAir(level.getLevelStorage());
    }
    // A full set of saved sources must never consume the one-shot allowance.
    if(airJobs.size()>=airLimit){
        bool generator=mode==Feature::infiniteBlock;
        auto count=std::count_if(airJobs.begin(),airJobs.end(),[&](auto const& e){
            return (e.second.mode==Feature::infiniteBlock)==generator;
        });
        if(count>=airLimit)return;
    }
    AirJob job{d.x,d.z,seed.getTypeName(),mode,16,0,lower,watch?level.getCurrentTick().tickID+1:0};
    // With only portal collection selected, an empty destination cannot be
    // consumed by the continuous generator. Arm a bounded first-tick capture.
    job.delayedPortal=watch && mode==Feature::portalBlock && enabled(Feature::detachedBlock);
    airJobs.emplace(key,std::move(job));
    if(enabled(Feature::diagnostics))note("Air | armed "+coords(out)+" "+name);
}
static void oneShot(BlockSource& r,BlockPos const& out,BlockPos const& drop,Feature mode){
    auto* air=lookup("minecraft:air");
    if(!air || !air->isAir() || r.getBlockEntity(out))return;
    auto const& b=r.getBlock(out);
    if(mode==Feature::airBedrock && b.getTypeName()=="minecraft:bedrock"){
        if(r.setBlockAndRetainCompatibleBlockActor(out,*air,3) && enabled(Feature::diagnostics))
            note("Air | cleared bedrock "+coords(out));
    }else if(mode==Feature::portalBlock && b.getTypeName()=="minecraft:portal"){
        ItemStack item;
        item.reinit(b,1);
        if(item.isNull() || item.getTypeName()!="minecraft:portal"){
            note("Air | portal item unavailable, skipped");return;
        }
        Vec3 pos(drop.x+.5f,drop.y+1.25f,drop.z+.5f);
        auto* entity=r.getLevel().getSpawner().spawnItem(r,item,nullptr,pos,10);
        if(!entity){note("Air | portal drop failed");return;}
        // A random horizontal toss can clear the piston on a suspended rig.
        // Keep gravity, pickup delay and any subsequent movement by the world.
        entity->lerpMotion(Vec3(0.f,0.f,0.f));
        if(r.getBlock(out).getTypeName()!="minecraft:portal" ||
           !r.setBlockAndRetainCompatibleBlockActor(out,*air,3)){
            entity->remove();return;
        }
        if(enabled(Feature::diagnostics))note("Air | dropped "+item.getTypeName()+" at "+coords(drop));
    }
}
static void airStep(Level& level){
    if(level.isClientSide() || level.getLevelStorage().isShuttingDown())return;
    syncAir(level);
    bool dirty=false;
    for(auto it=airJobs.begin();it!=airJobs.end();){
        auto cur=it++;
        auto const& k=cur->first;
        auto& s=cur->second;
        if(!enabled(s.mode)){
            if(s.waiting || s.delayedPortal)airJobs.erase(cur);
            continue;
        }
        if(s.sleep>0){--s.sleep;continue;}
        auto dimension=level.getDimension(k[0]).lock();
        if(!dimension){if(s.waiting || s.delayedPortal)airJobs.erase(cur);else s.sleep=19;continue;}
        auto& r=dimension->getBlockSourceFromMainChunkSource();
        BlockPos a{k[1],k[2],k[3]},sample{a.x,a.y+1,a.z},out{a.x+s.dx,a.y,a.z+s.dz};
        if(!r.areChunksFullyLoaded(a,0) || !r.areChunksFullyLoaded(out,0)){
            if(s.waiting || s.delayedPortal)airJobs.erase(cur);else s.sleep=19;
            continue;
        }
        if(s.watchPortalUntil && !s.delayedPortal){
            // A frame may ignite on the first scheduled update following
            // expansion. Bind the observed cell only during that window.
            auto t=level.getCurrentTick().tickID;
            if(t<=s.watchPortalUntil && enabled(Feature::portalBlock) &&
               r.getBlock(out).getTypeName()=="minecraft:portal"){
                s.mode=Feature::portalBlock;s.watchPortalUntil=0;
                if(enabled(Feature::diagnostics))note("Air | captured portal "+coords(out));
            }else if(t>=s.watchPortalUntil){
                s.watchPortalUntil=0;
                if(s.mode==Feature::portalBlock){airJobs.erase(cur);continue;}
            }else continue;
        }
        if(s.lower)std::swap(a,sample);
        // Only a successful move with BOTH blocks in place may bind a source.
        // From then on the slime is the off switch. A detached sample position
        // is not read, written, or used to copy a later replacement.
        bool anchor=slimeAt(r,a);
        if(!s.waiting && !anchor){
            if(enabled(Feature::diagnostics))note("Air | removed "+coords(out));
            airJobs.erase(cur);dirty=true;continue;
        }
        if(s.delayedPortal && !s.waiting){
            if(!enabled(Feature::detachedBlock) || level.getCurrentTick().tickID>s.watchPortalUntil){
                airJobs.erase(cur);continue;
            }
            auto const& cell=r.getBlock(out);
            if(cell.isAir())continue;
            if(cell.getTypeName()=="minecraft:portal"){
                BlockPos drop{a.x-2*s.dx,a.y,a.z-2*s.dz};
                oneShot(r,out,drop,Feature::portalBlock);
            }
            airJobs.erase(cur);continue;
        }
        Block const* seed=nullptr;
        if(s.sampleData){
            if(!enabled(Feature::detachedBlock))continue;
            seed=snapshotBlock(s.sample,*s.sampleData);
            if(!seed){s.sleep=19;continue;}
        }else{
            auto const& physical=r.getBlock(sample);
            if(anchor && physical.getTypeName()==s.sample && validSample(r,sample,physical))seed=&physical;
        }
        if(s.waiting){
            if(!seed){if(--s.waiting==0)airJobs.erase(cur);continue;}
            if(s.mode!=Feature::infiniteBlock){
                if(s.delayedPortal && enabled(Feature::detachedBlock) && r.getBlock(out).isAir()){
                    s.waiting=0;
                    s.watchPortalUntil=level.getCurrentTick().tickID+16;
                    if(enabled(Feature::diagnostics))note("Air | portal window "+coords(out));
                    continue;
                }
                BlockPos drop{a.x-2*s.dx,a.y,a.z-2*s.dz};
                oneShot(r,out,drop,s.mode);
                airJobs.erase(cur);continue;
            }
            if(enabled(Feature::detachedBlock)){
                auto* resolved=snapshotBlock(s.sample,seed->getData());
                if(resolved && *resolved==*seed){
                    s.sampleData=seed->getData();
                    if(enabled(Feature::diagnostics))note("Air | detached "+coords(out)+" "+s.sample);
                }else if(enabled(Feature::diagnostics))note("Air | cannot detach "+s.sample+" data="+std::to_string(seed->getData()));
            }
            s.pistonRecovery=enabled(Feature::pistonRecovery);
            s.waiting=0;dirty=true;
            if(enabled(Feature::diagnostics))note("Air | active "+coords(out)+" "+s.sample);
        }
        if(!seed){
            if(enabled(Feature::diagnostics))note("Air | removed "+coords(out));
            airJobs.erase(cur);dirty=true;continue;
        }
        if(s.pistonRecovery){
            if(!enabled(Feature::pistonRecovery))continue;
            // a is the moved slime in either orientation. A missing chunk
            // is not evidence that the piston at the original base is gone.
            BlockPos owner{a.x-2*s.dx,a.y,a.z-2*s.dz};
            if(!r.areChunksFullyLoaded(owner,0)){s.sleep=19;continue;}
            auto const& id=r.getBlock(owner).getTypeName();
            if(pistonName(id) || id=="minecraft:moving_block")continue;
        }
        auto const& cell=r.getBlock(out);
        if((cell.isAir() || (!s.pistonRecovery && cell.getTypeName()==s.sample && !(cell==*seed))) && !r.getBlockEntity(out))
            r.setBlockAndRetainCompatibleBlockActor(out,*seed,3);
    }
    if(dirty)saveAir(level.getLevelStorage());
}
