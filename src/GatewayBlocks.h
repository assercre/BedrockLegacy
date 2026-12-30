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
static std::optional<GateKey> batchCursor;
static std::vector<std::string> registryPool;
static const std::string gateBlockKey="BedrockLegacy:gateway-blocks:v1";
static void resetBatches(){batches.clear();batchCursor.reset();registryPool.clear();
}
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
// Confirm the actual transfer before binding a traveler. A player can
// already be above the source block when the vanilla gateway fires, and
// players are not necessarily in the chunk's ordinary entity list.
static bool gateTransfer(Actor* a,Vec3 const& destination,Mask flags){
    if(a->mRemoved || a->isClientSide() || int(a->getDimensionId())!=2)return false;
    auto const& v=a->getPosition();
    if(std::abs(v.x)>258 || std::abs(v.z)>258 ||
       destination.x*destination.x+destination.z*destination.z<480.f*480.f)return false;
    const bool player=a->isPlayer();
    int count=0;
    if(player){
        if(a->isSpectator())return false;
    }else{
        const bool falling=a->isType(ActorType::FallingBlock);
        int n=1;
        std::string_view name;
        if(falling){
            auto& f=static_cast<FallingBlockActor&>(*a);
            if(f.mState!=FallingBlockActor::State::Falling || f.mCancelDrop)return false;
            if(has(flags,Feature::gatewaySand)){
                auto block=Block::tryGetFromRegistry(static_cast<unsigned>(f.getVariant()));
                if(block)name=block->getTypeName();
            }
        }else if(a->isType(ActorType::ItemEntity)){
            auto& item=static_cast<ItemActor&>(*a).mItem.get();
            if(item.isNull() || !item.mBlock || (item.mUserData && !item.mUserData->empty()))return false;
            n=int(item.mCount);
            if(n<1 || n>255)return false;
        }else return false;
        if(!lotteryAcceptsBlock(flags,falling,name))return false;
        count=n;
    }
    auto& level=a->getLevel();
    if(level.isClientSide() || level.getLevelStorage().isShuttingDown())return false;
    syncPending(level);
    auto& r=a->getDimension().getBlockSourceFromMainChunkSource();
    auto here=BlockPos(v),dest=BlockPos(destination);
    // Check the current column first. A clipped edge can originate in an
    // adjacent cell. Require the paired exit to match the destination.
    for(int d:{0,-1,1})for(int e:{0,-1,1})for(int dy:{0,-1,-2,1,-3}){
        BlockPos pos{here.x+d,here.y+dy,here.z+e};
        if(pos.y<r.getMinHeight() || pos.y>=r.getMaxHeight())continue;
        if(v.x<pos.x-.51f || v.x>pos.x+1.51f || v.z<pos.z-.51f || v.z>pos.z+1.51f)continue;
        auto* be=r.getBlockEntity(pos);
        if(!be || be->getType()!=BlockActorType::EndGateway)continue;
        auto& gate=*static_cast<EndGatewayBlockActor*>(be);
        auto exit=gate.mExitPortal.get();
        if(!pairedGate(gate) || !outerLink(pos,exit) ||
           std::abs(exit.x-dest.x)>32 || std::abs(exit.z-dest.z)>32)continue;
        GateKey key{pos.x,pos.y,pos.z};
        auto it=batches.find(key);
        if(it!=batches.end() && !samePos(it->second.exit,exit))return false;
        if(player){
            if(it!=batches.end() && it->second.ready && !it->second.landing){
                it->second.traveler=a->getOrCreateUniqueID();
                it->second.wait=200;
            }
            return false;
        }
        if(it==batches.end()){
            if(batches.size()>=128)return false;
            it=batches.emplace(key,GateBatch{exit}).first;
        }
        auto& batch=it->second;
        if(!acceptsGateInput(batch.ready,batch.fresh,count))return false;
        batch.fresh+=count;
        storeBatches(level.getLevelStorage());
        if(a->isType(ActorType::FallingBlock))static_cast<FallingBlockActor&>(*a).mCancelDrop=true;
        a->remove();
        if(has(flags,Feature::diagnostics))note("GateBlocks | input "+coords(pos)+" n="+std::to_string(count));
        return true;
    }
    return false;
}
LL_TYPE_INSTANCE_HOOK(GateTransfer,ll::memory::HookPriority::Normal,Actor,&Actor::$teleportTo,void,
                      Vec3 const& pos,bool ride,int cause,int source,bool velocity){
    // Vanilla gateway teleport. In particular, a /tp command uses a different cause.
    if(cause==0 && source==1 && !velocity){
        const Mask flags=activeFeatures.load(std::memory_order_relaxed);
        if(has(flags,Feature::gatewayBlocks) && gateTransfer(this,pos,flags))return;
        if(has(flags,Feature::javaWeakLoading) && !isClientSide() && !mRemoved){
            auto& region=getDimension().getBlockSourceFromMainChunkSource();
            BlockPos at(getPosition());
            // Match the entry before vanilla teleports or removes the actor.
            for(int dx=-1;dx<=1;++dx)for(int dz=-1;dz<=1;++dz)for(int dy=-2;dy<=1;++dy){
                auto* b=region.getBlockEntity({at.x+dx,at.y+dy,at.z+dz});
                if(!b || b->getType()!=BlockActorType::EndGateway)continue;
                auto& gate=*static_cast<EndGatewayBlockActor*>(b);
                auto q=gate.mExitPortal.get();
                if(!pairedGate(gate) || std::abs(pos.x-q.x)>32 || std::abs(pos.z-q.z)>32)continue;
                portalTicket(getLevel(),int(getDimensionId()),BlockPos(pos));
                return origin(pos,ride,cause,source,velocity);
            }
        }
    }
    origin(pos,ride,cause,source,velocity);
}
static void batchStep(Level& level){
    if(batches.empty())return;
    auto dim=level.getDimension(2).lock();
    if(!dim)return;
    auto& r=dim->getBlockSourceFromMainChunkSource();
    bool dirty=false;
    visitGateBatches(batches,batchCursor,[&](auto cur){
        auto& b=cur->second;
        if(!b.ready)return false;
        if(!b.landing && b.wait>0){
            --b.wait;
            auto* a=level.fetchEntity(b.traveler,false);
            if(!a || !a->isPlayer() || !a->isAlive() || int(a->getDimensionId())!=2)return false;
            auto p=BlockPos(a->getPosition());
            if(std::abs(p.x-b.exit.x)>32 || std::abs(p.z-b.exit.z)>32)return false;
            b.landing=p;
        }
        if(!b.landing || !r.areChunksFullyLoaded(*b.landing,0))return false;
        auto p=*b.landing;
        if(r.getBlock(p).getTypeName()=="minecraft:end_gateway")p.y+=2;
        if(p.y<r.getMinHeight() || p.y+1>=r.getMaxHeight() || !r.getBlock(p).isAir()){
            b.landing.reset();b.wait=0;return false;
        }
        buildRegistryPool(level);
        if(registryPool.empty())return false;
        static std::mt19937 rng(std::random_device{}());
        auto const& name=registryPool[std::uniform_int_distribution<size_t>(0,registryPool.size()-1)(rng)];
        ItemStack out;
        if(!gatePrize(name,out))return false;
        Vec3 v(p.x+.5f,p.y+.45f,p.z+.5f);
        if(!level.getSpawner().spawnItem(r,out,nullptr,v,10))return false;
        --b.ready;dirty=true;
        if(enabled(Feature::diagnostics))note("GateBlocks | sent "+name+" as "+out.getTypeName()+" at "+coords(p));
        if(!b.ready){
            b.landing.reset();b.wait=0;
            if(!b.fresh)batches.erase(cur);
        }
        return true;
    });
    if(dirty)storeBatches(level.getLevelStorage());
}
