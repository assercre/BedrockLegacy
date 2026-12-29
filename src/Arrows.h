// Included from Main.cpp inside namespace legacy. The original callback applies
// the potion, so attribution, difficulty, immunity and totems stay native.
struct ObserveEffect final : OnHitSubcomponent {
    OnHitSubcomponent* real;
    Actor* target;
    bool killed=false;
    bool rebound=false;
    bool allowPierce=false;
    ObserveEffect(OnHitSubcomponent* p,Actor* a):real(p),target(a){}
    void initFromDefinition(SharedTypes::v1_26_50::ProjectileOnHitSubcomponent const& def) override{real->initFromDefinition(def);}
    void writetoJSON(Json::Value& def) const override{real->writetoJSON(def);}
    char const* getName() const override{return real->getName();}
    void doOnHitEffect(Actor& a,ProjectileComponent& c) override{
        bool alive=target->isAlive();
        real->doOnHitEffect(a,c);
        killed=alive && !target->isAlive();
        if(killed ? allowPierce : rebound){
            if(killed)c.mShouldBounce=ProjectileComponent::ShouldBounce::No;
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
// The impact callback runs after the arrow effect. Suppress that second
// step only when the effect just killed this target, or when a shell
// is already deflecting the arrow. Do not reapply the potion or create an arrow.
struct AfterPotion final : OnHitSubcomponent {
    OnHitSubcomponent* real;
    ObserveEffect& effect;
    bool top;
    AfterPotion(OnHitSubcomponent* p,ObserveEffect& e,bool lift):real(p),effect(e),top(lift){}
    void initFromDefinition(SharedTypes::v1_26_50::ProjectileOnHitSubcomponent const& def) override{real->initFromDefinition(def);}
    void writetoJSON(Json::Value& def) const override{real->writetoJSON(def);}
    char const* getName() const override{return real->getName();}
    void doOnHitEffect(Actor& a,ProjectileComponent& c) override{
        if(!top && !(effect.killed && effect.allowPierce))real->doOnHitEffect(a,c);
    }
};
struct ArrowBounceScope {
    ProjectileComponent& c;
    ProjectileComponent::ShouldBounce original;
    explicit ArrowBounceScope(ProjectileComponent& proj):c(proj),original(proj.mShouldBounce){}
    ~ArrowBounceScope(){c.mShouldBounce=original;}
};
// A fixed shulker can have a vertical hitbox projecting through a floor.
// Only consider actual entity hits. A shulker below a tile cannot turn that
// tile into a spring. A normally opened, unobstructed shell is vulnerable.
static bool throughFloor(Actor& victim,Vec3 const& point){
    auto const& box=victim.getAABB();
    auto& r=victim.getDimension().getBlockSourceFromMainChunkSource();
    BlockPos tile(point);
    return shellThroughFloor(box.min.y,box.max.y,r.getMinHeight(),[&](int y){
        tile.y=y;
        return r.getBlock(tile)._isSolid();
    });
}
static void shellLift(ProjectileComponent& c,Actor& arrow,Vec3 point){
    // Start outside the collision box so the outgoing arrow cannot hit the
    // same shell on the way up. Keep normal drag, gravity and lifetime.
    point.y+=.015625f;
    arrow._setPos(point);
    c.mHitActor=false;
    c.mWasOnGround=false;
    c.mOnGroundTime=0;
    c.mShakeTime=0;
    // Clear the shell's projectile contact margin during the short arc,
    // so another target can collide with the arrow before it comes back.
    arrow.lerpMotion(Vec3(0,.22f,0));
}
LL_TYPE_INSTANCE_HOOK(ArrowHit,ll::memory::HookPriority::Normal,ProjectileComponent,&ProjectileComponent::onHit,void,
                       Actor& owner,HitResult const& hit){
    if((!enabled(Feature::F13) && !enabled(Feature::A1) && !enabled(Feature::A2)) || owner.isClientSide() || owner.mRemoved || !owner.isType(ActorType::Arrow))
        return origin(owner,hit);
    if(hit.mType!=HitResultType::Entity)return origin(owner,hit);
    auto& arrow=static_cast<Arrow&>(owner);
    auto const& effects=arrow.mMobEffects.get();
    if(effects.empty())return origin(owner,hit);
    Vec3 incoming=owner.getPosDelta();
    auto* victim=hit.getEntity();
    if(!victim || !victim->isAlive())return origin(owner,hit);
#ifdef LEGACY_GAME_LAB
    if(victim->isType(ActorType::Shulker)){
        note("T5 HIT peek="+std::to_string(int(victim->mEntityData->getInt8(64)))+" n="+std::to_string(effects.size()));
        for(auto const& fx:effects)note("T5 HIT effect="+std::to_string(fx.mId)+" ticks="+std::to_string(fx.mDuration->mValue));
    }
#endif
    bool shell=enabled(Feature::F13) && victim->isType(ActorType::Shulker);
    bool closed=shell && static_cast<Mob*>(victim)->getArmorValue()>=20;
    bool top=false;
    Vec3 contact=hit.mPos;
    if(shell){
        auto const& box=victim->getAABB();
        auto end=hit.mStartPos+hit.mRayDir;
        // Bedrock can report the ray start or the expanded margin. Use
        // the intersection with the actual box for an oblique shot.
        float t=shellTopFraction(hit.mStartPos.y,hit.mRayDir.y,box.max.y);
        if(t>=0.f){
            contact.x=hit.mStartPos.x+hit.mRayDir.x*t;
            contact.z=hit.mStartPos.z+hit.mRayDir.z*t;
        }
        bool supported=contact.x>=box.min.x && contact.x<=box.max.x &&
            contact.z>=box.min.z && contact.z<=box.max.z && (closed || throughFloor(*victim,contact));
        auto step=shellContact(supported,contact.y,box.max.y,incoming.y,end.y);
        if(step==ShellContact::passMargin){
            owner._setPos(end);
            return;
        }
        top=step==ShellContact::lift;
        contact.y=box.max.y;
    }
    auto const id=effects.front().mId;
    static HashedString const undead("undead");
    bool instant=effects.size()==1 && (id==6 || id==7) &&
        canKeep(id,victim->hasFamily(undead) || victim->hasCategory(ActorCategory::Undead));
    if(!closed && !top && !instant)return origin(owner,hit);
    OnHitSubcomponent** potion=nullptr;
    OnHitSubcomponent** impact=nullptr;
    for(auto& cmd:mOnHitCommands.get()){
        if(!cmd || !cmd->getName())continue;
        std::string_view name(cmd->getName());
        if(name=="arrow_effect")potion=&cmd;
        if(name=="impact_damage")impact=&cmd;
    }
    if(!potion || !impact)return origin(owner,hit);
    ObserveEffect check(*potion,victim);
    check.rebound=closed || top;
    check.allowPierce=instant;
    AfterPotion next(*impact,check,top);
    ArrowBounceScope bounce(*this);
    SafeSwap swapEffect(*potion,&check),swapImpact(*impact,&next);
    origin(owner,hit);
    if(!owner.mRemoved && check.killed && instant){
        mHitActor=false;
        owner.lerpMotion(incoming);
    }else if(!owner.mRemoved && top && !check.killed){
        shellLift(*this,owner,contact);
    }
    if(enabled(Feature::diagnostics)){
        if(closed)note("F13 | closed shell, removed="+std::to_string(bool(owner.mRemoved)));
        else if(top)note("F13 | projected shell");
        else note(check.killed ? "Arrow | lethal potion" : "Arrow | ordinary impact");
    }
}
