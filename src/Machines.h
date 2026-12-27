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
static LevelStorage* activeStorage=nullptr;
static void resetGateQueues(){
    pendingSand.clear();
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
    activeStorage=&db;world=name;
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
static void gatewayStep(Level& level){
    if(!enabled(Feature::gatewaySand) || level.getLevelStorage().isShuttingDown())return;
    syncPending(level);
    if(pendingSand.empty())return;
    auto dimension=level.getDimension(2).lock();
    if(!dimension)return;
    auto& r=dimension->getBlockSourceFromMainChunkSource();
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
    if(!enabled(Feature::gatewaySand) || mState!=PistonState::Retracting || !mSticky || int(r.getDimensionId())!=2 || r.getLevel().isClientSide())return origin(r);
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
// Do not construct mismatched block entities or write air over the target.
// Supply the paired slime to a successful, ordinary expansion only.
LL_TYPE_INSTANCE_HOOK(MagicPair,ll::memory::HookPriority::Normal,PistonBlockActor,
    &PistonBlockActor::_checkAttachedBlocks,bool,BlockSource& r){
    const bool ok=origin(r);
    auto& list=mAttachedBlocks.get();
    if(ok && mNewState==PistonState::Expanding && airEnabled() && list.size()==2 && !r.getLevel().isClientSide())
        startAir(r,getPosition(),getFacingDir(r),list,mBreakBlocks.get());
    if(!enabled(Feature::magicBedrock) || !ok || r.getLevel().isClientSide() || mNewState!=PistonState::Expanding ||
       list.size()!=1 || !mBreakBlocks->empty())return ok;
    const auto d=getFacingDir(r);
    const auto base=offset(getPosition(),d);
    if(!samePos(base,list.front()))return ok;
    auto const& piston=r.getBlock(base);
    if(!pistonName(piston.getTypeName()) || !r.getBlock(offset(base,d)).isAir())return ok;
    auto normal=pistonVector(piston.getState<int>(VanillaStates::FacingDirection()).value_or(-1));
    if(normal.x*d.x+normal.y*d.y+normal.z*d.z!=0)return ok;
    auto const slime=offset(base,normal);
    auto const target=offset(slime,d);
    if(!slimeAt(r,slime) || r.getBlock(target).getTypeName()!="minecraft:bedrock")return ok;
    auto* be=r.getBlockEntity(base);
    if(!be || be->getType()!=BlockActorType::PistonArm ||
       static_cast<PistonBlockActor*>(be)->mState!=PistonState::Retracted)return ok;
    if(r.getBlockEntity(slime) || r.getBlockEntity(target))return ok;
    list.push_back(slime);
    if(enabled(Feature::diagnostics))note("Magic | paired "+coords(slime)+" -> "+coords(target));
    return ok;
}
