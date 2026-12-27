static Actor* mountFor(Actor& a){
    Actor* m=a.getVehicle();
    if(!m)m=&a;
    if(m->isPlayer() || !m->hasPassenger() || m->hasPlayerPassenger() || m->getVehicle() || !m->hasCategory(ActorCategory::Mob))return nullptr;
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
static std::optional<Vec3> gateExit(Actor& a,bool projectile=false){
    auto& level=a.getLevel();
    int from=int(a.getDimensionId());
    if(from!=0 && from!=1)return {};
    auto dest=DimensionType(1-from);
    auto dim=(projectile?level.getOrCreateDimension(dest):level.getDimension(dest)).lock();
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
    if(!match && enabled(Feature::entityPortal))match=buildPortalAt(region,anchor);
    if(!match)return {};
    auto q=*match;
    float x=q.x+.5f,z=q.z+.5f;
    if(!region.areChunksFullyLoaded(q,0)){
        if(!projectile)return {};
        // A cold destination still has a registered portal. Avoid reading
        // unloaded blocks and transfer the existing projectile to its chunk.
        x+=.5f*std::clamp(axisX,-1,1);
        z+=.5f*std::clamp(axisZ,-1,1);
    }else if(region.getBlock({q.x+1,q.y,q.z}).getTypeName()=="minecraft:portal")x+=.5f;
    else if(region.getBlock({q.x,q.y,q.z+1}).getTypeName()=="minecraft:portal")z+=.5f;
    return Vec3(x,q.y+.05f,z);
}
static uintptr_t netherTarget=0;
LL_TYPE_INSTANCE_HOOK(NetherContact,ll::memory::HookPriority::Normal,BlockType,netherTarget,void,
                      BlockSource& r,BlockPos const& p,Actor& a){
    if(a.isClientSide() || a.mRemoved || a.isPlayer() || cooling(a) || r.getBlock(p).getTypeName()!="minecraft:portal")return origin(r,p,a);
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
        if(rider->getVehicle()==&m)m.positionPassenger(*rider);
        if(enabled(Feature::diagnostics))note("Travel | gateway "+coords(pos)+" to "+coords(BlockPos(landing))+" riding="+std::to_string(rider->getVehicle()==&m));
        return true;
    }
    return false;
}
struct Crossing {
    ActorUniqueID mount,rider;
    BlockPos door;
    int source;
    int retry=0;
};
static std::map<ActorUniqueID,Crossing> crossings;
static void findRide(Actor& a,BlockSource& r){
    if(!a.hasPassenger() || a.isClientSide() || !mountFor(a))return;
    auto const& box=a.getAABB();
    auto lo=BlockPos(box.min),hi=BlockPos(box.max);
    for(int y=lo.y;y<=hi.y && y<=lo.y+4;y++)for(int x=lo.x;x<=hi.x && x<=lo.x+4;x++)
    for(int z=lo.z;z<=hi.z && z<=lo.z+4;z++){
        BlockPos pos{x,y,z};
        auto const& type=r.getBlock(pos).getTypeName();
        if(type=="minecraft:end_gateway" && enabled(Feature::riderGateway) && rideGateway(a,r,pos))return;
        if(type!="minecraft:portal" || !enabled(Feature::riderPortal) || cooling(a))continue;
        auto m=a.getOrCreateUniqueID();
        crossings.try_emplace(m,Crossing{m,a.getFirstPassenger()->getOrCreateUniqueID(),pos,int(a.getDimensionId())});
        return;
    }
}
static void finishRides(Level& level){
    for(auto it=crossings.begin();it!=crossings.end();){
        auto& q=it->second;
        auto m=level.fetchEntity(q.mount,false),p=level.fetchEntity(q.rider,false);
        if(q.retry==0){
            if(m && p && !cooling(*m) && int(m->getDimensionId())==q.source && p->getVehicle()==m && mountFor(*m)==m){
                if(auto dest=gateExit(*m)){
                    auto dim=DimensionType(1-q.source);
                    if(enabled(Feature::diagnostics))note("Travel | crossing "+m->getTypeName()+" + "+p->getTypeName()+" at "+coords(q.door));
                    p->stopRiding(true,false,false,true);
                    if(!p->getVehicle()){
                        cooldown(*m);cooldown(*p);
                        m->teleport(*dest,dim);
                        p->teleport(*dest,dim);
                        ++q.retry;++it;continue;
                    }
                }
            }
        }else if(m && p && m->isAlive() && p->isAlive() && !p->getVehicle() && !m->hasPassenger() &&
                 int(m->getDimensionId())==int(p->getDimensionId()) && std::abs(m->getPosition().x-p->getPosition().x)<5 && std::abs(m->getPosition().z-p->getPosition().z)<5 && std::abs(m->getPosition().y-p->getPosition().y)<5){
            bool ok=p->startRiding(*m,true);
            if(enabled(Feature::diagnostics))note("Travel | remounted "+std::to_string(ok)+" d="+std::to_string(int(m->getDimensionId())));
            if(!ok && ++q.retry<8){++it;continue;}
        }else if(q.retry>0 && (!m || !p || m->getDimensionId()!=p->getDimensionId()) && ++q.retry<20){++it;continue;}
        it=crossings.erase(it);
    }
}
