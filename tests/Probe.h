// ONLY for an isolated developer test server. Never included in release builds.
static void labTick(Level& level) {
    static int frame=0;
    static SimulatedPlayer* tester=nullptr;
    ++frame;
    // Test-only, deliberately marked distant landing pad, 14 chunks east.
    if(frame<510){
        auto dim=level.getDimension(2).lock();
        if(dim){
            auto& region=dim->getBlockSourceFromMainChunkSource();
            BlockPos src{-5,165,-23},dst{210,159,-32};
            if(region.areChunksFullyLoaded(src,0) &&
                region.getBlock({-5,159,-23}).getTypeName()=="minecraft:emerald_block"){
                auto* actor=region.getBlockEntity(src);
                if(actor && actor->getType()==BlockActorType::EndGateway){
                    auto& portal=*static_cast<EndGatewayBlockActor*>(actor);
                    portal.mExitPortal.get()=dst;
                    portal.mExitPositionVerified=true;
                    portal.mNeedsExitPositionVerification=false;
                    portal.mNeedsExitGeneration=false;
                    if(frame%40==0)note("LAB distant platform loaded="+std::to_string(region.areChunksFullyLoaded(dst,0)));
                }
            }
        }
    }
    if(frame==18){
        auto player=SimulatedPlayer::create("LegacyLab",{0.5f,161.f,3.5f});
        if(player){tester=&*player;note("LAB simulated player created");}
    }
    if(tester && frame%20==0 && frame<510){
        auto* vm=tester->getDimension().mVillageManager.get();
        if(vm){
            auto v=vm->getClosestVillageWithRaid({0,160,0}).lock();
            if(v && v->mRaid.get())note("LAB raid state "+std::to_string(int(v->mRaid.get()->mCurrentRaidState))+" tick "+std::to_string(frame));
            else if(frame%100==0)note("LAB no raid at "+std::to_string(frame));
        }
    }
    if(frame%10==0 && frame<500){
        int count=0;
        for(auto* a:level.getRuntimeActorList()){
            if(!a || !a->isType(ActorType::PigZombie) || count++>2)continue;
            auto cd=a->getEntityContext().tryGetComponent<PortalCooldownDurationComponent>();
            if(!cd)continue;
            auto v=a->getPosition();
            note("LAB pig "+std::to_string(v.x)+","+std::to_string(v.y)+","+std::to_string(v.z)+
                " cd="+std::to_string(cd->mCurrentPortalCooldownTicks)+" time="+std::to_string(cd->mInsidePortalTimeTicks)+
                " max="+std::to_string(cd->mMaxPortalWaitTime)+" in="+std::to_string(a->isInsidePortal())+
                " can="+std::to_string(a->canChangeDimensionsUsingPortal()));
        }
    }
    // Isolated curing rig. Speed up only the transformation countdown.
    if(frame%4==0 && frame<500){
        for(auto* a:level.getRuntimeActorList()){
            if(!a || a->mRemoved || (!a->isType(ActorType::VillagerV2) && !a->isType(ActorType::ZombieVillagerV2))) continue;
            auto v=a->getPosition();if(v.x<6 || v.x>11 || v.y<158 || v.z>0 || v.z< -7) continue;
            auto t=a->getEntityContext().tryGetComponent<TransformationComponent>();
            if(t && t->mDelayTicks>3)t->mDelayTicks=3;
            if(frame%12)continue;
            auto c=a->getEntityContext().tryGetComponent<EconomyTradeableComponent>();
            std::string s="LAB cure "+a->getTypeName();
            if(c) s+=" cap="+std::to_string(c->mMaxCuredDiscount->rangeMin)+","+std::to_string(c->mMaxCuredDiscount->rangeMax);
            for(ushort key : {114,115})s+=" "+(a->mEntityData->hasData(key)?std::to_string(a->mEntityData->getInt(key)):"-");
            note(s);
        }
    }
    // Only activate on a deliberately placed gold marker in the lab.
    if(frame%5==0 && frame<500 && tester){
        auto& r=tester->getDimension().getBlockSourceFromMainChunkSource();
        if(r.getBlock({-5,160,-23}).getTypeName()=="minecraft:gold_block"){
            auto* g=lookup("minecraft:end_gateway");
            for(int x:{-5,15}){
                BlockPos p{x,165,-23};
                if(g && r.getBlock(p).getTypeName()!="minecraft:end_gateway"){
                    r.setBlockAndRetainCompatibleBlockActor(p,*g,3);
                    note("LAB gateway "+r.getBlock(p).getTypeName());
                }
                auto* b=r.getBlockEntity(p);
                if(b && b->getType()==BlockActorType::EndGateway) {
                    auto& portal=*static_cast<EndGatewayBlockActor*>(b);
                    portal.mExitPortal.get()=BlockPos(x==-5?15:-5,165,-23);
                    portal.mExitPositionVerified=true;
                    portal.mNeedsExitPositionVerification=false;
                    portal.mNeedsExitGeneration=false;
                    if(frame%20==0 && x==15){
                        for(int xx=10;xx<=20;++xx)for(int z=-28;z<=-18;++z)for(int yy=161;yy<=169;++yy){
                            auto const& mat=r.getBlock({xx,yy,z}).getTypeName();
                            if(isSand(mat))note("LAB output sand "+coords({xx,yy,z}));
                        }
                    }
                    if(frame%20==0)note("LAB gate "+std::to_string(x)+" cd="+std::to_string(portal.mTeleportCooldown));
                }
            }
        }
    }
    if(frame<510 && frame%10==0){
        int total=0;
        for(auto* a:level.getRuntimeActorList()){
            if(!a || a->mRemoved || !a->isType(ActorType::ItemEntity) || int(a->getDimensionId())!=2)continue;
            auto const& it=static_cast<ItemActor*>(a)->mItem.get();
            if(isSand(it.getTypeName()))total+=int(it.mCount);
        }
        if(total)note("LAB End sand items "+std::to_string(total)+" tick="+std::to_string(frame));
    }
    if(frame==75 && tester){
        auto& reg=tester->getDimension().getBlockSourceFromMainChunkSource();
        for(int z : {7,9}){
            auto& sample=reg.getBlock({3,160,z});
            auto* data=sample.mDirectData->mBlockRedstoneComponent;
            note("LAB block "+sample.getTypeName()+" same="+std::to_string(&sample==lookup("minecraft:sea_lantern"))+" data="+std::to_string(data?int(data->mRedstoneConductor):-1)+" step="+std::to_string(data?int(data->mAllowsWireToStepDown):-1));
        }
        ExperienceOrb::_spawnOrb(reg,level,{0.5f,160.7f,0.5f},3);
        note("LAB generated XP");
    }
    if(frame%40==0 && frame<400){
        for(auto* a:level.getRuntimeActorList()){
            if(!a)continue;
            if(a->isType(ActorType::FallingBlock))note("LAB falling "+coords(BlockPos(a->getPosition())));
            if(!a->isType(ActorType::ItemEntity) && a->getPosition().x>=21 && a->getPosition().y>=158 && a->getPosition().y<=162){
                auto w=a->getPosition();
                static int k=0; if(frame>100 && k++<30)note("LAB mob "+a->getTypeName()+" "+std::to_string(w.x)+","+std::to_string(w.y)+","+std::to_string(w.z));
            }
            if(!a->isType(ActorType::Experience))continue;
            auto const& v=a->getPosition();
            auto& r=a->getDimension().getBlockSourceFromMainChunkSource();
            auto const& b=r.getBlock(BlockPos(int(std::floor(v.x)),int(std::floor(v.y)),int(std::floor(v.z))));
            note("LAB XP "+std::to_string(v.y)+" "+b.getTypeName());
        }
    }
    if(frame==520 && tester){tester->simulateDisconnect();tester=nullptr;}
}
