// Reproduce the save / return / cross sequence without creating invalid
// falling block states. The save contains only coordinates and counts.
struct GateBatch {
    BlockPos exit;
    int fresh=0,ready=0;
    ActorUniqueID traveler{};
    int wait=0;
    std::optional<BlockPos> landing;
};
static std::map<GateKey,GateBatch> batches;
static std::vector<std::string> registryPool;
static const std::string gateBlockKey="BedrockLegacy:gateway-blocks:v1";
static void resetBatches(){batches.clear();registryPool.clear();}
static void storeBatches(LevelStorage& db){
    if(db.isShuttingDown())return;
    if(batches.empty()){db.deleteData(gateBlockKey,gateCategory);return;}
    Config rows=Config::array();
    for(auto const& [pos,b]:batches){
        auto& q=b.exit;
        rows.push_back({pos[0],pos[1],pos[2],q.x,q.y,q.z,b.fresh+b.ready});
    }
    db.saveData(gateBlockKey,rows.dump(),gateCategory);
}
static bool outerLink(BlockPos p,BlockPos q){
    return outerGatePair(p.x,p.y,p.z,q.x,q.y,q.z);
}
// Dedicated servers stay running after the host leaves. A disconnect
// beside the source unlocks that source's pending batch, never another.
#ifndef LL_PLAT_C
static void leaveIsland(Player& player){
    if(!enabled(Feature::gatewayBlocks) || batches.empty() || int(player.getDimensionId())!=2 ||
       player.isSpectator() || activeStorage!=&player.getLevel().getLevelStorage())return;
    auto p=BlockPos(player.getPosition());
    for(auto& [k,b]:batches){
        if(!b.fresh || std::abs(p.x-k[0])>32 || std::abs(p.y-k[1])>32 || std::abs(p.z-k[2])>32)continue;
        b.ready+=b.fresh;b.fresh=0;
        if(enabled(Feature::diagnostics))note("GateBlocks | disconnect ready "+std::to_string(b.ready));
    }
}
#endif
static void loadBatches(LevelStorage& db){
    resetBatches();
    std::string text;
    if(!db.loadData(gateBlockKey,text,gateCategory) || text.size()>32768)return;
    auto rows=Config::parse(text,nullptr,false);
    if(!rows.is_array() || rows.size()>128)return;
    for(auto const& row:rows){
        if(!row.is_array() || row.size()!=7 ||
           !std::all_of(row.begin(),row.end(),[](auto const& a){
              return a.is_number_integer() && std::abs(a.template get<double>())<=30000000;
           }))continue;
        BlockPos p{row[0].get<int>(),row[1].get<int>(),row[2].get<int>()};
        BlockPos q{row[3].get<int>(),row[4].get<int>(),row[5].get<int>()};
        int n=row[6].get<int>();
        if(!outerLink(p,q) || n<=0 || n>4096)continue;
        batches.emplace(GateKey{p.x,p.y,p.z},GateBatch{q,0,n});
        if(enabled(Feature::diagnostics))note("GateBlocks | ready "+coords(p)+" n="+std::to_string(n));
    }
}
static bool gatePrize(std::string const& id,ItemStack& out){
    auto* b=lookup(id.c_str());
    if(!b || b->getTypeName()!=id)return false;
    ItemStack trial;trial.reinit(*b,1);
    if(!trial.isNull() && trial.mCount==1 && trial.mBlock && !trial.getTypeName().empty()){
        SaveContext context{};context.mSaveUseCase=SaveContext::SaveUseCase::SaveToDisk;
        if(auto tag=trial.save(context)){
            auto test=ItemStack::fromTag(*tag);
            if(!test.isNull() && test.mBlock && test.mBlock->getTypeName()==id && test.mCount==1){
                out=std::move(test);
                return true;
            }
        }
    }
    // Examples are Education-only elements on a retail world, and air.
    // A named voucher survives a save even if the vanilla item cannot.
    out.reinit("minecraft:paper",1,0);
    if(out.isNull())return false;
    out.setCustomLore({"BedrockLegacy / Gateway",id});
    return true;
}
static void buildRegistryPool(Level& level){
    if(!registryPool.empty())return;
    std::set<std::string> ids;
    for(auto* b:level.getBlockPalette().mBlockFromNetworkId.get()){
        if(b && b->getTypeName().starts_with("minecraft:"))ids.insert(b->getTypeName());
    }
    registryPool.assign(ids.begin(),ids.end());
    if(enabled(Feature::diagnostics))note("GateBlocks | pool "+std::to_string(registryPool.size()));
}
static bool useGateVoucher(ItemStack& item,Player& player,BlockPos at,uchar face){
    if(face>=6 || item.isNull() || !item.mUserData || item.getTypeName()!="minecraft:paper" ||
       player.isSpectator() || player.isAdventure() || !player.canUseAbility(AbilitiesIndex::Build))return false;
    auto lore=item.getCustomLore();
    if(lore.size()!=2 || lore[0]!="BedrockLegacy / Gateway" || !lore[1].starts_with("minecraft:"))return false;
    buildRegistryPool(player.getLevel());
    if(!std::binary_search(registryPool.begin(),registryPool.end(),lore[1]))return false;
    ItemStack check;
    if(!gatePrize(lore[1],check) || check.getTypeName()!="minecraft:paper" || !check.mUserData)return false;
    auto* b=lookup(lore[1].c_str());
    if(!b || b->isAir() || b->getBlockType().mBlockEntityType!=BlockActorType::Undefined)return false;
    auto& r=player.getDimension().getBlockSourceFromMainChunkSource();
    auto q=offset(at,BlockPos{face==5?1:face==4?-1:0,face==1?1:face==0?-1:0,face==3?1:face==2?-1:0});
    if(q.y<r.getMinHeight() || q.y>=r.getMaxHeight() || !r.areChunksFullyLoaded(q,0) ||
       !r.getBlock(q).isAir() || !r.getExtraBlock(q).isAir() || !r.mayPlace(*b,q,face,&player,false,Vec3(.5f,.5f,.5f)) ||
       !r.setBlockAndRetainCompatibleBlockActor(q,*b,3))return false;
    if(!player.isCreative())item.remove(1);
    return true;
}
static int gateInput(Actor& a){
    if(a.isType(ActorType::ItemEntity)){
        auto& item=static_cast<ItemActor&>(a).mItem.get();
        return !item.isNull() && item.mBlock && !item.mUserData?int(item.mCount):0;
    }
    if(!a.isType(ActorType::FallingBlock))return 0;
    auto& f=static_cast<FallingBlockActor&>(a);
    return f.mState==FallingBlockActor::State::Falling && !f.mCancelDrop?1:0;
}
// Observe the server actor before the gateway can move it. Only the
// cells touching the actor are examined, never an entire player radius.
static bool collectAtGate(Actor& a,BlockSource& r){
    if(a.isClientSide() || a.mRemoved || int(r.getDimensionId())!=2 || r.getLevel().isClientSide())return false;
    int n=gateInput(a);
    if(!a.isPlayer() && (n<1 || n>255))return false;
    if(a.isPlayer() && (batches.empty() || a.isSpectator()))return false;
    auto const& box=a.getAABB();
    BlockPos lo(box.min),hi(box.max);
    if(lo.x>256 || hi.x< -256 || lo.z>256 || hi.z< -256)return false;
    for(int y=lo.y;y<=hi.y && y<=lo.y+3;y++)for(int x=lo.x;x<=hi.x && x<=lo.x+2;x++)
    for(int z=lo.z;z<=hi.z && z<=lo.z+2;z++){
        BlockPos pos{x,y,z};
        if(box.max.x<=x || box.max.y<=y || box.max.z<=z || r.getBlock(pos).getTypeName()!="minecraft:end_gateway")continue;
        auto* be=r.getBlockEntity(pos);
        if(!be || be->getType()!=BlockActorType::EndGateway)continue;
        auto& g=*static_cast<EndGatewayBlockActor*>(be);
        auto exit=g.mExitPortal.get();
        if(!pairedGate(g) || !outerLink(pos,exit))continue;
        auto& level=r.getLevel();
        if(level.getLevelStorage().isShuttingDown())return false;
        syncPending(level);
        GateKey key{pos.x,pos.y,pos.z};
        auto it=batches.find(key);
        if(it!=batches.end() && !samePos(it->second.exit,exit))continue;
        if(a.isPlayer()){
            if(it!=batches.end() && it->second.ready && !it->second.landing){
                it->second.traveler=a.getOrCreateUniqueID();
                it->second.wait=200;
            }
            return false;
        }
        if(it==batches.end()){
            if(batches.size()>=128)return false;
            it=batches.emplace(key,GateBatch{exit}).first;
        }
        auto& b=it->second;
        if(!acceptsGateInput(b.ready,b.fresh,n))return false;
        b.fresh+=n;
        storeBatches(level.getLevelStorage());
        if(a.isType(ActorType::FallingBlock))static_cast<FallingBlockActor&>(a).mCancelDrop=true;
        a.remove();
        if(enabled(Feature::diagnostics))note("GateBlocks | input "+coords(pos)+" n="+std::to_string(n));
        return true;
    }
    return false;
}
static void batchStep(Level& level){
    if(batches.empty())return;
    auto dim=level.getDimension(2).lock();
    if(!dim)return;
    auto& r=dim->getBlockSourceFromMainChunkSource();
    bool dirty=false;
    int budget=8;
    for(auto it=batches.begin();it!=batches.end() && budget>0;){
        auto cur=it++;
        auto& b=cur->second;
        if(!b.ready)continue;
        if(!b.landing && b.wait>0){
            --b.wait;
            auto* a=level.fetchEntity(b.traveler,false);
            if(!a || !a->isPlayer() || !a->isAlive() || int(a->getDimensionId())!=2)continue;
            auto p=BlockPos(a->getPosition());
            if(std::abs(p.x-b.exit.x)>32 || std::abs(p.z-b.exit.z)>32)continue;
            b.landing=p;
        }
        if(!b.landing || !r.areChunksFullyLoaded(*b.landing,0))continue;
        auto p=*b.landing;
        if(r.getBlock(p).getTypeName()=="minecraft:end_gateway")p.y+=2;
        if(p.y<r.getMinHeight() || p.y+1>=r.getMaxHeight() || !r.getBlock(p).isAir()){
            b.landing.reset();b.wait=0;continue;
        }
        buildRegistryPool(level);
        if(registryPool.empty())return;
        static std::mt19937 rng(std::random_device{}());
        auto const& name=registryPool[std::uniform_int_distribution<size_t>(0,registryPool.size()-1)(rng)];
        ItemStack out;
        if(!gatePrize(name,out))continue;
        Vec3 v(p.x+.5f,p.y+.45f,p.z+.5f);
        if(!level.getSpawner().spawnItem(r,out,nullptr,v,10))continue;
        --budget;--b.ready;dirty=true;
        if(enabled(Feature::diagnostics))note("GateBlocks | sent "+name+" as "+out.getTypeName()+" at "+coords(p));
        if(!b.ready){
            b.landing.reset();b.wait=0;
            if(!b.fresh)batches.erase(cur);
        }
    }
    if(dirty)storeBatches(level.getLevelStorage());
}
