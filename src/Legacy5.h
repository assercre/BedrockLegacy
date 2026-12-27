// Convert only newly rolled captain bottles. The loot table itself checks
// killed_by_player, raid membership and the mob loot gamerule.
static void captainOmen(std::vector<ItemStack>& out,size_t start,LootTableContext& ctx){
    auto* p=ctx.mKillerPlayer;
    if(!p)return;
    for(size_t i=start;i<out.size();++i){
        if(out[i].isNull()||out[i].getTypeName()!="minecraft:ominous_bottle")continue;
        auto* m=ctx.mKilledActor?ctx.mKilledActor:p->getLevel().fetchEntity(ctx.mThisEntityID.get(),true);
        if(!m || !m->getStatusFlag(ActorFlags::IsIllagerCaptain) || p->isClientSide() || !p->isAlive())return;
        bool eligible=false;
        for(auto* table:ctx.mVisitedTables.get())if(table && table->mDir.get()=="loot_tables/entities/pillager_captain.json")eligible=true;
        if(!eligible)return;
        MobEffectInstance omen(static_cast<uint>(MobEffectIds::BadOmen),EffectDuration{});
        omen.mDuration->mValue=120000;
        if(auto* old=p->getEffect(omen.mId))omen.mAmplifier=std::clamp(int(old->mAmplifier)+1,0,4);
        p->addEffect(omen);
        if(auto* added=p->getEffect(omen.mId)){
            out.erase(out.begin()+i);
            if(enabled(Feature::diagnostics))note("R1 | captain bottle replaced, ticks="+std::to_string(added->mDuration->mValue));
        }
        break;
    }
}

// River and frozen river share a vanilla rule. Validate ownership before editing
// it, so an add-on that shares this entry with an ocean cannot leak the change.
static void riverHerds(Level& level){
    if(!enabled(Feature::S3))return;
    std::set<MobSpawnerData*> river,other;
    for(auto const& [k,b]:level.getBiomeRegistry().mBiomesByName.get()){
        auto name=b->mHash->getString();
        bool fresh=name=="minecraft:river"||name=="minecraft:frozen_river";
        for(auto& m:b->mMobs.get()){
            if(!m||m->mIdentifier->mIdentifier.get()!="drowned")continue;
            (fresh?river:other).insert(m.get());
        }
    }
    for(auto* entry:river)if(!other.contains(entry)){
        for(auto& h:entry->mSpawnRules->mHerdList.get())if(h.mMinCount==1 && h.mMaxCount==1){
            h.mMinCount=2;h.mMaxCount=4;
            note("S3 | river drowned herd 2..4");
        }
    }
}

// The context only lasts through the synchronous harvest of a whitelisted block.
static int storedBookLevel(ItemStackBase const& item,Enchant::Type type){
    if(item.isNull() || item.getTypeName()!="minecraft:enchanted_book")return 0;
    for(auto const& e:item.constructItemEnchantsFromUserData().getAllEnchants())
        if(e.mEnchantType==type)return e.mLevel;
    return 0;
}
static bool oldFortuneBlock(std::string_view id){
    if(!id.starts_with("minecraft:"))return false;
    id.remove_prefix(10);
    for(auto name:{"potatoes","carrots","melon_block","sweet_berry_bush","nether_wart","glowstone",
                   "gravel","sunflower","lilac","rose_bush","peony"})
        if(id==name)return true;
    return false;
}
LL_TYPE_INSTANCE_HOOK(BookLevel,ll::memory::HookPriority::Normal,ResourceDropsContext,&ResourceDropsContext::getMiningLootBonusLevel,int){
    if(enabled(Feature::D4) && mCause==ResourceDropsCause::PlayerMining &&
        oldFortuneBlock(mBlockSource.getBlock(mBlockPos.get()).getTypeName())){
        auto n=storedBookLevel(mUsedItem,Enchant::Type::Fortune);
        if(n>0){
            if(enabled(Feature::diagnostics))note("D4 | harvest level="+std::to_string(n));
            return n;
        }
    }
    return origin();
}
static bool oldFireBlock(std::string_view name){
    if(!name.starts_with("minecraft:"))return false;
    name.remove_prefix(10);
    return name=="campfire" || name=="soul_campfire" || name=="tnt" || name=="candle" || name.ends_with("_candle");
}
// The name + state lookup can silently fall back to the live (wet)
// permutation. Select the registered single, dry pickle by its actual NBT.
static Block const* dryPickle(){
    auto base=lookup("minecraft:sea_pickle");
    if(!base || base->getTypeName()!="minecraft:sea_pickle")return nullptr;
    for(auto const& v:base->getBlockType().mBlockPermutations.get()){
        if(!v)continue;
        auto const& tag=v->mSerializationId.get();
        if(!tag.contains("states") || tag.at("states").index()!=Tag::Compound)continue;
        auto const& states=tag.at("states").get<CompoundTag>();
        if(!states.contains("dead_bit") || !states.contains("cluster_count"))continue;
        auto const& dead=states.at("dead_bit");
        auto const& count=states.at("cluster_count");
        if(dead.index()==Tag::Byte && dead.get<ByteTag>().data==1 &&
           count.index()==Tag::Int && count.get<IntTag>().data==0)return v.get();
    }
    return nullptr;
}
// Use the clicked face, including the top of a flower in full
// snow, instead of deleting whichever block the crosshair points at.
static bool tryPlacePickle(ItemStack& item,Player& player,BlockPos at,uchar face){
    constexpr int step[6][3]={{0,-1,0},{0,1,0},{0,0,-1},{0,0,1},{-1,0,0},{1,0,0}};
    if(face>=6 || player.isAdventure() || player.isSpectator() || item.isNull() ||
       item.getTypeName()!="minecraft:sea_pickle" || !item.mCount ||
       !player.canUseAbility(AbilitiesIndex::Build) || !player.canUseAbility(AbilitiesIndex::Mine))return false;
    auto& r=player.getDimension().getBlockSourceFromMainChunkSource();
    auto const& d=step[face];
    BlockPos q{at.x+d[0],at.y+d[1],at.z+d[2]};
    if(q.y<r.getMinHeight() || q.y>=r.getMaxHeight() || !r.areChunksFullyLoaded(q,0) ||
       !r.areChunksFullyLoaded(at,0) || r.getBlock(at).isAir())return false;
    auto const& old=r.getBlock(q);
    // Leave empty cells to vanilla. An occupied target needs no supporting block.
    if(old.isAir() && r.getExtraBlock(q).isAir())return false;
    auto dry=dryPickle();
    auto air=lookup("minecraft:air");
    if(!air || !air->isAir() || !dry || (*dry==old && r.getExtraBlock(q).isAir()))return false;
    // Waterlogged blocks can retain their secondary fluid layer when the
    // foreground block is changed. Clear only this cell, on success.
    if(!(old==*dry) && !r.setBlockAndRetainCompatibleBlockActor(q,*dry,3))return false;
    if(!r.getExtraBlock(q).isAir())r.setExtraBlock(q,*air,3);
    if(r.getBlock(q).getTypeName()=="minecraft:sea_pickle" && !(r.getBlock(q)==*dry))
        r.setBlockAndRetainCompatibleBlockActor(q,*dry,3);
    if(!player.isCreative())item.remove(1);
    if(enabled(Feature::diagnostics))note("Pickle | "+old.getTypeName()+" at "+coords(q)+
        " dry="+std::to_string(r.getBlock(q)==*dry && r.getExtraBlock(q).isAir()));
    return true;
}
LL_TYPE_INSTANCE_HOOK(ItemUse,ll::memory::HookPriority::Normal,ItemStack,&ItemStack::useOn,InteractionResult,
                      Actor& p,BlockPos const& at,uchar face,HandSlot hand,Vec3 const& hit,ItemUsedOnEventContext context){
    if(enabled(Feature::gatewayBlocks) && hand==HandSlot::Mainhand && p.isPlayer() && !p.isClientSide() &&
       useGateVoucher(*this,static_cast<Player&>(p),at,face))return {true,true};
    if(enabled(Feature::pickleBedrock) && hand==HandSlot::Mainhand && p.isPlayer() && !p.isClientSide() &&
       tryPlacePickle(*this,static_cast<Player&>(p),at,face))return {true,true};
    if(enabled(Feature::D5) && p.isPlayer() && !p.isClientSide() && !p.isSpectator() && hand==HandSlot::Mainhand &&
       storedBookLevel(*this,Enchant::Type::FireAspect)>0){
        auto& r=p.getDimension().getBlockSourceFromMainChunkSource();
        auto const& block=r.getBlock(at);
        auto id=block.getTypeName();
        if(oldFireBlock(id) && (id=="minecraft:tnt" || block.getState<bool>(VanillaStates::Extinguished()).value_or(false) ||
            !block.getState<bool>(VanillaStates::Lit()).value_or(true))){
            if(p.isAdventure() || !r.getExtraBlock(at).isAir())return origin(p,at,face,hand,hit,context);
            if(id=="minecraft:campfire" || id=="minecraft:soul_campfire"){
                if(CampfireBlock::tryLightFire(r,at,&p))return {true,true};
                return origin(p,at,face,hand,hit,context);
            }
            if(id!="minecraft:tnt"){
                auto next=block.setState<bool>(VanillaStates::Lit(),true);
                if(next && r.setBlockAndRetainCompatibleBlockActor(at,*next,3))return {true,true};
                return origin(p,at,face,hand,hit,context);
            }
            // Prime through the block's own full-fuse path. This also sets
            // the throw, owner and replication data the same way as vanilla.
            GameRuleId allow{};allow.mValue=int(GameRules::GameRulesIndex::DoTntExplode);
            if(!p.getLevel().getGameRules().getBool(allow,true))return origin(p,at,face,hand,hit,context);
            auto* air=lookup("minecraft:air");
            auto unstable=block.setState<bool>(VanillaStates::ExplodeBit(),true);
            if(!air || !unstable || !r.setBlockAndRetainCompatibleBlockActor(at,*air,3))return {false,false};
            block.getBlockType().destroy(r,at,*unstable,&p);
            if(enabled(Feature::diagnostics))note("D5 | primed TNT through block");
            return {true,true};
        }
    }
    return origin(p,at,face,hand,hit,context);
}
