// Adapt only the target supplied to the selected vanilla feature. No world
// blocks are cleared for the check. Terrain generation workers have no binding.
static bool treeOptions(){
    return enabled(Feature::oakDirt)||enabled(Feature::jungleBranch)||enabled(Feature::mangroveRoot);
}
static bool dirtLike(Block const& b){
    auto const& id=b.getTypeName();
    return id=="minecraft:dirt" || id=="minecraft:coarse_dirt" || id=="minecraft:rooted_dirt" ||
           id=="minecraft:dirt_with_roots" || id=="minecraft:grass_block" || id=="minecraft:podzol" ||
           id=="minecraft:mycelium" || id=="minecraft:moss_block" || id=="minecraft:pale_moss_block" ||
           id=="minecraft:mud" || id=="minecraft:muddy_mangrove_roots" || b.hasTag("dirt");
}
struct TreeTarget final : IBlockWorldGenAPI {
    IBlockWorldGenAPI& world;
    Feature kind;
    BlockPos base;
    Block const& pass;
    TreeTarget(IBlockWorldGenAPI& w,Feature f,BlockPos const& p,Block const& b):world(w),kind(f),base(p),pass(b){}
    Block const& sample(BlockPos const& p,Block const& b)const{
        if(kind==Feature::mangroveRoot && p.y>=base.y && dirtLike(b))return pass;
        return b;
    }
    bool preserve(BlockPos const& p,Block const& b)const{
        auto const& next=b.getTypeName();
        auto const& old=world.getBlock(p);
        if(old.isAir())return false;
        auto const& id=old.getTypeName();
        bool keep=false;
        if(kind==Feature::jungleBranch && next=="minecraft:jungle_log" &&
           (p.x<base.x || p.x>base.x+1 || p.z<base.z || p.z>base.z+1)){
            keep=!id.ends_with("_leaves") && id!="minecraft:vine" && id!="minecraft:jungle_sapling" &&
                 id!="minecraft:water" && id!="minecraft:flowing_water" && id!="minecraft:short_grass" &&
                 id!="minecraft:tall_grass" && id!="minecraft:fern" && id!="minecraft:large_fern";
        }
        if(kind==Feature::oakDirt && p.y>=base.y && dirtLike(old))keep=true;
        if(kind==Feature::mangroveRoot && dirtLike(old) &&
            (next=="minecraft:mangrove_roots" || next=="minecraft:muddy_mangrove_roots" ||
             next=="minecraft:mangrove_log" || p.y>=base.y))keep=true;
        if(keep && enabled(Feature::diagnostics))note("Trees | keep "+id+" at "+coords(p)+" instead of "+next);
        return keep;
    }
    bool canGetChunk()const override{return world.canGetChunk();}
    LevelChunk* getChunk(ChunkPos const& p)override{return world.getChunk(p);}
    Block const* tryGetLiquidBlock(BlockPos const& p)const override{return world.tryGetLiquidBlock(p);}
    Block const& getBlock(BlockPos const& p)const override{return sample(p,world.getBlock(p));}
    Block const& getBlockNoBoundsCheck(BlockPos const& p)const override{return sample(p,world.getBlockNoBoundsCheck(p));}
    Block const& getExtraBlock(BlockPos const& p)const override{return world.getExtraBlock(p);}
    gsl::span<BlockDataFetchResult<Block> const> fetchBlocksInBox(BoundingBox const& b,std::function<bool(Block const&)> f)override{return world.fetchBlocksInBox(b,std::move(f));}
    bool hasBiomeTag(uint64 t,BlockPos const& p)const override{return world.hasBiomeTag(t,p);}
    bool hasAnyBiomeTags(gsl::span<uint64 const> t,BlockPos const& p)const override{return world.hasAnyBiomeTags(t,p);}
    bool hasAllBiomeTags(gsl::span<uint64 const> t,BlockPos const& p)const override{return world.hasAllBiomeTags(t,p);}
    bool setBlock(BlockPos const& p,Block const& b,int f)override{return preserve(p,b)||world.setBlock(p,b,f);}
    bool setBlockSimple(BlockPos const& p,Block const& b)override{return preserve(p,b)||world.setBlockSimple(p,b);}
    bool apply()const override{return world.apply();}
    bool placeStructure(BlockPos const& p,StructureTemplate& s,StructureSettings& a)override{return world.placeStructure(p,s,a);}
    bool mayPlace(BlockPos const& p,Block const& b)const override{return world.mayPlace(p,b);}
    bool mayPlacePlacementFilterComponent(BlockPos const& p,Block const& b)const override{return world.mayPlacePlacementFilterComponent(p,b);}
    bool canSurvive(BlockPos const& p,Block const& b)const override{return world.canSurvive(p,b);}
    bool canBeBuiltOver(BlockPos const& p,Block const& b)const override{return world.canBeBuiltOver(p,b);}
    short getMaxHeight()const override{return world.getMaxHeight();}
    short getMinHeight()const override{return world.getMinHeight();}
    bool shimPlaceForOldFeatures(::Feature const& f,BlockPos const& p,Random& rnd)const override{return world.shimPlaceForOldFeatures(f,p,rnd);}
    short getHeightmap(int x,int z)override{return world.getHeightmap(x,z);}
    bool isLegacyLevel()override{return world.isLegacyLevel();}
    Biome const* getBiome(BlockPos const& p)const override{return world.getBiome(p);}
    bool isInBounds(Pos const& p)const override{return world.isInBounds(p);}
    short getLocalWaterLevel(BlockPos const& p)const override{return world.getLocalWaterLevel(p);}
    LevelData const& getLevelData()const override{return world.getLevelData();}
    WorldGenContext const& getContext()override{return world.getContext();}
    void disableBlockSimple()override{world.disableBlockSimple();}
};
static uintptr_t treeTarget=0;
static thread_local std::map<IFeature const*,Feature> trees;
static void treeBindings(Level& level){
    trees.clear();
    auto& reg=level.getFeatureRegistry();
    auto& objects=reg.mFeatureRegistry.get();
    auto slot=ll::memory::getVtableIndex(&IFeature::place);
    auto after=ll::memory::getVtableIndex(&IFeature::isValidPlacement);
    if(!slot && after && *after>0)slot=*after-1;
    // On Win64 the only preceding virtual is the scalar deleting destructor.
    // This pinned SDK can emit a member thunk the LL helper cannot decode.
    if(!slot)slot=1;
    for(auto& [key,index]:reg.mFeatureLookupMap.get()){
        auto const& n=key.getString();
        if(index>=objects.size() || !objects[index])continue;
        auto* obj=objects[index].get();
        Feature f;
        if(n=="minecraft:mega_jungle_tree_feature")f=Feature::jungleBranch;
        else if(n=="minecraft:fancy_oak_tree_feature")f=Feature::oakDirt;
        else if(n=="minecraft:mangrove_tree_feature" || n=="minecraft:tall_mangrove_tree_feature")f=Feature::mangroveRoot;
        else continue;
        auto ptr=ll::memory::dAccess<uintptr_t const*>(obj,0)[*slot];
        if(!treeTarget)treeTarget=ptr;
        if(ptr==treeTarget)trees.emplace(obj,f);
    }
}
LL_TYPE_INSTANCE_HOOK(TreePlace,ll::memory::HookPriority::Normal,IFeature,treeTarget,std::optional<BlockPos>,
                      IFeature::PlacementContext const& c){
    auto it=trees.find(this);
    if(it==trees.end() || !enabled(it->second))return origin(c);
    auto const& p=c.mPos.get();
    auto& target=c.mTarget;
    auto pass=lookup("minecraft:mud");
    if(!pass)return origin(c);
    if(enabled(Feature::diagnostics))note("Trees | "+std::string(features[unsigned(it->second)].key)+" at "+coords(p)+" base "+target.getBlock(p).getTypeName());
    TreeTarget filter(target,it->second,p,*pass);
    // The SDK has no public context constructor. Borrow RNG, logger and
    // render params in a local copy for this synchronous call only.
    using Context=IFeature::PlacementContext;
    static_assert(offsetof(Context,mTarget)==0 && sizeof(c.mTarget)==sizeof(void*));
    alignas(Context) std::byte local[sizeof(Context)];
    std::memcpy(local,&c,sizeof(Context));
    IBlockWorldGenAPI* replacement=&filter;
    std::memcpy(local,&replacement,sizeof(replacement));
    return origin(*reinterpret_cast<Context const*>(local));
}
