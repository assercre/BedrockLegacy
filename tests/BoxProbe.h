// Test builds only. Observe changes at fixed positions in the isolated lab.
static void inspectLabBoxes(Level& level){
    auto dim=level.getDimension(0).lock();
    if(!dim)return;
    auto& r=dim->getBlockSourceFromMainChunkSource();
    if(!r.areChunksFullyLoaded({9,180,12},0))return;
    static std::array<std::string,5> last;
    for(int y=178;y<=182;++y){
        auto* a=r.getBlockEntity({9,y,12});
        std::string message;
        if(a && (a->getType()==BlockActorType::Hopper || a->getType()==BlockActorType::ShulkerBox)){
            auto* c=static_cast<VanillaBlockActor*>(a)->getContainer();
            if(c){
                auto const& item=c->getItem(0);
                if(!item.isNull()){
                    message=item.getTypeName();
                    if(item.mUserData)message+=" "+item.mUserData->toSnbt(SnbtFormat::Minimize);
                    message+=" allowed="+std::to_string(canNest(item));
                }
            }
        }
        auto& prev=last[y-178];
        if(prev!=message){
            note("LegacyLab | "+std::to_string(y)+" "+message.substr(0,550));
            prev=message;
        }
    }
}
