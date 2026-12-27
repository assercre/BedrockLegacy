// Resolve the two splash potions together. A single splash on a 1 HP
// target is replayed through vanilla on the next tick with its owner.
static std::string const immortalTag="BedrockLegacy:paired_splash";
struct PendingSplash {
    uint64_t tick;
    ActorUniqueID target,source,owner;
    MobEffect const* effect;
    int amp;
    float scale;
};
static std::map<int64_t,PendingSplash> splashes;
static thread_local bool replaySplash=false;
static bool immortal(Actor& a){
    return enabled(Feature::immortalMob) && !a.isPlayer() && !a.isClientSide() &&
        a.hasCategory(ActorCategory::Mob) && a.hasTag(immortalTag);
}
static void playSplash(Level& level,PendingSplash const& hit){
    auto* a=level.fetchEntity(hit.target,false);
    if(!a || !a->isAlive() || a->mRemoved)return;
    auto* owner=hit.owner.rawID?level.fetchEntity(hit.owner,false):nullptr;
    auto* source=level.fetchEntity(hit.source,false);
    replaySplash=true;
    hit.effect->applyInstantaneousEffect(source,owner,a,hit.amp,hit.scale);
    replaySplash=false;
}
static void finishSplashes(Level& level){
    auto t=level.getCurrentTick().tickID;
    for(auto it=splashes.begin();it!=splashes.end();){
        if(it->second.tick==t){++it;continue;}
        auto hit=it->second;it=splashes.erase(it);
        if(hit.tick<t)playSplash(level,hit);
    }
}
LL_TYPE_INSTANCE_HOOK(SplashPair,ll::memory::HookPriority::Normal,MobEffect,
                      &MobEffect::$applyInstantaneousEffect,void,Actor* source,Actor* owner,
                      Actor* target,int amp,float scale){
    auto vanilla=[&](){origin(source,owner,target,amp,scale);};
    if(!enabled(Feature::immortalMob) || replaySplash || !target || target->isPlayer() ||
       target->isClientSide() || !target->hasCategory(ActorCategory::Mob) || !target->isAlive() ||
       scale<=0.f || (mId!=uint(MobEffectIds::Harm) && mId!=uint(MobEffectIds::Heal)))return vanilla();
    if(enabled(Feature::diagnostics) && source && source->isType(ActorType::ThrownPotion))
        note("Splash | hit "+target->getTypeName()+" effect="+std::to_string(int(mId))+
             " hp="+std::to_string(target->getHealth())+" tick="+std::to_string(target->getLevel().getCurrentTick().tickID));
    bool harmful=(mId==uint(MobEffectIds::Harm))!=(target->hasCategory(ActorCategory::Undead) || target->hasFamily(HashedString("undead")));
    if(immortal(*target)){
        if(harmful){
            target->mInvulnerableTime=0;
            target->hurtByCause(float(target->getMaxHealth()+1),DamageCause::Magic);
            if(target->isAlive())target->kill();
            return;
        }
        return vanilla();
    }
    if(!source || !source->isType(ActorType::ThrownPotion) || target->getHealth()!=1)return vanilla();
    auto& level=target->getLevel();
    auto id=target->getOrCreateUniqueID();
    auto t=level.getCurrentTick().tickID;
    auto it=splashes.find(id.rawID);
    if(it!=splashes.end()){
        auto prev=it->second;
        splashes.erase(it);
        if(pairedInstantEffects(prev.tick,t,prev.effect->mId,mId) && target->addTag(immortalTag)){
            if(enabled(Feature::diagnostics))note("Splash | paired "+target->getTypeName());
            return;
        }
        playSplash(level,prev);
        if(!target->isAlive() || target->mRemoved)return;
        return vanilla();
    }
    if(splashes.size()>=256)return vanilla();
    splashes.emplace(id.rawID,PendingSplash{t,id,source->getOrCreateUniqueID(),
                     owner?owner->getOrCreateUniqueID():ActorUniqueID{},this,amp,scale});
}
