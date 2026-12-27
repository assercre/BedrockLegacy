// Included by Main.cpp in namespace legacy.
static BlockPos offset(BlockPos p,BlockPos const& d,int n=1){
    return {p.x+n*d.x,p.y+n*d.y,p.z+n*d.z};
}
static bool samePos(BlockPos const& a,BlockPos const& b){
    return a.x==b.x && a.y==b.y && a.z==b.z;
}
static std::string coords(BlockPos const& a){
    return std::to_string(a.x)+","+std::to_string(a.y)+","+std::to_string(a.z);
}
// The server still handles the gateway, cooldown, landing, and item conversion.
static bool pairedGate(EndGatewayBlockActor const& gw){
    return !gw.mNeedsExitGeneration && !samePos(gw.mExitPortal.get(),BlockPos{0,0,0});
}
// Queues are serialized in the current world's storage. No actor or chunk pointer
// is kept across ticks. End gateways are addressed by source, never by exit.
using GateKey=std::array<int,3>;
struct SandQueue { std::string grains; int grace=0; };
static constexpr auto gateCategory=DBHelpers::Category::Uncategorized;
static const std::string sandKey="BedrockLegacy:gateway-queue:v1";
static std::map<GateKey,SandQueue> pendingSand;
// A horizontal piston can push a falling block into the gateway on the
// same tick that the block settles back on its head. In a ticking exit
// chunk the same actor survives the transfer in WaitRemoval for two ticks.
struct PistonSand {
    ActorUniqueID id;
    BlockPos head,gate;
    uint64_t start;
    SandStroke stroke{};
};
static std::map<int64_t,PistonSand> pistonSand;
static bool fallingSand(BlockSource&,BlockPos const&,Block const&);
static void syncPending(Level&);
static bool exitSimulated(BlockSource& r,BlockPos const& pos){
    if(!r.areChunksFullyLoaded(pos,0))return false;
    auto* chunk=r.getChunkAt(pos);
    return chunk && exitTicked(r.getLevel().getCurrentTick().tickID,chunk->mLastTick->tickID);
}
#include "EndSand.h"
static LevelStorage* activeStorage=nullptr;
#include "GatewayBlocks.h"
static void resetGateQueues(){
    pendingSand.clear();
    pistonSand.clear();
    endSand={};
    resetBatches();
    activeStorage=nullptr;
}
static void savePending(LevelStorage& db){
    if(db.isShuttingDown())return;
    if(pendingSand.empty()){db.deleteData(sandKey,gateCategory);return;}
    Config list=Config::array();
    for(auto const& [p,q]:pendingSand)list.push_back({p[0],p[1],p[2],q.grains});
    db.saveData(sandKey,list.dump(),gateCategory);
}
static void syncPending(Level& level){
    static std::string world;
    static uint64_t previous=0;
    auto& db=level.getLevelStorage();
    auto const& name=db.getFullPath().value;
    auto tick=level.getCurrentTick().tickID;
    bool reload=activeStorage!=&db || world!=name || tick<previous;
    previous=tick;
    if(!reload)return;
    pendingSand.clear();
    pistonSand.clear();
    endSand={};
    activeStorage=&db;world=name;
    loadEndSand(db);
    loadBatches(db);
    std::string text;
    if(!db.loadData(sandKey,text,gateCategory) || text.size()>65536)return;
    auto list=Config::parse(text,nullptr,false);
    if(!list.is_array() || list.size()>128)return;
    for(auto const& e:list){
        if(!e.is_array() || e.size()!=4 || !e[3].is_string())continue;
        if(!e[0].is_number_integer() || !e[1].is_number_integer() || !e[2].is_number_integer())continue;
        // Convert both unsigned and signed JSON numbers before the bounds check.
        // An out-of-range uint64 must never wrap to a real gate coordinate.
        double x=e[0].get<double>(),y=e[1].get<double>(),z=e[2].get<double>();
        if(x< -30000000 || x>30000000 || y<0 || y>255 || z< -30000000 || z>30000000)continue;
        auto s=e[3].get<std::string>();
        if(!validSandQueue(s) || s.empty())continue;
        pendingSand[{int(x),int(y),int(z)}]={s,3};
        if(enabled(Feature::diagnostics))note("Gateway | restored "+s);
    }
}
static bool fallingSand(BlockSource& r,BlockPos const& gate,Block const& sand){
    auto& level=r.getLevel();
    auto actor=level.getActorFactory().createSpawnedActor(
        ActorDefinitionIdentifier("minecraft:falling_block"),nullptr,
        Vec3(gate.x+.5f,gate.y+.51f,gate.z+.5f),Vec2(0.f,0.f));
    auto a=actor.tryUnwrap();
    if(!a || !a->isType(ActorType::FallingBlock)){note("Gateway | falling actor unavailable");return false;}
    auto& fall=static_cast<FallingBlockActor&>(*a);
    fall.setFallingBlock(sand,false);
    fall.mTime=1;
    return level.addEntity(r,std::move(actor))!=nullptr;
}
// Observe one entity per actual stroke, without polling loaded chunks.
static void watchSand(PistonBlockActor& arm,BlockSource& r){
    if(!arm.mAttachedBlocks->empty() || pistonSand.size()>=256)return;
    auto dir=arm.getFacingDir(r);
    if(dir.y!=0)return;
    auto head=offset(arm.getPosition(),dir),gate=offset(head,dir);
    if(r.getBlock(gate).getTypeName()!="minecraft:end_gateway" ||
        !r.getBlock(offset(head,{0,1,0})).isAir())return;
    auto* be=r.getBlockEntity(gate);
    if(!be || be->getType()!=BlockActorType::EndGateway)return;
    auto& gw=*static_cast<EndGatewayBlockActor*>(be);
    // A player-placed gate can actually land at the origin. Here we rely
    // on the observed teleport, not the queue's non-zero exit heuristic.
    if(gw.mTeleportCooldown>1 || !r.areChunksFullyLoaded(gw.mExitPortal.get(),0))return;
    Vec3 lo{float(head.x),float(head.y),float(head.z)};
    auto& level=r.getLevel();
    for(auto* a:r.getEntities({lo,lo+Vec3(1.f,2.f,1.f)},1.f,ActorType::FallingBlock)){
        if(!a || a->mRemoved || !a->isType(ActorType::FallingBlock))continue;
        auto& fall=static_cast<FallingBlockActor&>(*a);
        if(fall.mState!=FallingBlockActor::State::Falling)continue;
        auto p=BlockPos(a->getPosition());
        if(p.x!=head.x || p.z!=head.z || p.y<head.y || p.y>head.y+1)continue;
        auto id=a->getOrCreateUniqueID();
        pistonSand.try_emplace(id.rawID,PistonSand{id,head,gate,level.getCurrentTick().tickID});
        break;
    }
}
static void finishSand(Level& level,BlockSource& r){
    auto t=level.getCurrentTick().tickID;
    auto done=[&](PistonSand& s){
        if(t-s.start>4 || !r.areChunksFullyLoaded(s.head,0) || !r.areChunksFullyLoaded(s.gate,0))return true;
        auto* a=level.fetchEntity(s.id,false);
        if(!a || a->mRemoved || !a->isType(ActorType::FallingBlock) || int(a->getDimensionId())!=2)return true;
        auto& f=static_cast<FallingBlockActor&>(*a);
        auto pos=BlockPos(f.getPosition());
        bool atSource=std::abs(pos.x-s.head.x)<=1 && std::abs(pos.z-s.head.z)<=1 && std::abs(pos.y-s.head.y)<=1;
        auto const& seed=r.getBlock(offset(s.head,{0,1,0}));
        auto* be=r.getBlockEntity(s.gate);
        if(!be || be->getType()!=BlockActorType::EndGateway)return true;
        bool transferred=static_cast<EndGatewayBlockActor*>(be)->mTeleportCooldown>0;
        bool waiting=f.mState==FallingBlockActor::State::WaitRemoval && !f.mCancelDrop;
        auto action=s.stroke.step(t-s.start,seed.getTypeName(),pistonHead(r.getBlock(s.head)),
                                 waiting,atSource,transferred,r.areChunksFullyLoaded(pos,0));
        if(action!=SandStep::resume)return action==SandStep::discard;
        // Reactivate this exact actor once at its actual landing point. No
        // extra entity, queue entry, forced chunk load or cooldown override.
        f.mState=FallingBlockActor::State::Falling;
        f.mWaitTicks=0;
        f.mTime=1;
        if(enabled(Feature::diagnostics))note("Gateway | resumed "+seed.getTypeName()+" source="+coords(s.gate)+" landing="+coords(pos));
        return true;
    };
    for(auto it=pistonSand.begin();it!=pistonSand.end();){
        if(done(it->second))it=pistonSand.erase(it);
        else ++it;
    }
}
static void gatewayStep(Level& level){
    if(level.getLevelStorage().isShuttingDown())return;
    syncPending(level);
    if(enabled(Feature::gatewayBlocks))batchStep(level);
    if(enabled(Feature::endPortalSand))endSandStep(level);
    if(!enabled(Feature::gatewaySand))return;
    if(pendingSand.empty() && pistonSand.empty())return;
    auto dimension=level.getDimension(2).lock();
    if(!dimension)return;
    auto& r=dimension->getBlockSourceFromMainChunkSource();
    if(!pistonSand.empty())finishSand(level,r);
    bool changed=false;
    for(auto it=pendingSand.begin();it!=pendingSand.end();){
        auto current=it++;
        auto const& key=current->first;
        auto& q=current->second;
        BlockPos pos{key[0],key[1],key[2]};
        if(q.grace>0){--q.grace;continue;}
        if(!r.areChunksFullyLoaded(pos,0)){q.grace=9;continue;}
        auto* be=r.getBlockEntity(pos);
        if(!be || be->getType()!=BlockActorType::EndGateway){
            if(r.getBlock(pos).getTypeName()!="minecraft:end_gateway"){
                pendingSand.erase(current);changed=true;
                note("Gateway | source gone");
            }
            continue;
        }
        auto& gw=*static_cast<EndGatewayBlockActor*>(be);
        if(gw.mTeleportCooldown>0 || !pairedGate(gw))continue;
        auto id=q.grains.front()=='r'?"minecraft:red_sand":"minecraft:sand";
        auto* block=lookup(id);
        if(!block || block->getTypeName()!=id){q.grace=19;note("Gateway | unknown block");continue;}
        auto exit=gw.mExitPortal.get();
        if(!fallingSand(r,pos,*block)){q.grace=19;note("Gateway | insertion failed");continue;}
        q.grains.erase(0,1);
        q.grace=3;
        if(enabled(Feature::diagnostics))note("Gateway | sent "+std::string(id)+" left="+std::to_string(q.grains.size())+" exit="+coords(exit)+" loaded="+std::to_string(r.areChunksFullyLoaded(exit,0)));
        if(q.grains.empty())pendingSand.erase(current);
        changed=true;
    }
    if(changed)savePending(level.getLevelStorage());
}

// Track only cells swept by a piston, never arbitrary solid blocks or portals.
struct ShellPin {
    ActorUniqueID id;
    Vec3 point;
    int dim;
    uint64_t start;
    Block const* finalBlock;
};
static std::map<int64_t,ShellPin> pinning;
static void trackPiston(PistonBlockActor& arm,BlockSource& r){
    if(!enabled(Feature::D1)||r.getLevel().isClientSide())return;
    auto dir=arm.getFacingDir(r);
    auto track=[&](BlockPos pos,Block const* finalBlock){
        Vec3 lo{float(pos.x),float(pos.y),float(pos.z)};
        for(auto* a:r.getEntities({lo,lo+Vec3(1.f,1.f,1.f)},1.f,ActorType::Shulker)){
            if(!a||!a->isType(ActorType::Shulker)||!a->isAlive()||a->getVehicle()||
               !samePos(BlockPos(a->getPosition()),pos))continue;
            auto id=a->getOrCreateUniqueID();
            pinning.insert_or_assign(id.rawID,ShellPin{id,a->getPosition(),int(a->getDimensionId()),r.getLevel().getCurrentTick().tickID,finalBlock});
            if(enabled(Feature::diagnostics))note("D1 | pin "+coords(pos));
        }
    };
    bool pull=arm.mState==PistonState::Retracting;
    if(!pull)track(offset(arm.getPosition(),dir),nullptr);
    for(auto& p:arm.mAttachedBlocks.get())track(offset(p,dir,pull?-1:1),&r.getBlock(p));
}
static void shellTick(Level& level){
    auto t=level.getCurrentTick().tickID;
    std::erase_if(pinning,[&](auto const& entry){
        auto& pin=entry.second;
        auto* a=level.fetchEntity(pin.id,false);
        if(!enabled(Feature::D1)||!a||!a->isAlive()||a->getVehicle()||int(a->getDimensionId())!=pin.dim||!a->isType(ActorType::Shulker))return true;
        BlockPos pos(pin.point);
        auto& r=a->getDimension().getBlockSourceFromMainChunkSource();
        if(!r.areChunksFullyLoaded(pos,0))return true;
        auto& b=r.getBlock(pos);
        auto& name=b.getTypeName();
        bool arm=pistonHead(b);
        bool contact=arm || name=="minecraft:moving_block" || (&b==pin.finalBlock && !b.isAir());
        if(!contact)return t-pin.start>3;
        if(!samePos(BlockPos(a->getPosition()),pos))a->teleportTo(pin.point,false,0,0,false);
        return false;
    });
}
LL_TYPE_INSTANCE_HOOK(MoveBlocks,ll::memory::HookPriority::Normal,PistonBlockActor,
    &PistonBlockActor::_spawnMovingBlocks,void,BlockSource& r){
    trackPiston(*this,r);
    if(enabled(Feature::endPortalSand))watchEndSand(*this,r);
    if(!enabled(Feature::gatewaySand) || int(r.getDimensionId())!=2 || r.getLevel().isClientSide())return origin(r);
    if(mState==PistonState::Expanding){watchSand(*this,r);return origin(r);}
    if(mState!=PistonState::Retracting || !mSticky)return origin(r);
    auto p=getPosition();
    auto dir=getFacingDir(r);
    auto landing=offset(p,dir,2);
    auto gate=offset(p,dir,3);
    auto const& list=mAttachedBlocks.get();
    bool pulls=std::any_of(list.begin(),list.end(),[&](auto const& b){return samePos(b,landing);});
    if(!pulls || dir.y!=0)return origin(r);
    auto const& sand=r.getBlock(landing);
    if(!isSand(sand.getTypeName()) || r.getBlock(gate).getTypeName()!="minecraft:end_gateway")return origin(r);
    if(r.getBlock({landing.x,landing.y-1,landing.z}).getTypeName()!="minecraft:bedrock")return origin(r);
    auto* be=r.getBlockEntity(gate);
    if(!be || be->getType()!=BlockActorType::EndGateway)return origin(r);
    auto& gw=*static_cast<EndGatewayBlockActor*>(be);
    if(enabled(Feature::diagnostics))note("Gateway | cd="+std::to_string(gw.mTeleportCooldown)+" exit="+coords(gw.mExitPortal.get()));
    auto lift=offset(p,dir);lift.y-=2;
    auto const& lower=r.getBlock(lift);
    if(lower.getTypeName()!="minecraft:piston" || lower.getState<int>(VanillaStates::FacingDirection()).value_or(-1)!=1)
        return origin(r);
    bool red=sand.getTypeName()=="minecraft:red_sand";
    bool ready=pairedGate(gw);
    origin(r);
    if(ready && r.getBlock(offset(p,dir)).getTypeName()=="minecraft:moving_block" &&
       r.getBlock(gate).getTypeName()=="minecraft:end_gateway" && r.getBlockEntity(gate)==be){
        if(r.getLevel().getLevelStorage().isShuttingDown())return;
        syncPending(r.getLevel());
        GateKey key{gate.x,gate.y,gate.z};
        if(pendingSand.size()>=128 && !pendingSand.contains(key)){note("Gateway | source limit");return;}
        auto& q=pendingSand[key];
        if(!queueSand(q.grains,red)){note("Gateway | queue full");return;}
        savePending(r.getLevel().getLevelStorage());
        if(enabled(Feature::diagnostics))note("Gateway | queued "+q.grains);
    }
}

// A carried piston can provide the paired block in the old machine. Recognize
// it by the actual orientation, without manufacturing invalid block entities.
static bool pistonName(std::string_view id){
    return id=="minecraft:piston" || id=="minecraft:sticky_piston";
}
static BlockPos pistonVector(int f){
    // Bedrock stores horizontal piston facings opposite to north/east names.
    switch(f){
    case 0:return {0,-1,0};case 1:return {0,1,0};
    case 2:return {0,0,1};case 3:return {0,0,-1};
    case 4:return {1,0,0};case 5:return {-1,0,0};
    default:return {0,0,0};
    }
}
static bool slimeAt(BlockSource& r,BlockPos const& p){
    auto const& id=r.getBlock(p).getTypeName();
    return id=="minecraft:slime" || id=="minecraft:slime_block";
}
#include "Air.h"
// A normal, retracted piston can be carried on a slime carriage. Work
// from the final movement list and never manufacture a mismatched actor.
static void pairCarried(BlockSource& r,BlockPos const& d,auto& list){
    if(list.empty() || list.size()>=12)return;
    auto listed=[&](BlockPos p){
        return std::any_of(list.begin(),list.end(),[&](auto const& q){return samePos(p,q);});
    };
    size_t original=list.size();
    for(size_t i=0;i<original && list.size()<12;i++){
        auto base=list[i];
        auto const& piston=r.getBlock(base);
        if(!pistonName(piston.getTypeName()))continue;
        auto normal=pistonVector(piston.getState<int>(VanillaStates::FacingDirection()).value_or(-1));
        if(normal.x*d.x+normal.y*d.y+normal.z*d.z!=0)continue;
        auto slime=offset(base,normal),target=offset(slime,d);
        auto next=offset(base,d);
        if(!r.areChunksFullyLoaded(slime,0) || !r.areChunksFullyLoaded(target,0) ||
           (!r.getBlock(next).isAir() && !listed(next)) || listed(slime) || listed(target) ||
           !slimeAt(r,slime) || r.getBlock(target).getTypeName()!="minecraft:bedrock" ||
           r.getBlockEntity(slime) || r.getBlockEntity(target))continue;
        auto* be=r.getBlockEntity(base);
        if(!be || be->getType()!=BlockActorType::PistonArm ||
           static_cast<PistonBlockActor*>(be)->mState!=PistonState::Retracted)continue;
        list.push_back(slime);
        if(enabled(Feature::diagnostics))note("Magic | paired "+coords(slime)+" -> "+coords(target));
    }
}
// The bell must actually move off the glass and lose support. Only
// substitute a fresh vanilla drop, never a placed block or an inventory.
struct BellMove { int dim; BlockPos to; uint64_t tick; std::set<int64_t> nearby; };
static std::vector<BellMove> bellMoves;
static auto nearBell(BlockSource& r,BlockPos q){
    Vec3 p(float(q.x),float(q.y),float(q.z));
    return r.getEntities({p-Vec3(.35f,.8f,.35f),p+Vec3(1.35f,1.35f,1.35f)},1.f,ActorType::ItemEntity);
}
static void trackBell(BlockSource& r,BlockPos p,BlockPos d,auto const& list){
    if(d.y || list.size()!=1 || bellMoves.size()>=64)return;
    auto from=offset(p,d),to=offset(from,d);
    if(!samePos(list.front(),from) || r.getBlock(from).getTypeName()!="minecraft:bell" ||
       !r.getBlock(to).isAir() || r.getBlock(offset(from,{0,-1,0})).getTypeName()!="minecraft:glass" ||
       !r.getBlock(offset(to,{0,-1,0})).isAir())return;
    bool side=false;
    for(int sign:{-1,1}){
        auto const& b=r.getBlock(offset(from,{d.z,0,-d.x},sign));
        if(b.getTypeName()=="minecraft:sticky_piston")side=true;
    }
    if(!side)return;
    BellMove job{int(r.getDimensionId()),to,r.getLevel().getCurrentTick().tickID,{}};
    for(auto* a:nearBell(r,to))if(a)job.nearby.insert(a->getOrCreateUniqueID().rawID);
    bellMoves.push_back(std::move(job));
    if(enabled(Feature::diagnostics))note("Magic | bell at "+coords(to));
}
static void bellStep(Level& level){
    auto now=level.getCurrentTick().tickID;
    std::erase_if(bellMoves,[&](BellMove& job){
        if(now-job.tick>10 || !enabled(Feature::magicWater))return true;
        auto dim=level.getDimension(job.dim).lock();
        if(!dim)return true;
        auto& r=dim->getBlockSourceFromMainChunkSource();
        if(!r.areChunksFullyLoaded(job.to,0))return true;
        if(!r.getBlock(job.to).isAir())return false;
        for(auto* a:nearBell(r,job.to)){
            if(!a || a->mRemoved || !a->isType(ActorType::ItemEntity) || job.nearby.contains(a->getOrCreateUniqueID().rawID))continue;
            auto& item=static_cast<ItemActor&>(*a).mItem.get();
            if(item.isNull() || item.mCount!=1 || item.mUserData || item.getTypeName()!="minecraft:bell")continue;
            auto* b=lookup("minecraft:water");
            if(!b)return true;
            ItemStack water;water.reinit(*b,1);
            if(water.isNull() || water.getTypeName()!="minecraft:water")return true;
            if(level.getSpawner().spawnItem(r,water,nullptr,a->getPosition(),10)){
                a->remove();
                if(enabled(Feature::diagnostics))note("Magic | water at "+coords(job.to));
            }
            return true;
        }
        return false;
    });
}
LL_TYPE_INSTANCE_HOOK(MagicPair,ll::memory::HookPriority::Normal,PistonBlockActor,
    &PistonBlockActor::_checkAttachedBlocks,bool,BlockSource& r){
    const bool ok=origin(r);
    if(!ok || r.getLevel().isClientSide() || mNewState!=PistonState::Expanding)return ok;
    auto& list=mAttachedBlocks.get();
    if(airEnabled() && list.size()==2)startAir(r,getPosition(),getFacingDir(r),list,mBreakBlocks.get());
    if(!mBreakBlocks->empty())return ok;
    if(enabled(Feature::magicWater))trackBell(r,getPosition(),getFacingDir(r),list);
    if(enabled(Feature::magicBedrock))pairCarried(r,getFacingDir(r),list);
    return ok;
}
