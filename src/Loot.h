// Roll on the original entry only after the engine has selected it. A count of
// zero would invalidate the item before the next function sees it. Carry one
// temporary unit across the native looting function and subtract it afterwards.
using LootFn=LootItemFunction;
using LootType=LootFn::FunctionType;
using LootPtr=std::unique_ptr<LootFn>;
struct CountPair {
    LootPtr& count;
    LootPtr& bonus;
    LootPtr originalCount,originalBonus;
    bool carried=false;
    struct Step final:LootFn {
        CountPair& pair;
        bool first;
        Step(CountPair& p,bool f):pair(p),first(f){}
        FunctionType getFunctionType()const override{return first?LootType::SetItemCount:LootType::LootingEnchant;}
        void run(ItemStackBase& item,Random& rng,LootTableContext& ctx,bool modern){
            auto& real=first?pair.originalCount:pair.originalBonus;
            auto apply=[&](ItemStackBase& target){
                if(modern)real->apply26U6(target,rng,ctx);
                else real->applyPreVersion(target,rng,ctx);
            };
            if(first){
                pair.carried=false;
                if(item.isNull())return apply(item);
                ItemStack sample;
                static_cast<ItemStackBase&>(sample)=item;
                apply(sample);
                pair.carried=sample.isNull() || sample.mCount==0;
                item.set(pair.carried?1:int(sample.mCount));
            }else{
                apply(item);
                if(pair.carried && !item.isNull() && item.mCount)item.remove(1);
                pair.carried=false;
            }
        }
        void applyPreVersion(ItemStackBase& i,Random& r,LootTableContext& c)override{run(i,r,c,false);}
        void apply26U6(ItemStackBase& i,Random& r,LootTableContext& c)override{run(i,r,c,true);}
        int applyPreVersion(ItemStackBase& i,Random& r,LootTableContext& c,Trade const& t)override{
            return (first?pair.originalCount:pair.originalBonus)->applyPreVersion(i,r,c,t);
        }
        int apply26U6(ItemStackBase& i,Random& r,LootTableContext& c,Trade const& t)override{
            return (first?pair.originalCount:pair.originalBonus)->apply26U6(i,r,c,t);
        }
    };
    CountPair(LootPtr& a,LootPtr& b):count(a),bonus(b){
        auto first=std::make_unique<Step>(*this,true);
        auto second=std::make_unique<Step>(*this,false);
        originalCount=std::move(a);originalBonus=std::move(b);
        a=std::move(first);b=std::move(second);
    }
    ~CountPair(){
        count=std::move(originalCount);bonus=std::move(originalBonus);
    }
};
LL_TYPE_INSTANCE_HOOK(LootRoll,ll::memory::HookPriority::Normal,LootPool,&LootPool::addRandomItems,void,
                      std::vector<ItemStack>& out,Random& rng,LootTableContext& ctx){
    auto roll=[&]{
        size_t start=out.size();
        origin(out,rng,ctx);
        if(enabled(Feature::R1))captainOmen(out,start,ctx);
    };
    if(!enabled(Feature::zeroLooting))return roll();
    static std::recursive_mutex gate;
    std::lock_guard guard(gate);
    std::vector<std::unique_ptr<CountPair>> pairs;
    for(auto& e:mEntries.get()){
        if(!e || e->getEntryType()!=LootPoolEntry::EntryType::LootItem)continue;
        auto& entry=static_cast<LootItem&>(*e);
        auto& f=entry.mFunctions.get();
        for(size_t i=1;i<f.size();++i){
            if(!f[i] || f[i]->getFunctionType()!=LootType::LootingEnchant ||
               !f[i]->mPredicates->empty())continue;
            // Vanilla meat and wool tables can cook or recolour the stack
            // between the two operations. Those steps preserve unit counts.
            size_t base=i-1;
            while(base>0 && f[base]){
                auto kind=f[base]->getFunctionType();
                if(kind!=LootType::SmeltItem && kind!=LootType::SetItemData &&
                   kind!=LootType::SetDataFromColorIndex)break;
                --base;
            }
            if(!f[base] || f[base]->getFunctionType()!=LootType::SetItemCount ||
               !f[base]->mPredicates->empty())continue;
#ifdef LEGACY_GAME_LAB
            if(entry.mOriginalItemName.get().find("blaze_rod")!=std::string::npos || entry.mOriginalItemName.get().find("ghast_tear")!=std::string::npos){
                auto test=[&](std::string which){
                    std::array<unsigned,6> bins{};
                    int sum=0;
                    for(int k=0;k<4096;k++){
                        std::vector<ItemStack> sample;
                        origin(sample,rng,ctx);
                        int count=0;
                        for(auto& item:sample)if(!item.isNull())count+=int(item.mCount);
                        sum+=count;
                        bins[std::min(5,count)]++;
                    }
                    note("LegacyLab LOOT "+entry.mOriginalItemName.get()+" "+which+" total="+std::to_string(sum)+" zero="+std::to_string(bins[0])+
                         " mean="+std::to_string(sum/4096.0)+" max4="+std::to_string(bins[4]));
                };
                test("before");
                pairs.push_back(std::make_unique<CountPair>(f[base],f[i]));
                test("after");
                continue;
            }
            note("LegacyLab LOOT candidate "+entry.mOriginalItemName.get());
#endif
            pairs.push_back(std::make_unique<CountPair>(f[base],f[i]));
        }
    }
    if(!pairs.empty() && enabled(Feature::diagnostics))note("ZeroLoot | applied "+std::to_string(pairs.size()));
    roll();
}
