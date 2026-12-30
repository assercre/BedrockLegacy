static Actor* mountFor(Actor& a){
    Actor* m=a.getVehicle();
    if(!m)m=&a;
    if(m->isPlayer() || !m->hasPassenger() || m->hasPlayerPassenger() || m->getVehicle() || !m->hasCategory(ActorCategory::Mob))return nullptr;
    // Do not split a second passenger or a stack that cannot be
    // represented by this one-mount, one-rider crossing.
    auto vehicle=m->getEntityContext().tryGetComponent<VehicleComponent>();
    if(!vehicle || vehicle->mPassengers.get().size()!=1)return nullptr;
    auto passenger=m->getFirstPassenger();
    if(!passenger || !passenger->hasCategory(ActorCategory::Mob) || passenger->isPlayer() ||
       passenger->hasPassenger() || passenger->getVehicle()!=m)return nullptr;
    return m;
}
// Gate contacts are handled on the logical server. Use an existing portal
// record whenever possible. Never clear terrain to make a new frame.
static bool shotType(Actor& a){
    return a.isType(ActorType::WitherSkull) || a.isType(ActorType::WitherSkullDangerous) ||
           a.isType(ActorType::LargeFireball);
}
static bool cooling(Actor& a){
    auto cd=a.getEntityContext().tryGetComponent<PortalCooldownDurationComponent>();
    return cd && cd->mCurrentPortalCooldownTicks>0;
}
static void cooldown(Actor& a){
    if(auto cd=a.getEntityContext().tryGetComponent<PortalCooldownDurationComponent>())cd->mCurrentPortalCooldownTicks=300;
}
static std::optional<BlockPos> buildPortalAt(BlockSource& region,BlockPos anchor){
    auto stone=lookup("minecraft:obsidian"),air=lookup("minecraft:air");
    if(!stone || !air || !region.areChunksFullyLoaded(anchor,0))return {};
    int floor=region.getMinHeight()+1, ceiling=region.getMaxHeight()-4;
    anchor.y=std::clamp(anchor.y,floor,ceiling);
    std::optional<BlockPos> candidate;
    int best=INT_MAX;
    for(int dy=-12;dy<=12;dy++)for(int dx=-4;dx<=4;dx++)for(int dz=-4;dz<=4;dz++){
        BlockPos q{anchor.x+dx,anchor.y+dy,anchor.z+dz};
        int score=dx*dx+dz*dz+dy*dy;
        if(q.y<floor+1 || q.y>ceiling || score>=best ||
           !region.areChunksFullyLoaded(q,3) || !region.getBlock(q).isAir())continue;
        bool ok=true;
        for(int x=-1;x<=2 && ok;x++)for(int y=-1;y<=3 && ok;y++)
            if(!region.getBlock({q.x+x,q.y+y,q.z}).isAir())ok=false;
        for(int x=0;x<2 && ok;x++)for(int y=0;y<3 && ok;y++)for(int z:{-1,1})
            if(!region.getBlock({q.x+x,q.y+y,q.z+z}).isAir())ok=false;
        if(!ok)continue;
        if(region.getBlock({q.x,q.y-2,q.z}).isAir())score+=200;
        if(score<best){candidate=q;best=score;}
    }
    if(!candidate)return {};
    auto q=*candidate;
    std::vector<BlockPos> placed;
    auto undo=[&](){for(auto& b:placed)if(&region.getBlock(b)==stone)region.setBlockAndRetainCompatibleBlockActor(b,*air,3);};
    for(int y=-1;y<=3;y++)for(int x=-1;x<=2;x++){
        if(y>=0 && y<3 && x>=0 && x<2)continue;
        BlockPos b{q.x+x,q.y+y,q.z};
        if(!region.getBlock(b).isAir() || !region.setBlockAndRetainCompatibleBlockActor(b,*stone,3)){
            undo();return {};
        }
        placed.push_back(b);
    }
    if(!PortalBlock::trySpawnPortal(region,q)){undo();return {};}
    if(enabled(Feature::diagnostics))note("Travel | built "+coords(q));
    return q;
}
static std::optional<Vec3> gateExit(Actor& a,bool allowCold=false,bool create=true){
    auto& level=a.getLevel();
    int from=int(a.getDimensionId());
    if(from!=0 && from!=1)return {};
    auto dest=DimensionType(1-from);
    auto dim=(allowCold?level.getOrCreateDimension(dest):level.getDimension(dest)).lock();
    if(!dim)return {};
    auto& region=dim->getBlockSourceFromMainChunkSource();
    float factor=from==0?.125f:8.f;
    auto const p=a.getPosition();
    if(std::abs(p.x*factor)>29999840 || std::abs(p.z*factor)>29999840)return {};
    BlockPos anchor(Vec3(p.x*factor,std::clamp(p.y,float(region.getMinHeight()+2),float(region.getMaxHeight()-5)),p.z*factor));
    auto& records=level.getPortalForcer().mPortalRecords.get();
    auto it=records.find(dest);
    std::optional<BlockPos> match;
    double best=1e15;
    int axisX=0,axisZ=0;
    if(it!=records.end())for(auto& rec:it->second){
        auto q=rec.mBaseBlockPos.get();
        double dx=double(q.x)-anchor.x,dz=double(q.z)-anchor.z,dy=double(q.y)-anchor.y;
        if(std::abs(dx)>128 || std::abs(dz)>128 || dx*dx+dy*dy+dz*dz>=best)continue;
        if(region.areChunksFullyLoaded(q,0) && region.getBlock(q).getTypeName()!="minecraft:portal")continue;
        axisX=int(rec.mXInc);axisZ=int(rec.mZInc);
        match=q;best=dx*dx+dy*dy+dz*dz;
    }
    if(!match && create && enabled(Feature::entityPortal))match=buildPortalAt(region,anchor);
    if(!match)return {};
    auto q=*match;
    float x=q.x+.5f,z=q.z+.5f;
    if(!region.areChunksFullyLoaded(q,0)){
        if(!allowCold)return {};
        // A cold destination still has a registered portal. Avoid reading
        // unloaded blocks and transfer each original actor to its chunk.
        x+=.5f*std::clamp(axisX,-1,1);
        z+=.5f*std::clamp(axisZ,-1,1);
    }else if(region.getBlock({q.x+1,q.y,q.z}).getTypeName()=="minecraft:portal")x+=.5f;
    else if(region.getBlock({q.x,q.y,q.z+1}).getTypeName()=="minecraft:portal")z+=.5f;
    return Vec3(x,q.y+.05f,z);
}
// Only real portal transfers issue the 300 tick area. Do not let
// arbitrary cross-dimension teleports or merely standing in a portal refresh it.
LL_TYPE_INSTANCE_HOOK(LazyTransfer,ll::memory::HookPriority::Normal,Level,&Level::$entityChangeDimension,void,
                      Actor& a,ActorDimensionTransferRequest const& request){
    if(!enabled(Feature::javaWeakLoading) || isClientSide() || a.mRemoved)return origin(a,request);
    int d=int(a.getDimensionId()),to=int(request.mToId.get());
    if(!rideDimensions(d,to))return origin(a,request);
    bool end=d==2 || to==2;
    auto const& box=a.getAABB();
    auto lo=BlockPos(box.min),hi=BlockPos(box.max);
    auto& r=a.getDimension().getBlockSourceFromMainChunkSource();
    bool portal=false;
    for(int x=lo.x;x<=hi.x && x<=lo.x+4 && !portal;++x)
    for(int z=lo.z;z<=hi.z && z<=lo.z+4 && !portal;++z)
    for(int y=lo.y;y<=hi.y && y<=lo.y+4;++y)
        if(r.getBlock({x,y,z}).getTypeName()==(end?"minecraft:end_portal":"minecraft:portal")){portal=true;break;}
    if(!portal)return origin(a,request);
    auto id=a.getOrCreateUniqueID();
    std::optional<Vec3> dest;
    if(end){
        dest=request.mExplicitTarget.get();
        if(!dest)if(auto dim=getDimension(to).lock())dest=Vec3(dim->getSpawnPos());
    }else dest=gateExit(a,true,false);
    origin(a,request);
    auto* landed=fetchEntity(id,false);
    if(landed && int(landed->getDimensionId())!=to)return;
    if(landed)dest=landed->getPosition();
    if(dest)portalTicket(*this,to,BlockPos(*dest));
}
static void pearlStep(Level& level){
    for(auto* a:level.getRuntimeActorList()){
        if(!a || a->mRemoved || !a->isType(ActorType::Enderpearl))continue;
        auto pos=BlockPos(a->getPosition());
        int d=int(a->getDimensionId());
        auto it=tickets.find({d,pos.x>>4,pos.z>>4});
        if(it==tickets.end() || it->second.until<=level.getCurrentTick().tickID+1)
            requestArea(level,d,pos,0,40,true);
    }
}
static uintptr_t netherTarget=0;
LL_TYPE_INSTANCE_HOOK(NetherContact,ll::memory::HookPriority::Normal,BlockType,netherTarget,void,
                      BlockSource& r,BlockPos const& p,Actor& a){
    if(a.isClientSide() || a.mRemoved || a.isPlayer() || cooling(a) || r.getBlock(p).getTypeName()!="minecraft:portal")return origin(r,p,a);
    if(enabled(Feature::riderPortal) && mountFor(a))return;
    if(enabled(Feature::entityPortal) && !shotType(a) && a.canChangeDimensionsUsingPortal())gateExit(a);
    return origin(r,p,a);
}
LL_TYPE_INSTANCE_HOOK(ShotPortal,ll::memory::HookPriority::Normal,Fireball,&Fireball::$normalTick,void){
    if(!enabled(Feature::projectilePortal) || isClientSide() || mRemoved || !shotType(*this) || cooling(*this))return origin();
    auto& r=getDimension().getBlockSourceFromMainChunkSource();
    Vec3 p=getPosition(),v=getPosDelta();
    // Sample at most half a block apart at normal speeds, even on
    // reflected shots. Do not look through a wall before the portal.
    auto speed=std::max({std::abs(v.x),std::abs(v.y),std::abs(v.z)});
    if(!std::isfinite(speed) || speed>128.f)return origin();
    int steps=std::max(4,int(std::ceil(speed*2.f)));
    for(int i=0;i<=steps;i++){
        auto q=BlockPos(p+v*(float(i)/steps));
        auto const& b=r.getBlock(q);
        if(b.getTypeName()!="minecraft:portal"){
            if(!b.isAir())break;
            continue;
        }
        if(auto out=gateExit(*this,true)){
            out->y+=1.35f;
            cooldown(*this);
            if(enabled(Feature::diagnostics))note("Travel | shot "+getTypeName()+" to "+coords(BlockPos(*out)));
            teleport(*out,DimensionType(1-int(getDimensionId())));
            return;
        }
        break;
    }
    return origin();
}
static bool rideGateway(Actor& m,BlockSource& r,BlockPos pos){
    auto b=r.getBlockEntity(pos);
    if(!b || b->getType()!=BlockActorType::EndGateway)return false;
    auto& g=*static_cast<EndGatewayBlockActor*>(b);
    if(g.mTeleportCooldown>0 || !pairedGate(g))return false;
    auto dest=g.mExitPortal.get();
    if(!r.areChunksFullyLoaded(dest,1))return false;
    auto rider=m.getFirstPassenger();
    if(!rider)return false;
    for(int dy=0;dy<=10 && dest.y+dy+2<r.getMaxHeight();dy++){
        int y=dest.y+dy;
        bool free=true;
        for(int h=0;h<3;h++)if(!r.getBlock({dest.x,y+h,dest.z}).isAir())free=false;
        if(!free)continue;
        Vec3 landing(dest.x+.5f,y+.05f,dest.z+.5f);
        g.mTeleportCooldown=40;
        m.teleportTo(landing,false,0,0,true);
        if(enabled(Feature::javaWeakLoading))portalTicket(m.getLevel(),int(m.getDimensionId()),BlockPos(landing));
        if(rider->getVehicle()==&m)m.positionPassenger(*rider);
        if(enabled(Feature::diagnostics))note("Travel | gateway "+coords(pos)+" to "+coords(BlockPos(landing))+" riding="+std::to_string(rider->getVehicle()==&m));
        return true;
    }
    return false;
}
struct Crossing {
    ActorUniqueID mount,rider;
    BlockPos door;
    int source,target;
    unsigned retry=0;
    bool sleeping=false;
    bool wakeRequested=false;
};
static std::map<ActorUniqueID,Crossing> crossings;
// A cross-dimension transfer to an unloaded portal serializes both actors.
// Remember just their IDs until the destination actually loads, including
// across a save and restart. Never look for another rider by proximity.
static std::string const linkKey="BedrockLegacy:ride-links:v1";
static void storeRideLinks(LevelStorage& db){
    if(db.isShuttingDown())return;
    Config rows=Config::array();
    for(auto const& [id,q]:crossings)if(q.sleeping)
        rows.push_back({id.rawID,q.rider.rawID,q.source,q.target,q.door.x,q.door.y,q.door.z});
    if(rows.empty())db.deleteData(linkKey,gateCategory);
    else db.saveData(linkKey,rows.dump(),gateCategory);
}
static void loadRideLinks(LevelStorage& db){
    crossings.clear();
    std::string text;
    if(!db.loadData(linkKey,text,gateCategory) || text.size()>65536)return;
    auto rows=Config::parse(text,nullptr,false);
    if(!rows.is_array() || rows.size()>256)return;
    for(auto const& row:rows){
        if(!row.is_array() || row.size()!=7 ||
           !std::all_of(row.begin(),row.end(),[](auto const& v){return v.is_number_integer();}))continue;
        auto from=row[2].get<int64_t>(),to=row[3].get<int64_t>();
        auto x=row[4].get<int64_t>(),y=row[5].get<int64_t>(),z=row[6].get<int64_t>();
        if(!rideDimensions(from,to) || x< -30000000 || x>30000000 || z< -30000000 || z>30000000 || y< -2048 || y>2048)continue;
        ActorUniqueID m{row[0].get<int64_t>()},p{row[1].get<int64_t>()};
        if(m==p || !m.rawID || !p.rawID)continue;
        crossings.emplace(m,Crossing{m,p,{int(x),int(y),int(z)},int(from),int(to),1,true});
    }
}
static void findRide(Actor& a,BlockSource& r){
    if(!mountFor(a))return; // ActorTick checks side and passengers first.
    auto const& box=a.getAABB();
    auto lo=BlockPos(box.min),hi=BlockPos(box.max);
    for(int y=lo.y;y<=hi.y && y<=lo.y+4;y++)for(int x=lo.x;x<=hi.x && x<=lo.x+4;x++)
    for(int z=lo.z;z<=hi.z && z<=lo.z+4;z++){
        BlockPos pos{x,y,z};
        if(box.max.x<=x || box.max.y<=y || box.max.z<=z)continue;
        auto const& type=r.getBlock(pos).getTypeName();
        if(type=="minecraft:end_gateway" && enabled(Feature::riderGateway) && rideGateway(a,r,pos))return;
        if(!enabled(Feature::riderPortal) || (type!="minecraft:portal" && type!="minecraft:end_portal") || cooling(a))continue;
        int from=int(a.getDimensionId()),to=type=="minecraft:portal"?1-from:2-from;
        if(!rideDimensions(from,to) || crossings.size()>=256)continue;
        auto m=a.getOrCreateUniqueID();
        crossings.try_emplace(m,Crossing{m,a.getFirstPassenger()->getOrCreateUniqueID(),pos,from,to});
        return;
    }
}
static bool beginCrossing(Crossing& q,Actor& m,Actor& p){
    if(!m.isAlive() || !p.isAlive() || cooling(m) || cooling(p) || int(m.getDimensionId())!=q.source || p.getVehicle()!=&m ||
       m.getFirstPassenger()!=&p || mountFor(m)!=&m)return false;
    auto& r=m.getDimension().getBlockSourceFromMainChunkSource();
    auto const& b=r.getBlock(q.door);
    bool end=q.target==2 || q.source==2;
    if(b.getTypeName()!=(end?"minecraft:end_portal":"minecraft:portal"))return false;
    std::optional<Vec3> dest;
    if(!end){
        dest=gateExit(m,true);
        if(!dest)return false;
    }
    if(enabled(Feature::diagnostics))note("Travel | crossing "+m.getTypeName()+" + "+p.getTypeName()+" at "+coords(q.door));
    ++q.retry;
    ActorDimensionTransferRequest request{};
    request.mFromId=DimensionType(q.source);
    request.mToId=DimensionType(q.target);
    request.mExplicitTarget.get()=dest;
    request.mTargetPolicy=dest?ActorDimensionTransferRequest::TargetPolicy::ForceExplicit:ActorDimensionTransferRequest::TargetPolicy::LegacyAuto;
    auto& level=m.getLevel();
    // Begin with the pair still mounted. The engine can replace either actor
    // during transfer, so only use fresh lookups after crossing dimensions.
    level.entityChangeDimension(m,request);
    auto* landed=level.fetchEntity(q.mount,false);
    if(landed && int(landed->getDimensionId())!=q.target){
        // A rejected request must not strand an ejected rider at the entry.
        auto* original=level.fetchEntity(q.rider,false);
        if(original && original->getDimensionId()==landed->getDimensionId() && !original->getVehicle() &&
           !landed->hasPassenger() && original->isAlive() && landed->isAlive())original->startRiding(*landed,true);
        return false;
    }
    if(landed)dest=landed->getPosition();
    if(dest)q.door=BlockPos(*dest);
    auto* passenger=level.fetchEntity(q.rider,false);
    if(passenger && passenger->isAlive() && int(passenger->getDimensionId())==q.source && !passenger->getVehicle()){
        // Finish the same group operation before any actor can tick. Never
        // depend on the rider colliding with another portal block.
        request.mExplicitTarget.get()=dest;
        if(dest)request.mTargetPolicy=ActorDimensionTransferRequest::TargetPolicy::ForceExplicit;
        level.entityChangeDimension(*passenger,request);
    }
    return true;
}
static bool linkAtExit(Crossing& q,Actor& m,Actor& p){
    if(!m.isAlive() || !p.isAlive() || m.isPlayer() || p.isPlayer() ||
       !m.hasCategory(ActorCategory::Mob) || !p.hasCategory(ActorCategory::Mob))return true;
    if(m.getDimensionId()!=p.getDimensionId())return ++q.retry>100;
    int here=int(m.getDimensionId());
    if(here!=q.target && ++q.retry<=40)return false;
    // If vanilla rejected a transfer, restore the pair at its original door.
    if(here!=q.target && here!=q.source)return true;
    if(p.getVehicle()==&m){
        if(here==q.target){cooldown(m);cooldown(p);}
        return true;
    }
    if(p.getVehicle() || m.hasPassenger() || m.getVehicle() || p.hasPassenger())return true;
    auto delta=m.getPosition()-p.getPosition();
    if(std::abs(delta.x)>=5 || std::abs(delta.y)>=5 || std::abs(delta.z)>=5)return true;
    bool ok=p.startRiding(m,true);
    if(ok){cooldown(m);cooldown(p);m.positionPassenger(p);}
    if(enabled(Feature::diagnostics))note("Travel | remounted "+std::to_string(ok)+" d="+std::to_string(here));
    return ok || ++q.retry>48;
}
static void finishRides(Level& level){
    if(!enabled(Feature::riderPortal))return;
    bool dirty=false;
    for(auto it=crossings.begin();it!=crossings.end();){
        auto& q=it->second;
        auto m=level.fetchEntity(q.mount,false),p=level.fetchEntity(q.rider,false);
        if(!q.retry){
            if(!m || !p || !beginCrossing(q,*m,*p)){it=crossings.erase(it);continue;}
            m=level.fetchEntity(q.mount,false);
            p=level.fetchEntity(q.rider,false);
        }
        if(!m || !p){
            if(!q.sleeping){q.sleeping=true;dirty=true;}
            bool wait=!m && !p;
            if(wait && q.source!=2 && q.target!=2){
                auto d=level.getDimension(q.target).lock();
                if(d && exitSimulated(d->getBlockSourceFromMainChunkSource(),q.door))wait=false;
                else if(!q.wakeRequested){
                    // A short, shared load gives serialized riders a chance to
                    // rebind even with nobody in the destination dimension.
                    bool java=enabled(Feature::javaWeakLoading);
                    requestArea(level,q.target,q.door,java?1:0,java?300:80,java);
                    q.wakeRequested=true;
                }
            }
            if(wait || ++q.retry<=100){++it;continue;}
        }else if(!linkAtExit(q,*m,*p)){++it;continue;}
        dirty|=q.sleeping;
        it=crossings.erase(it);
    }
    if(dirty)storeRideLinks(level.getLevelStorage());
}
