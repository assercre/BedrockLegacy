// Included within namespace legacy.
static bool canNest(ItemStackBase const& item){
    if(!enabled(Feature::shulkerNesting) || item.isNull() || item.mCount!=1)return false;
    if(!isBox(item.getTypeName()))return false;
    if(!item.mUserData)return true;
    // Restrict a loaded inner box to ordinary contents.
    auto const& data=*item.mUserData;
    if(data.toBinaryNbt().size()>32768 || data.contains("BlockEntityTag"))return false;
    if(!data.contains("Items"))return true;
    auto const& items=data.at("Items");
    if(items.index()!=Tag::List)return false;
    auto const& list=items.get<ListTag>();
    if(list.size()>27)return false;
    for(auto const& element:list){
        if(!element || element->getId()!=Tag::Compound)return false;
        auto const& entry=static_cast<CompoundTag const&>(*element);
        if(!entry.contains("Name") || entry.at("Name").index()!=Tag::String)return false;
        if(isBox(entry.at("Name").get<StringTag>()))return false;
    }
    return true;
}
LL_TYPE_INSTANCE_HOOK(BoxInput,ll::memory::HookPriority::Normal,ShulkerBoxBlockActor,
    &ShulkerBoxBlockActor::$canPushInItem,bool,int slot,int face,ItemStack const& item){
    if(slot>=0 && slot<27 && canNest(item)){
        ItemStack probe;
        probe.reinit("minecraft:stone",1,0);
        bool ok=origin(slot,face,probe);
        if(enabled(Feature::diagnostics) && slot==0)note("Nesting | hopper allowed="+std::to_string(ok));
        return ok;
    }
    return origin(slot,face,item);
}
LL_TYPE_INSTANCE_HOOK(BoxScreen,ll::memory::HookPriority::Normal,ShulkerBoxContainerValidation,
    &ShulkerBoxContainerValidation::$isItemAllowedInSlot,bool,ContainerScreenContext const& ctx,
    int slot,ItemStackBase const& item,int amount,bool flag){
    if(slot>=0 && slot<27 && amount==1 && canNest(item)){
        ItemStack probe;
        probe.reinit("minecraft:stone",1,0);
        return origin(ctx,slot,probe,amount,flag);
    }
    return origin(ctx,slot,item,amount,flag);
}
