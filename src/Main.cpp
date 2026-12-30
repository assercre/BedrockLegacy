#define LL_MEMORY_OPERATORS
#include <ll/api/memory/MemoryOperators.h>
#include <ll/api/mod/RegisterHelper.h>
#include <ll/api/memory/Hook.h>
#include <ll/api/event/EventBus.h>
#ifndef LL_PLAT_C
#include <ll/api/event/player/PlayerDisconnectEvent.h>
#endif
#include <ll/api/event/world/ServerLevelTickEvent.h>
#include <ll/api/command/CommandRegistrar.h>
#include <mc/server/commands/ServerCommandOrigin.h>
#include <ll/api/event/server/ServerStoppingEvent.h>
#include <ll/api/service/Bedrock.h>
#include <mc/world/level/Level.h>
#include <mc/world/level/BlockTickingQueue.h>
#include <set>
#include <mc/world/level/dimension/DimensionArguments.h>
#include <mc/world/level/ActorDimensionTransferRequest.h>
#include <mc/deps/vanilla_components/StrictActorIDEntityContextPair.h>
#include <mc/entity/components/VehicleComponent.h>
#include <mc/world/level/chunk/LevelChunk.h>
#include <mc/world/phys/AABB.h>
#include <mc/world/actor/ActorCategory.h>
#include <mc/entity/components/death/DeathTickingComponent.h>
#include <mc/entity/components/OnFireComponent.h>
#include <mc/world/actor/ActorDamageSource.h>
#include <mc/world/actor/ActorHurtResult.h>
#include <mc/world/actor/HurtParameters.h>
#include <mc/legacy/ActorUniqueID.h>
#include <set>
#include <random>
#include <mc/world/level/BlockPalette.h>
#include <mc/world/item/SaveContext.h>
#include <atomic>
#include <mutex>
#include <mc/world/level/storage/loot/LootPool.h>
#include <mc/world/level/storage/loot/LootTable.h>
#include <mc/world/level/storage/loot/LootTableContext.h>
#include <mc/world/level/storage/loot/functions/LootItemFunction.h>
#include <mc/world/level/storage/loot/entries/LootItem.h>
static_assert(sizeof(DeathTickingComponent)==4);
#ifdef LEGACY_GAME_LAB
#include <mc/world/actor/item/ExperienceOrb.h>
#include <mc/server/SimulatedPlayer.h>
#include <mc/world/actor/ActorDamageByChildActorSource.h>
#endif
#include <mc/world/level/Spawner.h>
#ifdef LEGACY_BOX_LAB
#include <mc/world/level/block/actor/HopperBlockActor.h>
#endif
#include <mc/world/level/block/actor/ShulkerBoxBlockActor.h>
#include <mc/world/inventory/simulation/validation/ShulkerBoxContainerValidation.h>
#include <mc/world/item/ItemStack.h>
#include <mc/world/item/ItemUsedOnEventContext.h>
#include <mc/world/level/block/ResourceDropsContext.h>
#include <mc/deps/nbt/CompoundTagVariant.h>
#include <mc/world/level/BlockSource.h>
#include <mc/world/actor/SpawnGroupData.h>
#include <mc/world/level/chunk/EntityType.h>
#include <mc/world/actor/ActorSpawnRuleGroup.h>
#include <mc/world/actor/registry/SpawnGroupRegistry.h>
#include <mc/world/level/chunk/EntityTypeCache.h>
#include <mc/world/level/BedrockSpawner.h>
#include <mc/world/level/biome/SpawnConditions.h>
#include <mc/world/level/biome/Biome.h>
#include <mc/world/level/biome/registry/BiomeRegistry.h>
#include <mc/world/level/biome/MobSpawnerData.h>
#include <mc/world/level/biome/MobSpawnHerdInfo.h>
#include <mc/world/level/block/actor/DispenserBlockActor.h>
#include <mc/world/actor/ActorFlags.h>
#include <mc/entity/components/PushableByBlockComponent.h>
#include <mc/world/actor/player/Player.h>
#include <mc/world/actor/player/AbilitiesIndex.h>
#include <mc/world/gamemode/GameMode.h>
#include <mc/world/gamemode/InteractionResult.h>
#include <mc/world/item/enchanting/EnchantmentInstance.h>
#include <mc/deps/nbt/CompoundTag.h>
#include <mc/world/item/enchanting/EnchantUtils.h>
#include <mc/world/item/enchanting/ItemEnchants.h>
#include <mc/world/level/block/Block.h>
#include <mc/world/level/block/VanillaStates.h>
#include <mc/world/level/block/states/BlockStateVariant.h>
#include <mc/world/level/block/components/BlockRedstoneComponent.h>
#include <mc/world/level/block/PortalBlock.h>
#include <mc/world/level/block/CampfireBlock.h>
#include <mc/world/level/PortalForcer.h>
#include <mc/world/level/levelgen/feature/registry/FeatureRegistry.h>
#include <mc/world/level/levelgen/feature/IFeature.h>
#include <mc/world/level/IBlockWorldGenAPI.h>
#include <mc/world/actor/boss/WitherBoss.h>
#include <mc/world/actor/projectile/Fireball.h>
#include <mc/entity/components/DimensionTransitionComponent.h>
#include <mc/entity/components/MobHurtTimeComponent.h>
#include <mc/world/actor/ActorDefinitionGroup.h>
#include <mc/world/actor/ActorDefinitionIdentifier.h>
#include <mc/world/actor/Mob.h>
#include <mc/world/actor/monster/Monster.h>
#include <mc/world/effect/MobEffect.h>
#include <mc/world/actor/ActorDataIDs.h>
#include <mc/entity/components/SynchedActorDataComponent.h>
#include <mc/deps/vanilla_components/ActorDataDirtyFlagsComponent.h>
#include <mc/entity/components_json_legacy/EconomyTradeableComponent.h>
#include <mc/world/actor/projectile/Arrow.h>
#include <mc/world/effect/MobEffectIds.h>
#include <mc/entity/components_json_legacy/ProjectileComponent.h>
#include <mc/entity/components_json_legacy/OnHitSubcomponent.h>
#include <mc/entity/components/PortalCooldownDurationComponent.h>
#include <mc/world/phys/HitResult.h>
#include <mc/deps/json/Value.h>
#include <nlohmann/json.hpp>
#include <fstream>
#include <stdexcept>
#include <mc/world/redstone/circuit/CircuitSceneGraph.h>
#include <mc/world/level/storage/LevelStorage.h>
#include <mc/world/level/storage/GameRuleId.h>
#include <mc/world/level/storage/GameRules.h>
#include <mc/world/actor/item/PrimedTnt.h>
#include <mc/world/level/Tick.h>
#include <map>
#include "Rules.h"
#include "GateRouting.h"
#include "Settings.h"
#ifdef LL_PLAT_C
#include "TitleMenu.h"
#endif
#include <mc/world/actor/ActorFactory.h>
#include <mc/world/actor/item/FallingBlockActor.h>
#include <mc/world/level/block/actor/EndGatewayBlockActor.h>
#include <mc/world/level/block/actor/PistonBlockActor.h>
#include <mc/world/level/dimension/Dimension.h>
#include <mc/world/actor/item/ItemActor.h>
#ifdef LEGACY_LAB
#include <mc/server/SimulatedPlayer.h>

#include <mc/entity/components_json_legacy/TransformationComponent.h>
#include <mc/world/actor/ai/village/VillageManager.h>
#include <mc/world/actor/ai/village/Village.h>
#include <mc/world/actor/item/ExperienceOrb.h>
#endif

// Fallback for the abstract base vtable emitted for the local observer.
char const* OnHitSubcomponent::getName() const { return ""; }
// Local base-class defaults required by the SDK for constructing the proxy.
// TreeTarget overrides both calls and forwards to the original world target.
bool IBlockWorldGenAPI::canGetChunk()const{return false;}
LevelChunk* IBlockWorldGenAPI::getChunk(ChunkPos const&){return nullptr;}
namespace legacy {
static auto& logger(){ return ll::mod::NativeMod::current()->getLogger(); }
static void note(std::string const& s){if(enabled(Feature::diagnostics))logger().info(s);}
static bool settings(){
    settingsFile=ll::mod::NativeMod::current()->getConfigDir()/"config.json";
    fs::create_directories(settingsFile.parent_path());
    if(!upgradeFeatures(settingsFile))logger().warn("Read-only config, using in-memory defaults for missing options");
    loadFeatures(settingsFile);
    logger().info("BedrockLegacy 0.5.11 | active mask "+std::to_string(activeFeatures.load()));
    return true;
}
static std::string stringAt(Json::Value const& obj,char const* name){
    return obj.isObject() && obj.isMember(name) && obj[name].isString()?obj[name].asString(""):"";
}
// Change only the targeted vanilla fields while the game parses its definitions.
static int adjustTrades(Json::Value& group){
    if(!group.isObject() || !group.isMember("minecraft:economy_trade_table"))return 0;
    auto& table=group["minecraft:economy_trade_table"];
    if(!table.isObject() || !table.isMember("cured_discount") || !table.isMember("max_cured_discount"))return 0;
    auto& step=table["cured_discount"];
    auto& cap=table["max_cured_discount"];
    if(!step.isArray() || !cap.isArray() || step.size()!=2 || cap.size()!=2)return 0;
    for(int i=0;i<2;++i){
        int s=step[i].asInt(0);
        if(s!=(i==0 ? -25 : -20) || cap[i].asInt(0)!=s)return 0;
    }
    for(int i=0;i<2;++i)cap[i]=Json::Value(5*step[i].asInt(0));
    return 1;
}
static void patchActor(Json::Value& obj){
    auto const& view=static_cast<Json::Value const&>(obj);
    if(!view.isObject())return;
    auto id=stringAt(view["description"],"identifier");
    if(enabled(Feature::D1) && id=="minecraft:shulker" && view["components"].isMember("minecraft:pushable_by_block"))
        obj["components"].removeMember("minecraft:pushable_by_block");
    if(enabled(Feature::S7) && (id=="minecraft:zombie" || id=="minecraft:husk" || id=="minecraft:drowned" ||
         id=="minecraft:zombie_villager_v2" || id=="minecraft:zombie_villager" || id=="minecraft:zombie_pigman") &&
         view["component_groups"].isObject()){
        for(auto const& name:view["component_groups"].getMemberNames()){
            auto const& grp=view["component_groups"][name];
            if(name.find("baby")==name.npos || !grp["minecraft:collision_box"].isObject() ||
               grp["minecraft:scale"]["value"].asDouble(0)!=0.5)continue;
            auto& box=obj["component_groups"][name]["minecraft:collision_box"];
            box["width"]=Json::Value(0.60);box["height"]=Json::Value(1.90);
        }
    }
    if(enabled(Feature::D6) && id=="minecraft:villager_v2" && view["component_groups"].isObject()){
        auto& groups=obj["component_groups"];
        int changed=0;
        for(auto const& name:groups.getMemberNames())changed+=adjustTrades(groups[name]);
        if(changed && enabled(Feature::diagnostics))note("D6 | villager trade tables: "+std::to_string(changed));
    }
    if(enabled(Feature::D7) && id=="minecraft:drowned" && view["components"]["minecraft:shareables"]["items"].isArray()){
        auto& items=obj["components"]["minecraft:shareables"]["items"];
        int shell=-1,fork=-1;
        for(unsigned i=0;i<items.size();++i){
            auto name=stringAt(items[i],"item");
            if(name=="minecraft:nautilus_shell")shell=i;
            if(name=="minecraft:trident")fork=i;
        }
        if(shell>=0 && fork>=0 && items[shell]["priority"].asInt(-1)==1 && items[fork]["priority"].asInt(-1)==0){
            items[shell]["priority"]=Json::Value(0);
            items[fork]["priority"]=Json::Value(1);
            note("D7 | shell 0, trident 1");
        }
    }
}
using Names=std::unordered_set<std::string>;
// Configure the dimension before its chunk storage and block sources are built.
// Leave custom ranges, the Nether floor and vanilla terrain generation alone.
LL_TYPE_INSTANCE_HOOK(NetherHeight,ll::memory::HookPriority::Normal,Dimension,&Dimension::$ctor,void*,DimensionArguments&& args){
    auto& range=args.mHeightRange.get();
    if(enabled(Feature::netherRoof) && int(args.mDimId.get())==1 && range.mMin==0 && range.mMax==128){
        range.mMax=320;
        note("Roof | Nether build limit Y=319");
    }
    return origin(std::move(args));
}
LL_TYPE_INSTANCE_HOOK(Definitions,ll::memory::HookPriority::Normal,ActorDefinitionGroup,
    &ActorDefinitionGroup::_loadActorDefinition,ActorDefinitionGroup::LoadActorResult,
    Level& l,PackLoadContext& ctx,std::string const& path,Json::Value& root,Names& ids,LogArea area){
    if(root.isObject()){
        if(root.isMember("minecraft:entity"))patchActor(root["minecraft:entity"]);
        else patchActor(root);
    }
    return origin(l,ctx,path,root,ids,area);
}
// Keep the vanilla village check, stored coordinates and expiration callback.
LL_TYPE_INSTANCE_HOOK(Omen,ll::memory::HookPriority::Normal,Actor,&Actor::addEffect,void,MobEffectInstance const& fx){
    if(enabled(Feature::R2) && fx.mId==static_cast<uint>(MobEffectIds::RaidOmen) && !isClientSide() &&
       isType(ActorType::Player) && fx.mDuration->mValue==600){
        MobEffectInstance shortOmen(static_cast<uint>(MobEffectIds::RaidOmen),EffectDuration{});
        shortOmen.mDuration->mValue=1;
        shortOmen.mAmplifier=fx.mAmplifier;
        note("R2 | raid omen -> 1 tick");
        return origin(shortOmen);
    }
    origin(fx);
}
static thread_local bool cluster=false,searching=false;
struct PortalScope {
    PortalScope* previous;
    Actor* pig=nullptr;
    static inline thread_local PortalScope* active=nullptr;
    PortalScope():previous(active){active=this;}
    ~PortalScope(){active=previous;}
};
LL_TYPE_STATIC_HOOK(Portal,ll::memory::HookPriority::Normal,PortalBlock,&PortalBlock::_tick,void,
                     BlockSource& region,BlockPos const& pos,Random& random){
    if(!enabled(Feature::S5))return origin(region,pos,random);
    PortalScope scope;
    origin(region,pos,random);
    if(auto* p=scope.pig; p && !p->mRemoved){
        if(auto cd=p->getEntityContext().tryGetComponent<PortalCooldownDurationComponent>()){
            if(enabled(Feature::diagnostics))note("S5 | birth cooldown: "+std::to_string(cd->mCurrentPortalCooldownTicks));
            cd->mCurrentPortalCooldownTicks=0;
        }
    }
}
static thread_local bool dimSpawn=false;
static bool commonEnemy(std::string_view id){
    if(id.starts_with("minecraft:"))id.remove_prefix(10);
    for(auto n:{"zombie","zombie_villager","zombie_villager_v2","husk","skeleton","stray","creeper","spider","enderman","witch","bogged"})
        if(id==n)return true;
    return false;
}
LL_TYPE_INSTANCE_HOOK(SpawnLight,ll::memory::HookPriority::Normal,BlockSource,&BlockSource::getBrightnessPair,BrightnessPair,BlockPos const& p){
    auto light=origin(p);
    if(dimSpawn && light.block->mValue>=1 && light.block->mValue<=7){
        light.block->mValue=0;
    }
    return light;
}
LL_TYPE_INSTANCE_HOOK(Cluster,ll::memory::HookPriority::Normal,BedrockSpawner,&BedrockSpawner::_spawnMobInCluster,void,
    BlockSource& region,ActorDefinitionIdentifier const& id,BlockPos const& pos,SpawnConditions const& cond,std::vector<Mob*>& group){
    ScopedFlag shade(dimSpawn,enabled(Feature::S2) && int(region.getDimensionId())==0 && commonEnemy(id.mIdentifier.get()));
    ScopedFlag guard(cluster);
    origin(region,id,pos,cond,group);
}
LL_TYPE_INSTANCE_HOOK(CreateMob,ll::memory::HookPriority::Normal,Spawner,&Spawner::$spawnMob,Mob*,
    BlockSource& region,ActorDefinitionIdentifier const& id,Actor* source,Vec3 const& pos,bool natural,bool surface,bool cage){
    Vec3 target=pos;
    if(atCenter(pos.x,pos.z,natural,cage,cluster)){
        target.x=std::floor(pos.x); target.z=std::floor(pos.z);
        if(enabled(Feature::diagnostics))note("S1 | "+id.mIdentifier.get()+" "+std::to_string(target.x)+","+std::to_string(target.z));
    }
    ScopedFlag regular(searching,searching && cluster && natural && !cage);
    ScopedFlag nested(cluster,false);
    auto* mob=origin(region,id,source,target,natural,surface,cage);
#ifdef LEGACY_LAB
    if(nested.saved && target.x>=21 && target.x<40 && target.y>158 && target.y<161){
        note("LAB cluster "+id.mIdentifier.get()+" "+std::to_string(target.x)+","+std::to_string(target.z)+(mob?" spawned":" rejected"));
    }
#endif
    if(PortalScope::active && mob && isPortalSpawn(id.mIdentifier.get()) && mob->isType(ActorType::PigZombie))
        PortalScope::active->pig=mob;
    return mob;
}

// The registry belongs to the current level. During spawn checks sample a
// snow layer, then let real plant collision move actors during normal physics.
// No chunk writes and no changes to the plants' block definitions.
static std::atomic<Block const*> snow{nullptr};
static std::atomic<Block const*> plain{nullptr};
static std::atomic<Block const*> bloom{nullptr};
LL_TYPE_INSTANCE_HOOK(SpawnTick,ll::memory::HookPriority::Normal,BedrockSpawner,&BedrockSpawner::$tick,void,
    BlockSource& region,LevelChunkVolumeData const& volume,ChunkPos const chunk){
    ScopedFlag guard(searching,(enabled(Feature::azalea) || enabled(Feature::floweringAzalea)) && snow.load());
    origin(region,volume,chunk);
}
// Only the redstone graph sees enabled sea lanterns or beacons as conductors.
// All ordinary block queries and every unrelated block keep their vanilla values.
static thread_local bool circuit=false;
static std::atomic<Block const*> sea{nullptr};
static std::atomic<Block const*> beacon{nullptr};
static std::atomic<Block const*> rock{nullptr};
static bool pistonHead(Block const& b){
    auto& n=b.getTypeName();
    return n=="minecraft:piston_arm_collision"||n=="minecraft:sticky_piston_arm_collision";
}
LL_TYPE_INSTANCE_HOOK(Circuit,ll::memory::HookPriority::Normal,CircuitSceneGraph,&CircuitSceneGraph::update,void,BlockSource* r){
    ScopedFlag guard(circuit,(enabled(Feature::seaLantern)||enabled(Feature::D3a)) && rock.load() && r && !r->getLevel().isClientSide());
    origin(r);
}
using GetBlockAt=Block const& (BlockSource::*)(BlockPos const&) const;
LL_TYPE_INSTANCE_HOOK(PlantSample,ll::memory::HookPriority::Normal,BlockSource,
    static_cast<GetBlockAt>(&BlockSource::$getBlock),Block const&,BlockPos const& p) {
    auto const& b=origin(p);
    // A worker may still be in SpawnTick or Circuit while the server
    // disables this mod. Never dereference a second load of the registry
    // pointer after logging, which may block while shutdown proceeds.
    if(circuit){
        auto* conductor=rock.load();
        if(conductor && ((&b==sea.load() && enabled(Feature::seaLantern)) ||
                         (&b==beacon.load() && enabled(Feature::D3a))))return *conductor;
    }
    if(searching){
        auto* layer=snow.load();
        if(layer && ((&b==plain.load() && enabled(Feature::azalea)) ||
                     (&b==bloom.load() && enabled(Feature::floweringAzalea)))){
            if(enabled(Feature::diagnostics)){static thread_local unsigned cnt=0;if(cnt<10){++cnt;note("Snow sample | "+b.getTypeName());}}
            if(snow.load()==layer)return *layer;
        }
    }
    return b;
}
static void correctTradeDiscount(Actor& a){
    constexpr auto low=static_cast<ushort>(ActorDataIDs::LowTierCuredTradeDiscount);
    constexpr auto high=static_cast<ushort>(ActorDataIDs::HighTierCuredTradeDiscount);
    auto& d=a.mEntityData.get();
    if(!d.hasData(low) || d.getInt(low)!=-45 || !d.hasData(high))return;
    int corrected=correctedDiscount(-45,d.getInt(high));
    if(corrected==-45)return;
    auto c=a.getEntityContext().tryGetComponent<EconomyTradeableComponent>();
    if(!c || c->mCuredDiscount->rangeMin!=-25 || c->mCuredDiscount->rangeMax!=-20 ||
       c->mMaxCuredDiscount->rangeMin!=-125 || c->mMaxCuredDiscount->rangeMax!=-100)return;
    auto& data=d.mData.get()->mData.get();
    auto& items=data.mItemsArray.get();
    if(items.size()<=low || !items[low] || items[low]->getId()!=low || !items[low]->setData(int(corrected)))return;
    data.mDirtyFlags->set(low);
    d.mDirtyFlags.get()->mDirtyFlags->set(low);
    a.onSynchedDataUpdate(low);
    if(enabled(Feature::diagnostics))note("D6 | low tier "+std::to_string(corrected));
}
static void findRide(Actor&,BlockSource&);
LL_TYPE_INSTANCE_HOOK(ActorTick,ll::memory::HookPriority::Normal,Actor,&Actor::tick,bool,BlockSource& reg){
    // Read the menu selection once. Skip rider checks on unmounted mobs.
    if(mRemoved || isClientSide())return origin(reg);
    const Mask flags=activeFeatures.load(std::memory_order_relaxed);
    auto const kind=getEntityTypeId();
    if((flags&(bit(Feature::riderPortal)|bit(Feature::riderGateway))) && hasPassenger())findRide(*this,reg);
    if(kind==ActorType::Shulker && has(flags,Feature::D1) && !mRemoved && !getVehicle() && isAlive()){
        auto const t=getLevel().getCurrentTick().tickID;
        if(t%10==0 && pistonHead(reg.getBlock(BlockPos(getPosition())))){
            if(!mInvulnerable && mInvulnerableTime<=0 && !mWasHurtThisTick){
                using Cause=SharedTypes::Legacy::ActorDamageCause;
                auto hp=getHealth();
                auto ok=hurtByCause(2.f,Cause::Suffocation);
                // The arm is a partial block. Some shulkers reject the vanilla
                // in-wall hit even when their own cell is occupied by the arm.
                if(!ok && !mRemoved && isAlive() && getHealth()==hp)heal(-2);
                if(enabled(Feature::diagnostics))note("D1 | head "+std::to_string(hp)+" -> "+std::to_string(getHealth()));
            }
        }
    }
    if(kind==ActorType::WitherBoss && !mRemoved && isAlive()){
        auto& w=*static_cast<WitherBoss*>(static_cast<Actor*>(this));
        if(w.mSpawningFrames<=0){
            if(enabled(Feature::witherBreak) && w.mDestroyBlocksTick>10)w.mDestroyBlocksTick=w.mDestroyBlocksTick==20?10:9;
            if(enabled(Feature::witherHits) && w.mInvulnerableTime>10)w.mInvulnerableTime=10;
        }
    }
    if(kind==ActorType::VillagerV2 && has(flags,Feature::D6) && !mRemoved)correctTradeDiscount(*this);
    if(kind==ActorType::Experience && has(flags,Feature::campfireXP) && !mRemoved){
        auto const& v=getPosition();
        BlockPos pos{int(std::floor(v.x)),int(std::floor(v.y)),int(std::floor(v.z))};
        if(v.y-pos.y>0.51f)return origin(reg);
        auto const& b=reg.getBlock(pos);
        if(isFire(b.getTypeName()) &&
           !b.getState<bool>(VanillaStates::Extinguished()).value_or(true)){
            if(has(flags,Feature::diagnostics))note("Campfire | removed XP orb");
            remove();
            return false;
        }
    }
    return origin(reg);
}

#include "Arrows.h"
static Block const* lookup(char const* n);
static void portalTicket(Level&,int,BlockPos);
#include "Machines.h"
#include "Nesting.h"
#ifdef LEGACY_BOX_LAB
#include "../tests/BoxProbe.h"
#endif
static Block const* lookup(char const* n) {
    auto block=Block::tryGetFromRegistry(HashedString(n));
    return block ? &*block : nullptr;
}
#include "Legacy5.h"
#include "Gameplay.h"
#include "Loot.h"
#include "Weak.h"
#include "Travel.h"
#include "Trees.h"
#ifdef LEGACY_GAME_LAB
#include "../tests/GameplayProbe.h"
#include "../tests/Legacy5Probe.h"
#endif
#ifdef LEGACY_LAB
#include "../tests/Probe.h"
#endif
class Plugin {
    // An event can already have been dispatched when the mod is disabled.
    // Drain its state changes before detaching hooks or clearing world data.
    std::recursive_mutex eventGuard;
    bool acceptingEvents=false;
    ll::event::ListenerPtr tick,disconnect,stopping;
    std::vector<bool(*)(bool)> stop;
    Level const* current=nullptr;
#ifdef LL_PLAT_C
    static constexpr bool interactive=true;
    title::Menu menu;
#else
    static constexpr bool interactive=false;
#endif
    template<class T> void use(bool on,char const* name){
        if(!interactive && !on)return;
        if(T::hook(true)!=0)throw std::runtime_error(std::string("hook failed: ")+name);
        stop.push_back(&T::unhook);
    }
    bool netherHook=false,treeHook=false,fireHook=false,portalHook=false;
    void blocks(){
        if(!netherHook && (interactive || enabled(Feature::entityPortal) || enabled(Feature::riderPortal))){
            netherTarget=contactTarget("minecraft:portal");
            if(netherTarget && netherTarget!=contactTarget("minecraft:air") && netherTarget!=contactTarget("minecraft:end_portal") &&
              NetherContact::hook(true)==0){stop.push_back(&NetherContact::unhook);netherHook=true;note("Travel | ready");}
        }
        if((interactive || enabled(Feature::campfireXP)) && !fireHook){
            fireTarget=contactTarget("minecraft:campfire");
            if(fireTarget && fireTarget==contactTarget("minecraft:soul_campfire") &&
               fireTarget!=contactTarget("minecraft:fire") && fireTarget!=contactTarget("minecraft:soul_fire") &&
               CampfireContact::hook(true)==0){
                stop.push_back(&CampfireContact::unhook);fireHook=true;
                note("FIRE | ready");
            }else logger().error("Campfire contact handler unavailable");
        }
        if((interactive || enabled(Feature::endPortalLava) || enabled(Feature::endPortalSand) || enabled(Feature::riderPortal)) && !portalHook){
            endTarget=contactTarget("minecraft:end_portal");
            if(endTarget && endTarget!=fireTarget && endTarget!=contactTarget("minecraft:air") &&
               EndContact::hook(true)==0){
                stop.push_back(&EndContact::unhook);portalHook=true;
                note("PortalLava | ready");
            }else logger().error("End contact handler unavailable");
        }
        if(interactive || enabled(Feature::azalea) || enabled(Feature::floweringAzalea)){
            snow=nullptr;
            auto plant=[](char const* id)->Block const* {
                auto const* b=lookup(id);
                return b && b->getTypeName()==id ? b : nullptr;
            };
            plain=plant("minecraft:azalea");
            bloom=plant("minecraft:flowering_azalea");
            snow=lookup("minecraft:snow_layer");
            if(!snow || (enabled(Feature::azalea) && !plain) || (enabled(Feature::floweringAzalea) && !bloom))
                logger().warn("Missing block state for azalea spawn checks");
        }
        if(!interactive && !enabled(Feature::seaLantern) && !enabled(Feature::D3a))return;
        rock=nullptr;
        beacon=lookup("minecraft:beacon");
        sea=lookup("minecraft:sea_lantern");
        rock=lookup("minecraft:stone");
        if(!sea || !rock)logger().warn("sea lantern or conductor missing");
        else if(enabled(Feature::seaLantern))note("Sea lantern | circuit check enabled");
    }
public:
    bool loaded=false,roofLoaded=false;
    bool load(){
        try{if(!settings())return false;
            if(interactive||enabled(Feature::D6)||enabled(Feature::D7)||enabled(Feature::D1)||enabled(Feature::S7)){if(Definitions::hook(true)!=0)return false;loaded=true;}
            if(interactive||enabled(Feature::netherRoof)){
                if(NetherHeight::hook(true)!=0){unload();return false;}
                roofLoaded=true;
            }
            return true;
        }catch(std::exception const& err){logger().error(std::string(err.what()));return false;}
    }
    bool unload(){
        if(roofLoaded)NetherHeight::unhook(true);
        if(loaded)Definitions::unhook(true);
        roofLoaded=loaded=false;
        return true;
    }
    bool enable(){
        try{
            stop.reserve(44);
#define INSTALL(t,flag) use<t>((flag),#t)
            INSTALL(Omen,enabled(Feature::R2));
            INSTALL(ArrowHit,enabled(Feature::F13)||enabled(Feature::A1)||enabled(Feature::A2));
            INSTALL(Portal,enabled(Feature::S5));
            INSTALL(EndSandBreak,enabled(Feature::endPortalSand));
            INSTALL(MoveBlocks,enabled(Feature::gatewaySand)||enabled(Feature::endPortalSand)||enabled(Feature::D1));
            INSTALL(MagicPair,enabled(Feature::magicWater)||enabled(Feature::magicBedrock)||enabled(Feature::infiniteBlock)||enabled(Feature::airBedrock)||enabled(Feature::portalBlock));
            INSTALL(BoxInput,enabled(Feature::shulkerNesting));
            INSTALL(BoxScreen,enabled(Feature::shulkerNesting));
            INSTALL(SpawnLight,enabled(Feature::S2));
            INSTALL(Cluster,enabled(Feature::S2)||enabled(Feature::S1)||enabled(Feature::azalea)||enabled(Feature::floweringAzalea));
            INSTALL(CreateMob,enabled(Feature::S1)||enabled(Feature::S5)||enabled(Feature::azalea)||enabled(Feature::floweringAzalea));
            INSTALL(SpawnTick,enabled(Feature::azalea)||enabled(Feature::floweringAzalea));
            INSTALL(Circuit,enabled(Feature::seaLantern)||enabled(Feature::D3a));
            INSTALL(PlantSample,enabled(Feature::D3a)||enabled(Feature::seaLantern)||enabled(Feature::azalea)||enabled(Feature::floweringAzalea));
            INSTALL(SplashPair,enabled(Feature::immortalMob));
            INSTALL(DifficultyDamage,enabled(Feature::hostileScaling)||enabled(Feature::immortalMob));
            INSTALL(MobDifficulty,enabled(Feature::hostileScaling)||enabled(Feature::immortalMob));
            INSTALL(LootRoll,enabled(Feature::zeroLooting)||enabled(Feature::R1));
            INSTALL(FastDeath,enabled(Feature::instantDeath));
            INSTALL(BookLevel,enabled(Feature::D4));
            INSTALL(ItemUse,enabled(Feature::gatewayBlocks)||enabled(Feature::D5)||enabled(Feature::pickleBedrock));
            INSTALL(GateTransfer,enabled(Feature::gatewayBlocks)||enabled(Feature::javaWeakLoading));
            INSTALL(ActorTick,enabled(Feature::D1)||enabled(Feature::riderGateway)||enabled(Feature::riderPortal)||enabled(Feature::campfireXP)||enabled(Feature::D6)||enabled(Feature::witherBreak)||enabled(Feature::witherHits));
            INSTALL(LazyTransfer,enabled(Feature::javaWeakLoading));
            INSTALL(ShotPortal,enabled(Feature::projectilePortal));



#undef INSTALL
            {std::lock_guard lock(eventGuard);acceptingEvents=true;}
            tick=ll::event::EventBus::getInstance().emplaceListener<ll::event::ServerLevelTickEvent>([this](auto& e){
                std::lock_guard lock(eventGuard);
                if(!acceptingEvents || e.level().getLevelStorage().isShuttingDown())return;
                auto& world=e.level();
                auto now=world.getCurrentTick().tickID;
                if(current!=&world || now<lastAreaTick || ticketWorld!=world.getLevelStorage().getFullPath().value){
                    restoreAreas(world);
                    loadRideLinks(world.getLevelStorage());
                }
                lastAreaTick=now;
                if(!crossings.empty())finishRides(world);
                bool weak=enabled(Feature::javaWeakLoading);
                if(weak || !tickets.empty()){
                    std::set<LazyKey> cells;
                    if(weak)pearlStep(world);
                    areaStep(world,cells);
                    if(weak)tickLazy(world,cells);
                }
                if(!pinning.empty() && current==&e.level())shellTick(e.level());
                if(enabled(Feature::gatewayBlocks)||enabled(Feature::gatewaySand)||enabled(Feature::endPortalSand))gatewayStep(e.level());
                if(!bellMoves.empty())bellStep(e.level());
                if(!splashes.empty() && current==&e.level())finishSplashes(e.level());
                if(airEnabled())airStep(e.level());
#ifdef LEGACY_BOX_LAB
                inspectLabBoxes(e.level());
#endif
                if(current!=&e.level()){
                    pinning.clear();splashes.clear();bellMoves.clear();blocks();current=&e.level();riverHerds(e.level());
                    if(interactive || treeOptions()){
                        treeBindings(e.level());
                        if(!treeHook && treeTarget && TreePlace::hook(true)==0){
                            stop.push_back(&TreePlace::unhook);treeHook=true;
                        }
                        note("Trees | bindings "+std::to_string(trees.size()));
                    }
                }
#ifdef LEGACY_GAME_LAB
                gameplayProbe(e.level());legacy5Probe(e.level());
#endif
#ifdef LEGACY_LAB
                labTick(e.level());
#endif
            });
#ifndef LL_PLAT_C
            if(enabled(Feature::gatewayBlocks)){
                disconnect=ll::event::EventBus::getInstance().emplaceListener<ll::event::PlayerDisconnectEvent>(
                    [this](auto& e){
                        std::lock_guard lock(eventGuard);
                        if(acceptingEvents)leaveIsland(e.self());
                    });
                if(!disconnect)throw std::runtime_error("could not register disconnect");
            }
#endif
            if(!tick)throw std::runtime_error("could not register server tick");
            stopping=ll::event::EventBus::getInstance().emplaceListener<ll::event::ServerStoppingEvent>([this](auto&){
                std::lock_guard lock(eventGuard);
                auto world=ll::service::getLevel();
                if(acceptingEvents && world && current==&*world && !tickets.empty() && !world->getLevelStorage().isShuttingDown()){
                    std::set<LazyKey> unused;
                    areaStep(*world,unused,true);
                }
                current=nullptr;
            });
#ifdef LL_PLAT_C
            if(!menu.start())throw std::runtime_error("could not register title menu");
#endif
            return true;
        }catch(std::exception const& err){logger().error(std::string(err.what()));disable();return false;}
    }
    bool disable(){
        {
            std::lock_guard lock(eventGuard);
            acceptingEvents=false;
            // Stop new substitutions before detaching hooks. The original
            // BlockSource result remains valid throughout the native call.
            snow=nullptr;rock=nullptr;
        }
#ifdef LL_PLAT_C
        menu.stop();
#endif
        if(stopping){ll::event::EventBus::getInstance().removeListener(stopping);stopping.reset();}
        if(disconnect){ll::event::EventBus::getInstance().removeListener(disconnect);disconnect.reset();}
        if(tick){ll::event::EventBus::getInstance().removeListener(tick);tick.reset();}
        while(!stop.empty()){stop.back()(true);stop.pop_back();}
        tickets.clear();ticketWorld.clear();crossings.clear();pinning.clear();splashes.clear();netherHook=false;trees.clear();treeHook=false;resetGateQueues();resetAir();bellMoves.clear();fireHook=false;portalHook=false;
        sea=nullptr;beacon=nullptr;plain=nullptr;bloom=nullptr;current=nullptr;
        return true;
    }
};
}
static legacy::Plugin plugin;
LL_REGISTER_MOD(legacy::Plugin,plugin)
