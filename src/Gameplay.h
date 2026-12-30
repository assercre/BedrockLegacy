// Block contact handlers are virtual. Resolve the slot through LeviLamina and
// the world registry, rather than relying on fixed per-build offsets.
static uintptr_t fireTarget=0,endTarget=0;
static uintptr_t contactTarget(char const* name){
    auto b=lookup(name);
    auto slot=ll::memory::getVtableIndex(&BlockType::entityInside);
    if(!b || b->getTypeName()!=name || !slot)return 0;
    auto const* table=ll::memory::dAccess<uintptr_t const*>(&b->getBlockType(),0);
    return table[*slot];
}
LL_TYPE_INSTANCE_HOOK(CampfireContact,ll::memory::HookPriority::Normal,BlockType,fireTarget,void,
                      BlockSource& r,BlockPos const& pos,Actor& a){
    if(!enabled(Feature::campfireXP) || a.mRemoved || a.isClientSide() || a.isType(ActorType::ItemEntity) ||
       a.isType(ActorType::Experience))return origin(r,pos,a);
    auto const& b=r.getBlock(pos);
    if(!isFire(b.getTypeName()) || b.getState<bool>(VanillaStates::Extinguished()).value_or(true))
        return origin(r,pos,a);
    auto id=b.getTypeName()=="minecraft:soul_campfire"?"minecraft:soul_fire":"minecraft:fire";
    auto fire=lookup(id);
    if(!fire || fire->getTypeName()!=id)return origin(r,pos,a);
    bool before=a.isOnFire();
    if(!a.isFireImmune() && !a.isInWaterOrRain()){
        auto state=a.getEntityContext().tryGetComponent<OnFireComponent>();
        if(!state || state->mOnFireTicks<150)a.setOnFire(8,true);
    }
    fire->getBlockType().entityInside(r,pos,a);
    if(enabled(Feature::diagnostics) && !before && !a.mRemoved && a.isOnFire())
        note("FIRE | "+a.getTypeName()+" ignited="+std::to_string(a.isOnFire()));
}
LL_TYPE_INSTANCE_HOOK(FastDeath,ll::memory::HookPriority::Normal,Mob,&Mob::$die,void,ActorDamageSource const& source){
    origin(source);
    if(!enabled(Feature::instantDeath) || isClientSide() || mRemoved || isPlayer() || isAlive())return;
    auto death=getEntityContext().tryGetComponent<DeathTickingComponent>();
    if(enabled(Feature::diagnostics))note("FastDeath | "+getTypeName()+" timer="+std::to_string(death?death->mTicks:-1));
    if(death && death->mType==DeathTickingType::Mob && death->mTicks>=0 && death->mTicks<19)
        death->mTicks=19;
}
using DamageCause=SharedTypes::Legacy::ActorDamageCause;
static Actor* mountFor(Actor&);
LL_TYPE_INSTANCE_HOOK(EndContact,ll::memory::HookPriority::Normal,BlockType,endTarget,void,
                      BlockSource& r,BlockPos const& pos,Actor& a){
    if(endSandContact(r,pos,a))return;
    if(a.mRemoved || a.isClientSide() || r.getBlock(pos).getTypeName()!="minecraft:end_portal")
        return origin(r,pos,a);
    auto transfer=[&](){
        if(enabled(Feature::riderPortal) && mountFor(a))return;
        origin(r,pos,a);
    };
    if(!enabled(Feature::endPortalLava))return transfer();
    if(!a.isAlive()){
        if(a.mLastHurtCause==DamageCause::Lava || a.mLastHurtCause==DamageCause::Fire)return;
        return transfer();
    }
    constexpr auto material=SharedTypes::v1_26_20::MaterialType::Lava;
    auto const& box=a.getAABB();
    bool submerged=Actor::isInLiquid(material,r,box,{});
    // A medium slime can clip the lava above the portal just enough to
    // take contact fire damage without passing the immersion test. Require
    // both a fresh direct fire hit and lava inside the actual body bounds.
    bool edge=!submerged && a.mWasHurtThisTick && a.mLastHurtCause==DamageCause::Fire &&
              r.containsMaterial(box,material);
    bool lava=submerged || edge;
    if(enabled(Feature::diagnostics))
        note("PortalLava | "+a.getTypeName()+" lava="+std::to_string(lava)+" hp="+std::to_string(a.getHealth())+
             " last="+std::to_string(int(a.mLastHurtCause))+" hurt="+std::to_string(a.mWasHurtThisTick)+
             " edge="+std::to_string(edge)+" y="+std::to_string(box.min.y)+".."+std::to_string(box.max.y));
    if(lava && !a.isFireImmune() && !(a.mWasHurtThisTick && a.mLastHurtCause==DamageCause::Lava)){
        // A wide actor may touch more than one portal block in a single tick.
        static thread_local uint64_t tick=0;
        static thread_local std::set<int64_t> handled;
        auto now=r.getLevel().getCurrentTick().tickID;
        if(now!=tick){handled.clear();tick=now;}
        if(!handled.insert(a.getOrCreateUniqueID().rawID).second)return transfer();
        a.hurtByCause(4.f,DamageCause::Lava);
        if(enabled(Feature::diagnostics))note("PortalLava | before transfer hp="+std::to_string(a.getHealth())+
            " "+a.getTypeName()+" edge="+std::to_string(edge));
        if(a.mRemoved || !a.isAlive())return;
    }
    transfer();
}

// Direct entity damage is shared by mobs and non-mob entities. Classify the
// original attacker and the actual projectile separately, including child sources.
static bool hostileProjectile(ActorType t){
    switch(t){
    case ActorType::EvocationFang:case ActorType::WitherSkull:case ActorType::WitherSkullDangerous:
    case ActorType::LargeFireball:case ActorType::SmallFireball:case ActorType::DragonFireball:
    case ActorType::ShulkerBullet:case ActorType::BreezeWindChargeProjectile:return true;
    default:return false;
    }
}
#include "Immortal.h"
static bool hostileHit(ActorDamageSource const& src,bool playerVictim){
    if(!src.isEntitySource())return false;
    auto owner=src.getEntityType(),direct=src.getDamagingEntityType();
    if(owner==ActorType::Player || direct==ActorType::Player)return false;
    bool monster=(unsigned(src.getEntityCategories()) & unsigned(ActorCategory::Monster))!=0;
    bool shot=hostileProjectile(owner) || hostileProjectile(direct);
    bool fromMob=monster || shot;
    switch(src.mCause){
    case DamageCause::Projectile:return fromMob;
    case DamageCause::Magic:
        return shot || owner==ActorType::EvocationIllager;
    case DamageCause::EntityAttack:
        return shot || (monster && !playerVictim);
    case DamageCause::EntityExplosion:
    case DamageCause::BlockExplosion:
        // Vanilla handles player explosion damage at its own difficulty.
        return !playerVictim && fromMob;
    default:return false;
    }
}
// Some 26.60 attacks go straight to Mob::_hurt. A shared call guard keeps
// the same hit from being scaled twice when it crosses both entry points.
struct HitScope {
    static inline thread_local HitScope* current=nullptr;
    Actor const* target;
    ActorDamageSource const* source;
    HitScope* old;
    HitScope(Actor const& a,ActorDamageSource const& s):target(&a),source(&s),old(current){current=this;}
    ~HitScope(){current=old;}
};
static ActorHurtResult dispatchDamage(Actor& a,ActorDamageSource const& src,float amount,auto&& apply){
    auto last=HitScope::current;
    if(a.isClientSide() || amount<=0.f || (last && last->target==&a && last->source==&src))return apply(amount);
    if(immortal(a) && a.isAlive() && src.mCause!=DamageCause::Magic && src.mCause!=DamageCause::Void &&
       src.mCause!=DamageCause::SelfDestruct && src.mCause!=DamageCause::Override){
        HitScope scope(a,src);
        // Keep one point in reserve while letting vanilla process the
        // actual attack (armor, hurt animation, cooldown and knockback).
        if(a.getHealth()<=1){
            if(a.mInvulnerableTime>0)return ActorHurtResult{};
            a.heal(1);
        }
        if(a.getHealth()<=1)return ActorHurtResult{};
        return apply(std::min(amount,float(a.getHealth()-1)));
    }
    if(!enabled(Feature::hostileScaling) || !src.isEntitySource())return apply(amount);
    auto difficulty=int(a.getLevel().getDifficulty());
    float value=hostileHit(src,a.isPlayer())?difficultyHit(amount,difficulty):amount;
    if(enabled(Feature::diagnostics))note("Scaling | "+a.getTypeName()+" cause="+std::to_string(int(src.mCause))+
        " owner="+std::to_string(int(src.getEntityType()))+" direct="+std::to_string(int(src.getDamagingEntityType()))+
        " difficulty="+std::to_string(difficulty)+" amount="+std::to_string(amount)+" -> "+std::to_string(value));
    if(value<=0.f)return ActorHurtResult{};
    HitScope scope(a,src);
    return apply(value);
}
LL_TYPE_INSTANCE_HOOK(DifficultyDamage,ll::memory::HookPriority::Normal,Actor,&Actor::hurt,ActorHurtResult,
                      ActorDamageSource const& src,float amount,HurtParameters const& opts){
    return dispatchDamage(*this,src,amount,[&](float v){return origin(src,v,opts);});
}
LL_TYPE_INSTANCE_HOOK(MobDifficulty,ll::memory::HookPriority::Normal,Mob,&Mob::$_hurt,ActorHurtResult,
                      ActorDamageSource const& src,float amount,HurtParameters const& opts){
    return dispatchDamage(*this,src,amount,[&](float v){return origin(src,v,opts);});
}
