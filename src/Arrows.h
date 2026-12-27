// Included from Main.cpp inside namespace legacy. The original callback applies
// the potion, so attribution, difficulty, immunity and totems stay native.
struct ObserveEffect final : OnHitSubcomponent {
    OnHitSubcomponent* real;
    Actor* target;
    bool killed=false;
    bool closedShell=false;
    ObserveEffect(OnHitSubcomponent* p,Actor* a):real(p),target(a){}
    void initFromDefinition(SharedTypes::v1_26_50::ProjectileOnHitSubcomponent const& def) override{real->initFromDefinition(def);}
    void writetoJSON(Json::Value& def) const override{real->writetoJSON(def);}
    char const* getName() const override{return real->getName();}
    void doOnHitEffect(Actor& a,ProjectileComponent& c) override{
        bool alive=target->isAlive();
        real->doOnHitEffect(a,c);
        killed=alive && !target->isAlive();
        if(killed || closedShell){
            c.mHitState->mDamageOrEffectsApplied=false;
            c.mHitState->mDestroyOnHit=false;
        }
    }
};
struct SafeSwap{
    OnHitSubcomponent*& slot;
    OnHitSubcomponent* saved;
    SafeSwap(OnHitSubcomponent*& p,OnHitSubcomponent* alt):slot(p),saved(p){slot=alt;}
    ~SafeSwap(){slot=saved;}
};
LL_TYPE_INSTANCE_HOOK(ArrowHit,ll::memory::HookPriority::Normal,ProjectileComponent,&ProjectileComponent::onHit,void,
                       Actor& owner,HitResult const& hit){
    if((!enabled(Feature::F13) && !enabled(Feature::A1) && !enabled(Feature::A2)) || owner.isClientSide() || hit.mType!=HitResultType::Entity || !owner.isType(ActorType::Arrow))
        return origin(owner,hit);
    auto* victim=hit.getEntity();
    if(!victim || !victim->isAlive())return origin(owner,hit);
    auto& arrow=static_cast<Arrow&>(owner);
    auto const& effects=arrow.mMobEffects.get();
#ifdef LEGACY_GAME_LAB
    if(victim->isType(ActorType::Shulker)){
        note("T5 HIT peek="+std::to_string(int(victim->mEntityData->getInt8(64)))+" n="+std::to_string(effects.size()));
        for(auto const& fx:effects)note("T5 HIT effect="+std::to_string(fx.mId)+" ticks="+std::to_string(fx.mDuration->mValue));
    }
#endif
    if(enabled(Feature::F13) && !effects.empty() && victim->isType(ActorType::Shulker)
       && static_cast<Mob*>(victim)->getArmorValue()>=20){
        for(auto& cmd:mOnHitCommands.get()){
            if(!cmd || !cmd->getName() || std::string_view(cmd->getName())!="arrow_effect")continue;
            ObserveEffect check(cmd,victim);
            check.closedShell=true;
            SafeSwap guard(cmd,&check);
            origin(owner,hit);
            if(enabled(Feature::diagnostics))note("F13 | closed shell, removed="+std::to_string(bool(owner.mRemoved)));
            return;
        }
    }
    if(effects.size()!=1)return origin(owner,hit);
    auto const id=effects.front().mId;
    if(id!=6 && id!=7)return origin(owner,hit);
    static HashedString const undead("undead");
    if(!canKeep(id,victim->hasFamily(undead) || victim->hasCategory(ActorCategory::Undead)))
        return origin(owner,hit);
    for(auto& cmd:mOnHitCommands.get()){
        if(!cmd || !cmd->getName() || std::string_view(cmd->getName())!="arrow_effect")continue;
        ObserveEffect check(cmd,victim);
        SafeSwap guard(cmd,&check);
        origin(owner,hit);
        if(enabled(Feature::diagnostics))note(check.killed ? "Arrow | lethal potion" : "Arrow | ordinary impact");
        return;
    }
    origin(owner,hit);
}
