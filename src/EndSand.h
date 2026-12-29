// Included from Machines.h in namespace legacy. Overworld pistons and
// loose falling sand share an ordered, world-local End destination.
struct EndStroke {
    BlockPos seed,portal;
    uint64_t tick;
    bool used=false;
};
struct PushedSand {
    BlockPos from,to,portal;
    uint64_t tick;
    bool red;
    bool falling;
    ActorUniqueID id{};
    bool tracked=false,contact=false;
};
struct EndSandState {
    std::map<int64_t,EndStroke> heads;
    std::map<GateKey,PushedSand> pushes;
    std::map<int64_t,uint64_t> redirected;
    std::string outbound;
    bool dirty=false,persisted=false,full=false;
    EndSandFlow flow;
    unsigned warning=0;
    uint64_t nextNotice=0;
};
static EndSandState endSand;
static std::string const endSandKey="BedrockLegacy:end-sand:v1";
static void loadEndSand(LevelStorage& db){
    std::string data;
    if(db.loadData(endSandKey,data,gateCategory) && validEndSandQueue(data)){
        endSand.outbound=std::move(data);
        endSand.persisted=true;
    }
}
static void saveEndSand(LevelStorage& db){
    if(!endSand.dirty || db.isShuttingDown())return;
    // Immediate piston throughput normally starts and ends on an empty
    // queue. Avoid a database deletion every tick in that steady state.
    if(!endSand.outbound.empty())db.saveData(endSandKey,std::string(endSand.outbound),gateCategory);
    else if(endSand.persisted)db.deleteData(endSandKey,gateCategory);
    endSand.persisted=!endSand.outbound.empty();
    endSand.dirty=false;
}
static bool emitEndSand(bool red,BlockPos const& portal,bool loose=false){
    if(!queueEndSand(endSand.outbound,red,loose)){
        if(endSand.outbound.size()>=maxEndSandQueue)endSand.full=true;
        return false;
    }
    if(endSand.outbound.size()==maxEndSandQueue)endSand.full=true;
    endSand.dirty=true;
    if(enabled(Feature::diagnostics))note("EndSand | accepted "+coords(portal)+" pending="+std::to_string(endSand.outbound.size()));
    return true;
}
static bool endAt(BlockSource& r,BlockPos p){
    return r.getBlock(p).getTypeName()=="minecraft:end_portal";
}
// On 26.60 a falling block can touch several portal cells for several
// ticks before it hits the portal surface and breaks. Intercept that single
// break, after piston recovery, instead of consuming every contact or item.
LL_TYPE_INSTANCE_HOOK(EndSandBreak,ll::memory::HookPriority::Normal,FallingBlockActor,&FallingBlockActor::breakBlock,void){
    if(!enabled(Feature::endPortalSand) || mRemoved || mCancelDrop || isClientSide() ||
       int(getDimensionId())!=0 || mState!=FallingBlockActor::State::Falling)return origin();
    auto& level=getLevel();
    if(level.isClientSide() || level.getLevelStorage().isShuttingDown())return origin();
    auto& r=getDimension().getBlockSourceFromMainChunkSource();
    auto pos=BlockPos(getPosition());
    if(!endAt(r,pos))return origin();
    // Variant carries the runtime block ID, including IDs with bit 31 set.
    auto block=Block::tryGetFromRegistry(static_cast<unsigned>(getVariant()));
    if(!block || !isSand(block->getTypeName()))return origin();
    syncPending(level);
    if(!emitEndSand(block->getTypeName()=="minecraft:red_sand",pos,true))return origin();
    saveEndSand(level.getLevelStorage());
    mCancelDrop=true;
    remove();
}
static void watchEndSand(PistonBlockActor& arm,BlockSource& r){
    if(arm.mState!=PistonState::Expanding || int(r.getDimensionId())!=0 ||
       r.getLevel().isClientSide() || r.getLevel().getLevelStorage().isShuttingDown())return;
    auto dir=arm.getFacingDir(r);
    if(dir.y)return;
    auto& level=r.getLevel();
    auto t=level.getCurrentTick().tickID;
    // A piston moving solid sand (including an attached slime assembly).
    for(auto const& p:arm.mAttachedBlocks.get()){
        if(endSand.pushes.size()>=256)break;
        auto const& name=r.getBlock(p).getTypeName();
        if(!isSand(name))continue;
        auto to=offset(p,dir),gate=offset(to,{0,-1,0});
        bool high=!endAt(r,gate);
        if(high){
            if(!r.getBlock(gate).isAir())continue;
            gate.y--;
            if(!endAt(r,gate))continue;
        }
        syncPending(level);
        endSand.pushes.insert_or_assign(GateKey{to.x,to.y,to.z},
            PushedSand{p,to,gate,t,name=="minecraft:red_sand",high});
    }
    // The second design briefly retracts an empty horizontal head, then
    // catches the falling block while it intersects the portal next to it.
    if(!arm.mAttachedBlocks->empty() || endSand.heads.size()>=256)return;
    auto h=offset(arm.getPosition(),dir),gate=offset(h,dir);
    if(!endAt(r,gate) || !r.getBlock(offset(h,{0,1,0})).isAir())return;
    Vec3 low{float(h.x),float(h.y),float(h.z)};
    for(auto* a:r.getEntities({low,low+Vec3(1.f,2.f,1.f)},1.f,ActorType::FallingBlock)){
        if(!a || a->mRemoved || !a->isType(ActorType::FallingBlock))continue;
        auto pos=BlockPos(a->getPosition());
        if(pos.x!=h.x || pos.z!=h.z || pos.y<h.y || pos.y>h.y+1 ||
           static_cast<FallingBlockActor&>(*a).mState!=FallingBlockActor::State::Falling)continue;
        syncPending(level);
        endSand.heads.try_emplace(a->getOrCreateUniqueID().rawID,EndStroke{h,gate,t});
        break;
    }
}
// Return true only to suppress the vanilla transfer of an already settled
// actor. A raised stroke returns the original live entity to its input.
static bool endSandContact(BlockSource& r,BlockPos const& pos,Actor& a){
    if(!enabled(Feature::endPortalSand) || a.mRemoved || a.isClientSide() ||
       (endSand.heads.empty() && endSand.pushes.empty() && endSand.redirected.empty()) ||
       int(r.getDimensionId())!=0 || !a.isType(ActorType::FallingBlock) || !endAt(r,pos))return false;
    auto& level=r.getLevel();
    if(level.isClientSide() || level.getLevelStorage().isShuttingDown())return false;
    syncPending(level);
    auto const t=level.getCurrentTick().tickID;
    auto& f=static_cast<FallingBlockActor&>(a);
    auto id=f.getOrCreateUniqueID();
    // End portals can consist of several touching cells. Guard the same
    // actor even if another cell is visited during this collision pass.
    if(endSand.redirected.contains(id.rawID))return true;
    if(auto it=endSand.heads.find(id.rawID);it!=endSand.heads.end()){
        auto& s=it->second;
        if(s.used)return true;
        if(t-s.tick>3 || !samePos(pos,s.portal) || f.mCancelDrop ||
           f.mState!=FallingBlockActor::State::WaitRemoval || !pistonHead(r.getBlock(s.seed)))return false;
        auto const& seed=r.getBlock(offset(s.seed,{0,1,0})).getTypeName();
        if(!isSand(seed))return false;
        s.used=emitEndSand(seed=="minecraft:red_sand",pos);
        // Collision callbacks run after ServerLevelTickEvent. Persist now:
        // leaving this world need not be followed by another server tick.
        if(s.used)saveEndSand(level.getLevelStorage());
        return s.used;
    }
    auto it=endSand.pushes.find({pos.x,pos.y+2,pos.z});
    if(it!=endSand.pushes.end()){
        auto& p=it->second;
        if(!p.falling || !p.tracked || p.id.rawID!=id.rawID || t-p.tick>20)return false;
        if(p.contact)return true;
        if(f.mState!=FallingBlockActor::State::Falling || f.mCancelDrop ||
           !r.areChunksFullyLoaded(p.from,0) || !r.getBlock(p.from).isAir() ||
           !r.getBlock(offset(p.from,{0,-1,0})).canProvideFullSupport(1))return false;
        if(!emitEndSand(p.red,pos))return false;
        saveEndSand(level.getLevelStorage());
        p.contact=true;
        endSand.redirected[id.rawID]=t;
        // Keep the *original* actor on this side. Transferring it as well
        // would produce two copies on worlds that tick both dimensions.
        f.teleportTo(Vec3(p.from.x+.5f,p.from.y+.51f,p.from.z+.5f),false,0,0,true);
        if(enabled(Feature::diagnostics))note("EndSand | returned "+coords(p.from));
        return true;
    }
    return false;
}
static bool finishPush(PushedSand& p,Level& level,BlockSource& r,uint64_t now){
    if(now-p.tick>24 || !r.areChunksFullyLoaded(p.from,0) || !r.areChunksFullyLoaded(p.portal,0) ||
       !endAt(r,p.portal))return true;
    auto const* type=p.red?"minecraft:red_sand":"minecraft:sand";
    auto const& moved=r.getBlock(p.to);
    if(!p.falling){
        if(moved.getTypeName()==type){
            // Bedrock supports a solid sand block on the portal surface.
            // Keep it there so the original piston can pull it back.
            emitEndSand(p.red,p.portal);
            return true;
        }
        return now-p.tick>5;
    }
    // An elevated pusher releases a live falling block. Track just the
    // newly formed actor, then wait for actual portal contact.
    if(!p.tracked){
        if(now-p.tick>7)return true;
        if(!moved.isAir())return false;
        Vec3 low{float(p.to.x),float(p.to.y),float(p.to.z)};
        for(auto* a:r.getEntities({low,low+Vec3(1.f,1.f,1.f)},1.f,ActorType::FallingBlock)){
            if(!a || a->mRemoved || !a->isType(ActorType::FallingBlock) || !samePos(BlockPos(a->getPosition()),p.to))continue;
            auto& f=static_cast<FallingBlockActor&>(*a);
            if(f.mState!=FallingBlockActor::State::Falling || f.mTime>3)continue;
            auto actual=Block::tryGetFromRegistry(static_cast<unsigned>(f.getVariant()));
            if(!actual || actual->getTypeName()!=type)continue;
            p.id=f.getOrCreateUniqueID();p.tracked=true;break;
        }
        return false;
    }
    return p.contact || !level.fetchEntity(p.id,false);
}
static void endSandStep(Level& level){
    auto now=level.getCurrentTick().tickID;
    std::erase_if(endSand.redirected,[&](auto const& kv){return now-kv.second>4;});
    std::erase_if(endSand.heads,[&](auto const& kv){return now-kv.second.tick>4;});
    if(!endSand.pushes.empty()){
        if(auto dim=level.getDimension(0).lock()){
            auto& r=dim->getBlockSourceFromMainChunkSource();
            for(auto it=endSand.pushes.begin();it!=endSand.pushes.end();){
                if(finishPush(it->second,level,r,now))it=endSand.pushes.erase(it);
                else ++it;
            }
        }else endSand.pushes.clear();
    }
    auto& q=endSand.outbound;
    auto& flow=endSand.flow;
    if(flow.due(q,now)){
        auto dim=level.getDimension(2).lock();
        // Check the destination chunk once, not once per incoming piston.
        BlockSource* r=dim?&dim->getBlockSourceFromMainChunkSource():nullptr;
        BlockPos base=dim?dim->getSpawnPos():BlockPos{0,0,0};
        bool online=r && exitSimulated(*r,base);
        std::optional<int> looseY;
        Block const* types[2]{};
        size_t emitted=0;
        size_t sent=flow.drain(q,now,[&](char grain){
            if(!online)return EndSandResult::offline;
            BlockPos spawn=base;
            if(looseEndSand(grain)){
                // Stop at the first ceiling, even on a one-block landing.
                int limit=r->getMaxHeight();
                if(!looseY)looseY=looseSandHeight(base.y,limit,[&](int y){
                    auto const& b=r->getBlock(BlockPos(base.x,y,base.z));
                    if(b.isAir())return LandingCell::air;
                    return isSand(b.getTypeName())?LandingCell::sand:LandingCell::blocked;
                });
                if(*looseY>=limit)return EndSandResult::blocked;
                spawn.y=*looseY;
            }else{
                // Keep piston farm coordinates, including non-solid collectors.
                auto const& b=r->getBlock(base);
                if(!b.isAir() && !isSand(b.getTypeName()) && b._isSolid())return EndSandResult::blocked;
            }
            auto red=redEndSand(grain);
            auto type=red?"minecraft:red_sand":"minecraft:sand";
            auto& block=types[red?1:0];
            if(!block)block=lookup(type);
            if(!block || block->getTypeName()!=type || !fallingSand(*r,spawn,*block))return EndSandResult::failed;
            ++emitted;
            if(enabled(Feature::diagnostics))note("EndSand | sent "+std::string(type)+" to="+coords(spawn)+
                                                " left="+std::to_string(q.size()-emitted));
            return EndSandResult::sent;
        });
        if(sent)endSand.dirty=true;
    }
    // Escalate to full immediately. A fluctuating queue must not spam logs.
    unsigned severity=endSand.full || q.size()>=maxEndSandQueue?2:q.size()>=maxEndSandQueue*3/4?1:0;
    if(severity && (now>=endSand.nextNotice || (severity==2 && endSand.warning==1))){
        auto reason=flow.status==EndSandResult::offline?"接收端未加载":
                    flow.status==EndSandResult::blocked?"出口被堵":
                    flow.status==EndSandResult::failed?"出沙失败":"进沙过快";
        logger().warn(std::string("EndSand | 末地门队列")+(severity==2?"达到上限":"即将满载")+
                      "，待发 "+std::to_string(q.size())+"/"+std::to_string(maxEndSandQueue)+
                      "，"+reason+"，请先暂停刷沙机");
        endSand.nextNotice=now+600;
        endSand.warning=severity;
    }else if(endSand.warning && q.size()<maxEndSandQueue/2){
        logger().info("EndSand | 末地门队列已降至半载以下，待发 "+std::to_string(q.size()));
        endSand.warning=0;
    }
    endSand.full=false;
    saveEndSand(level.getLevelStorage());
}
