// Dedicated isolated lab only.
static void gameplayProbe(Level& level){
    static bool seeded=false;
    auto clock=level.getCurrentTick().tickID;
    for(auto* a:level.getRuntimeActorList()){
        if(!a || a->mRemoved)continue;
        auto const p=BlockPos(a->getPosition());
        if(a->isType(ActorType::WitherBoss)){
            auto& w=*static_cast<WitherBoss*>(a);
            auto ht=a->getEntityContext().tryGetComponent<MobHurtTimeComponent>();
            if(w.mDestroyBlocksTick || w.mInvulnerableTime || clock%10==0)
                note("LegacyLab WT "+std::to_string(clock)+" "+coords(p)+" hp="+std::to_string(w.getHealth())+
                  " destroy="+std::to_string(w.mDestroyBlocksTick)+" invul="+std::to_string(w.mInvulnerableTime)+
                  " hurt="+std::to_string(ht?ht->mValue:-1)+" spawn="+std::to_string(w.mSpawningFrames));
        }
        if(p.y<40 || p.y>175)continue;
        if(!a->isType(ActorType::LargeFireball) && !a->isType(ActorType::WitherSkull) &&
           !a->isType(ActorType::WitherSkullDangerous) && a->getTypeName()!="minecraft:pig" && !a->isType(ActorType::Spider) &&
           !a->isType(ActorType::Skeleton) && !a->isType(ActorType::Zombie))continue;
        auto cd=a->getEntityContext().tryGetComponent<PortalCooldownDurationComponent>();
        auto dt=a->getEntityContext().tryGetComponent<DimensionTransitionComponent>();
        if(clock%3==0 || (cd && cd->mInsidePortalTimeTicks))note("LegacyLab PT "+std::to_string(clock)+" "+a->getTypeName()+
            " d="+std::to_string(int(a->getDimensionId()))+" p="+coords(p)+" can="+std::to_string(a->canChangeDimensionsUsingPortal())+
            " cd="+std::to_string(cd?cd->mCurrentPortalCooldownTicks:-1)+" in="+std::to_string(cd?cd->mInsidePortalTimeTicks:-1)+
            " dt="+std::to_string(bool(dt))+" ride="+std::to_string(bool(a->getVehicle()))+" on="+std::to_string(a->hasPassenger()));
    }
    if(clock%30==0){
        for(auto const& [d,records]:level.getPortalForcer().mPortalRecords.get())
            for(auto const& rec:records)note("LegacyLab PR "+std::to_string(int(d))+" "+coords(rec.mBaseBlockPos.get()));
    }
    auto dim=level.getDimension(0).lock();if(!dim)return;
    auto& r=dim->getBlockSourceFromMainChunkSource();
    if(!r.areChunksFullyLoaded({0,200,10},0))return;
    static int trial=0;
    static std::vector<ActorUniqueID> batch;
    bool rider=r.getBlock({11,99,12}).getTypeName()=="minecraft:emerald_block";
    if(rider && !trial)trial=1;
    if(!rider && trial==-1)trial=0;
    if(trial>0 && clock%3==0){
        bool ok=false;
        for(auto id:batch)if(auto* m=level.fetchEntity(id,false)){
            if(!ok && m->hasPassenger()){
                note("LegacyLab jockey "+std::to_string(trial)+" "+m->getFirstPassenger()->getTypeName());
                ok=true;
            }else m->remove();
        }
        batch.clear();
        if(ok || trial>35)trial=-1;
        else{
            ++trial;
            for(int i=0;i<16;++i){
                auto ent=level.getActorFactory().createSpawnedActor(ActorDefinitionIdentifier(ActorType::Spider,"minecraft:entity_spawned"),nullptr,Vec3(9.f,100.f,12.5f),Vec2(0.f,0.f));
                if(!ent.tryUnwrap())continue;
                auto* m=level.addEntity(r,std::move(ent));
                if(m)batch.push_back(m->getOrCreateUniqueID());
            }
            note("LegacyLab trial "+std::to_string(trial)+" n="+std::to_string(batch.size()));
        }
    }
    static bool pairSet=false;
    bool armGate=r.getBlock({11,99,12}).getTypeName()=="minecraft:diamond_block";
    if(armGate && !pairSet){
        for(int x:{9,1}){
            BlockPos pos{x,100,12};
            auto gate=lookup("minecraft:end_gateway");
            if(gate)r.setBlockAndRetainCompatibleBlockActor(pos,*gate,3);
            auto b=r.getBlockEntity(pos);
            if(!b || b->getType()!=BlockActorType::EndGateway)continue;
            auto& g=*static_cast<EndGatewayBlockActor*>(b);
            g.mExitPortal.get()={x==9?1:9,100,12};
            g.mExitPositionVerified=true;g.mNeedsExitPositionVerification=false;g.mNeedsExitGeneration=false;g.mTeleportCooldown=0;
            note("LegacyLab paired "+coords(pos));
        }
    }
    pairSet=armGate;
    static int lastShot=0;
    auto signal=r.getBlock({12,99,12}).getTypeName();
    int shot=signal=="minecraft:gold_block"?1:signal=="minecraft:lapis_block"?2:signal=="minecraft:iron_block"?3:0;
    if(shot && shot!=lastShot){
        auto id=shot==1?"minecraft:fireball":shot==2?"minecraft:wither_skull":"minecraft:wither_skull_dangerous";
        auto entity=level.getActorFactory().createSpawnedActor(ActorDefinitionIdentifier(id),nullptr,Vec3(8.5f,101.5f,12.5f),Vec2(0.f,0.f));
        auto raw=entity.tryUnwrap();
        if(raw){raw->lerpMotion(Vec3(0.f,0.f,.08f));note("LegacyLab SHOT "+std::string(id)+" added="+std::to_string(level.addEntity(r,std::move(entity))!=nullptr));}
    }
    lastShot=shot;
    static bool made=false;
    if(!made && r.getBlock({12,199,12}).getTypeName()=="minecraft:emerald_block"){
        auto tester=SimulatedPlayer::create("LegacyLab",{12.5f,200.f,12.5f});
        made=bool(tester);
        note("LegacyLab player ready="+std::to_string(made));
    }
    bool arm=r.getBlock({10,199,10}).getTypeName()=="minecraft:emerald_block";
    if(arm && !seeded)ExperienceOrb::_spawnOrb(r,level,{10.5f,200.65f,10.5f},3);
    seeded=arm;
    auto tick=level.getCurrentTick().tickID;
    static int previous=0;
    int code=r.getBlock({11,199,12}).getTypeName()=="minecraft:emerald_block"?1:0;
    if(code && !previous){
        Actor *archer=nullptr,*arrow=nullptr,*cow=nullptr,*player=nullptr,*cart=nullptr;
        for(auto* a:level.getRuntimeActorList()){
            if(!a || a->mRemoved || a->getPosition().y<199 || a->getPosition().y>206)continue;
            if(a->isType(ActorType::Skeleton))archer=a;
            if(a->isType(ActorType::Arrow))arrow=a;
            if(a->getTypeName()=="minecraft:cow" && a->getPosition().x>8)cow=a;
            if(a->isPlayer())player=a;
            if(a->isType(ActorType::MinecartRideable))cart=a;
        }
        if(archer && arrow && cow){
            ActorDamageByChildActorSource src(*arrow,*archer,DamageCause::Projectile);
            // Use actual engine damage source objects. The marker changes only
            // the test source type, never the actor or any production state.
            auto marker=r.getBlock({11,199,11}).getTypeName();
            bool blast=r.getBlock({12,199,11}).getTypeName()=="minecraft:obsidian";
            if(marker=="minecraft:blue_wool"){src.mEntityType=ActorType::WitherBoss;src.mDamagingActorType=ActorType::WitherSkullDangerous;}
            if(marker=="minecraft:red_wool"){src.mEntityType=ActorType::Ghast;src.mDamagingActorType=ActorType::LargeFireball;}
            if(marker=="minecraft:orange_wool"){src.mEntityType=ActorType::Blaze;src.mDamagingActorType=ActorType::SmallFireball;}
            if(marker=="minecraft:gold_block"){src.mEntityType=ActorType::Player;src.mEntityCategories=ActorCategory::Player;}
            if(blast)src.mCause=DamageCause::EntityExplosion;
            HurtParameters h{};
            cow->hurt(src,6.f,h);
            if(cart)cart->hurt(src,6.f,h);
            if(player)player->hurt(src,6.f,h);
            note("LegacyLab arrow cow hp="+std::to_string(cow->getHealth())+" player hp="+std::to_string(player?player->getHealth():0));
        }
    }
    previous=code;
    for(auto* a:level.getRuntimeActorList()){
        if(!a || a->mRemoved)continue;
        auto const& v=a->getPosition();
        if((v.y<198 || v.y>205 || v.x< -2 || v.x>16 || v.z<0 || v.z>16) && int(a->getDimensionId())!=2)continue;
        auto death=a->getEntityContext().tryGetComponent<DeathTickingComponent>();
        int hp=a->getHealth();
        if(int(a->getDimensionId())==2 && a->getTypeName()!="minecraft:cow" && a->getTypeName()!="minecraft:pig" && !a->isType(ActorType::Spider) &&
           !a->isType(ActorType::Skeleton) && !a->isType(ActorType::Zombie))continue;
        if((!death || !death->mTicks) && tick%10 && !a->mWasHurtThisTick)continue;
        std::string n=a->getTypeName();
        if(a->isType(ActorType::ItemEntity))n+=":"+static_cast<ItemActor*>(a)->mItem.get().getTypeName();
        note("LegacyLab G4 "+std::to_string(tick)+" "+n+" d"+std::to_string(int(a->getDimensionId()))+" "+coords(BlockPos(v))+
             " hp="+std::to_string(hp)+" f="+std::to_string(a->isOnFire())+" cause="+std::to_string(int(a->mLastHurtCause))+
             " death="+std::to_string(death?death->mTicks:-1));
    }
}
