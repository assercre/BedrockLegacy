// Test instrumentation for the disposable server only.
static void legacy5Probe(Level& l){
    auto dim=l.getDimension(0).lock();if(!dim)return;
    auto& r=dim->getBlockSourceFromMainChunkSource();
    if(!r.areChunksFullyLoaded({0,200,10},0))return;
    static bool seen=false;
    if(!seen){
        seen=true;
        for(auto const& [k,b]:l.getBiomeRegistry().mBiomesByName.get()){
            std::string name(b->mHash->getString());
            if(name.find("river")==name.npos && name!="minecraft:plains" && name!="minecraft:ocean" && name!="minecraft:plains")continue;
            note("T5 BIO "+name+" "+std::to_string(b->mMobs->size()));
            for(auto const& m:b->mMobs.get()){
                auto& v=m->mSpawnRules.get();
                std::string id=m->mIdentifier->mIdentifier.get();
                if(name!="minecraft:plains" && id.find("drowned")==id.npos)continue;
                auto s=name+" "+id+" "+std::to_string(uintptr_t(m.get()))+" light="+std::to_string(v.mMinBrightness)+".."+std::to_string(v.mMaxBrightness);
                for(auto& h:v.mHerdList.get())s+=" herd="+std::to_string(h.mMinCount)+".."+std::to_string(h.mMaxCount);
                note("T5 RULE "+s);
            }
        }
    }
    static bool was=false;
    bool go=r.getBlock({13,199,12}).getTypeName()=="minecraft:gold_block";
    if(go && !was){
        for(auto* a:l.getRuntimeActorList())if(a && a->isPlayer() && !a->mRemoved){
            auto& p=*static_cast<Player*>(a);
            auto& mode=*p.mGameMode.get();
            auto tag=CompoundTag::fromSnbt(R"({Name:"minecraft:enchanted_book",Count:1b,Damage:0s,tag:{ench:[{id:13s,lvl:2s},{id:18s,lvl:3s}]}})");
            if(!tag)break;
            auto book=ItemStack::fromTag(*tag);
            p.setSelectedItem(book);
            note("T5 BOOK "+book.getTypeName()+" fortune="+std::to_string(storedBookLevel(book,Enchant::Type::Fortune))+" native="+std::to_string(EnchantUtils::getEnchantLevel(Enchant::Type::Fortune,book)));
            for(int x:{9,10,11,12}){
                BlockPos pos{x,200,10};
                auto const& b=r.getBlock(pos);
                auto res=mode.useItemOn(book,pos,1,Vec3(.5f,1.f,.5f),HandSlot::Mainhand,&b,true);
                note("T5 USE "+b.getTypeName()+" ok="+std::to_string(res.mSuccess)+" slot="+p.getSelectedItem().getTypeName()+" data="+std::to_string(b.getData())+">"+std::to_string(r.getBlock(pos).getData()));
            }
            for(int i=0;i<5;++i){
                BlockPos pos{10,200,12};
                char const* samples[]={"minecraft:gravel","minecraft:carrots","minecraft:potatoes","minecraft:stone","minecraft:glowstone"};
                auto* sample=lookup(samples[i]);
                if(!sample)continue;
                r.setBlockAndRetainCompatibleBlockActor(pos,*sample,3);
                auto const& b=r.getBlock(pos);
                ResourceDropsContext drops{ResourceDropsCause::PlayerMining,0.f,book,pos,r.getDimensionId(),r};
                note("T5 BONUS "+b.getTypeName()+" "+std::to_string(drops.getMiningLootBonusLevel()));
                b.getBlockType().spawnResources(r,pos,b,l.getRandom(),drops,&p);
            }
            break;
        }
    }
    was=go;
    static bool lit=false;
    if(!lit && r.getBlock({13,199,12}).getTypeName()=="minecraft:diamond_block"){
        lit=true;
        for(auto* a:l.getRuntimeActorList())if(a && a->isType(ActorType::Zombie)&&!a->mRemoved&&a->getPosition().y>=230){
            BlockPos pos(a->getPosition());
            auto b=r.getBrightnessPair(pos);
            auto& m=*static_cast<Monster*>(a);
            ScopedFlag lighting(dimSpawn,enabled(Feature::S2));
            int n=0,d=0;
            for(int i=0;i<128;i++){if(m.checkSpawnRules(false))++n;if(m.isDarkEnoughToSpawn())++d;}
            note("T5 LIGHT "+coords(pos)+" sky="+std::to_string(b.sky->mValue)+" block="+std::to_string(b.block->mValue)+" accept="+std::to_string(n)+" dark="+std::to_string(d));
        }
    }
    static int t=0;
    if(r.getBlock({12,219,12}).getTypeName()=="minecraft:gold_block" && t<65){
        bool on=t<2 || (t>=10 && t<26 && t%4<2);
        std::string s=std::to_string(t)+" input="+std::to_string(on);
        for(int x:{3,8}){
            BlockPos pos{x,220,8};
            if(t==0||on!=(t<=2||(t>10&&t<=26&&(t-1)%4<2)))r.setBlockAndRetainCompatibleBlockActor({x,219,8},*lookup(on?"minecraft:redstone_block":"minecraft:air"),3);
            if(t==40||t==42||t==44)r.addToTickingQueue(pos,r.getBlock(pos),8);
            if(auto* a=r.getBlockEntity(pos);a && (r.getBlock(pos).getTypeName()=="minecraft:dispenser" || r.getBlock(pos).getTypeName()=="minecraft:dropper")){
                auto& it=static_cast<DispenserBlockActor*>(a)->getItem(0);
                s+=" "+std::to_string(int(it.mCount))+"/"+std::to_string(r.hasTickInPendingTicks(pos,TickingQueueType::Internal));
            }
        }
        note("T5 F12 "+s);++t;
    }
    if(l.getCurrentTick().tickID%5==0)for(auto* a:l.getRuntimeActorList()){
        if(!a||a->mRemoved||a->getPosition().y<217||!a->hasCategory(ActorCategory::Mob))continue;
        auto box=a->getAABB();
        note("T5 ACT "+a->getTypeName()+" "+coords(BlockPos(a->getPosition()))+" hp="+std::to_string(a->getHealth())+" baby="+std::to_string(a->isBaby())+" size="+std::to_string(box.max.x-box.min.x)+","+std::to_string(box.max.y-box.min.y)+" ac="+std::to_string(static_cast<Mob*>(a)->getArmorValue())+" poison="+std::to_string(a->getEffect(19)?a->getEffect(19)->mDuration->mValue:0)+" peek="+std::to_string(a->isType(ActorType::Shulker)?int(a->mEntityData->getInt8(64)):-1)+" captain="+std::to_string(a->getStatusFlag(ActorFlags::IsIllagerCaptain)));
    }
}
