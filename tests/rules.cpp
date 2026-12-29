#include "../src/Rules.h"
#include <cassert>
#include <cstdio>
using namespace legacy;
static void landingAndShellRegression(){
    auto solid=[](int y){return y==242;};
    assert(shellThroughFloor(242.02f,243.12f,-64,solid));
    assert(shellThroughFloor(242.10f,244.f,-64,solid));
    assert(!shellThroughFloor(243.f,244.6f,-64,solid));
    assert(!shellThroughFloor(241.2f,243.f,-64,solid));
    assert(!shellThroughFloor(241.2f,243.8f,-64,[](int){return false;}));
    float t=shellTopFraction(243.2f,-.2f,243.1f);
    assert(t>0 && t<1 && 15.96f+.24f*t>15.99f);
    assert(shellTopFraction(243.2f,.2f,243.1f)<0);
    assert(shellTopFraction(243.2f,-.05f,243.1f)<0);
    for(int code=0;code<4096;++code){
        // Every six-cell column of air, sand, red sand and solid blocks.
        int cells[6];
        for(int i=0;i<6;++i)cells[i]=(code>>(2*i))&3;
        int y=looseSandHeight(50,56,[&](int h){
            assert(h>=50 && h<56);
            int v=cells[h-50];
            return v==0?LandingCell::air:v==3?LandingCell::blocked:LandingCell::sand;
        });
        int base=0;
        while(base<6 && (cells[base]==1 || cells[base]==2))++base;
        if(base==6 || cells[base]==3){assert(y==56);continue;}
        int last=base;
        while(last+1<6 && cells[last+1]==0)++last;
        assert(y==50+(last<base+2?last:base+2));
    }
}
// Real enqueue/drain code, with the game-side addEntity call replaced by a
// deterministic sink. Each failed insert must leave the unsent suffix intact.
static void endSandStress(){
    auto original=activeFeatures.fetch_or(bit(Feature::endPortalSand));
    auto success=[](char){return EndSandResult::sent;};
    for(size_t fail=0;fail<endSandBatch;++fail){
        std::string q="srSRrsRSsR";
        auto before=q;
        EndSandFlow flow;
        size_t calls=0;
        auto sent=flow.drain(q,10,[&](char c){
            assert(c==before[calls]);
            return calls++==fail?EndSandResult::failed:EndSandResult::sent;
        });
        assert(sent==fail && calls==fail+1 && q==before.substr(fail));
        assert(!flow.due(q,11) && flow.due(q,12));
        assert(!flow.drain(q,11,success) && q==before.substr(fail));
    }
    for(unsigned rate: {1u,2u,4u,8u}){
        EndSandFlow flow;
        std::string q;
        for(uint64_t t=0;t<1200;++t){
            for(unsigned i=0;i<rate;++i)assert(queueEndSand(q,i&1,t&1));
            assert(flow.drain(q,t,success)==rate && q.empty());
            assert(!flow.due("s",t)); // No second burst in this tick.
        }
    }
    EndSandFlow flow;
    std::string q(256,'r'); // Unmodified v1 world, already full in 0.5.6.
    assert(validEndSandQueue(q));
    while(q.size()<maxEndSandQueue)assert(queueEndSand(q,true,true));
    assert(!queueEndSand(q,false));
    auto before=q;
    assert(!flow.drain(q,1,[](char){return EndSandResult::offline;}));
    assert(flow.retry==6 && !flow.drain(q,5,success));
    assert(!flow.drain(q,6,[](char){return EndSandResult::blocked;}));
    assert(q==before && flow.retry==8 && !flow.drain(q,7,success));
    for(uint64_t t=8;!q.empty();++t)assert(flow.drain(q,t,success)==endSandBatch);

    // Mix manual and piston input. Replay a save periodically, while varying
    // arrival rates, outlet availability and the exact failed spawn index.
    flow={};
    std::string inputs,outputs;
    unsigned rng=0xEB56;
    auto draw=[&](){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;};
    size_t refused=0;
    uint64_t t=0;
    for(;t<250000;++t){
        auto incoming=draw()%13;
        for(unsigned i=0;i<incoming;++i){
            auto v=draw();
            if(queueEndSand(q,v&1,v&2))inputs.push_back("srSR"[v&3]);
            else{assert(q.size()==maxEndSandQueue);++refused;}
        }
        auto n=outputs.size();
        auto count=flow.drain(q,t,[&](char c){
            if(t%997<90)return EndSandResult::offline;
            if(t%359<33)return EndSandResult::blocked;
            if(!(draw()%53))return EndSandResult::failed;
            outputs.push_back(c);
            return EndSandResult::sent;
        });
        assert(count<=endSandBatch && outputs.size()==n+count && outputs.size()+q.size()==inputs.size());
        if(t%251==0){
            assert(validEndSandQueue(q) && inputs.compare(outputs.size(),q.size(),q)==0);
            std::string saved=q;
            flow={};
            q=std::move(saved);
        }
    }
    for(;!q.empty();++t){
        auto sent=flow.drain(q,t,[&](char c){outputs.push_back(c);return EndSandResult::sent;});
        assert(sent || !flow.due(q,t));
    }
    assert(inputs==outputs && inputs.size()>1000000);
    std::printf("End portal queue: %zu FIFO deliveries, %zu full refusals, 250000 mixed ticks.\n",
                outputs.size(),refused);
    activeFeatures.store(original);
}
int main() {
    landingAndShellRegression();
    endSandStress();
    assert(!enabled(Feature::magicBedrock) && !enabled(Feature::gatewaySand));
    assert(!airEnabled() && !enabled(Feature::shulkerNesting));
    for(auto f:{Feature::airBedrock,Feature::infiniteBlock,Feature::portalBlock}){
        activeFeatures.fetch_or(bit(f));assert(airEnabled());
        activeFeatures.fetch_and(~bit(f));assert(!airEnabled());
    }
    assert(isTwin("minecraft:tall_grass") && isTwin("minecraft:wooden_door"));
    assert(isTwin("minecraft:large_fern") && isTwin("minecraft:sunflower"));
    for(auto s:{"addon:wooden_door","minecraft:iron_door","minecraft:oak_trapdoor","minecraft:short_grass"})
        assert(!isTwin(s));
    assert(isBox("minecraft:shulker_box") && isBox("minecraft:undyed_shulker_box") && isBox("minecraft:red_shulker_box"));
    assert(!isBox("example:red_shulker_box") && !isBox("minecraft:shulker_shell"));
    for(auto s:{"minecraft:stone","minecraft:glass","minecraft:red_sand","minecraft:tnt"})
        assert(copyable(s));
    for(auto s:{"minecraft:air","minecraft:portal","minecraft:bedrock","minecraft:slime","minecraft:sticky_piston",
                "minecraft:moving_block","minecraft:command_block","minecraft:water","minecraft:shulker_box","addon:stone"})
        assert(!copyable(s));
    assert(outerGatePair(96,75,-16,-1024,76,224));
    assert(!outerGatePair(-1024,76,224,96,75,-16));
    assert(!outerGatePair(20,75,-16,511,76,0));
    assert(!outerGatePair(0,75,0,512,256,0));
    assert(outerGatePair(-256,0,0,0,255,512));
    assert(acceptsGateInput(4000,32,64) && !acceptsGateInput(4000,33,64));
    assert(!acceptsGateInput(0,0,0) && !acceptsGateInput(0,-1,1));
    assert(pairedInstantEffects(17,17,6,7) && pairedInstantEffects(17,17,7,6));
    assert(!pairedInstantEffects(17,18,6,7) && !pairedInstantEffects(17,17,7,7));
    assert(isSand("minecraft:sand") && isSand("minecraft:red_sand"));
    assert(!isSand("minecraft:gravel") && !isSand("minecraft:white_concrete_powder"));
    // Recorded single-piston transfer. Hand drops, missed strokes,
    // unloaded targets and an unrelated gateway activation must not resume.
    for(auto block:{"minecraft:sand","minecraft:red_sand"}){
        SandStroke trace{};
        assert(trace.step(1,block,true,true,true,false,true)==SandStep::observe);
        assert(trace.step(2,block,true,true,false,true,true)==SandStep::resume);
        for(unsigned bits=0;bits<64;++bits){
            SandStroke sample{};
            if(bits&1)assert(sample.step(1,block,true,true,true,false,true)==SandStep::observe);
            auto decision=sample.step((bits&2)?2:5,block,bits&4,bits&8,false,bits&16,bits&32);
            assert(decision==(bits==63?SandStep::resume:SandStep::discard));
        }
        assert(trace.step(2,"minecraft:gravel",true,true,false,true,true)==SandStep::discard);
        assert(trace.step(2,trace.seed=='r'?"minecraft:sand":"minecraft:red_sand",true,true,false,true,true)==SandStep::discard);
    }
    for(int from=-1;from<=3;++from)for(int to=-1;to<=3;++to)
        assert(rideDimensions(from,to)==((from==0 && (to==1 || to==2)) || (to==0 && (from==1 || from==2))));
    assert(exitTicked(72742,72741) && exitTicked(72742,72742));
    assert(!exitTicked(72842,72835) && !exitTicked(5,0) && !exitTicked(5,6));
    std::string portal;
    assert(!queueEndSand(portal,false) && !queueEndSand(portal,true,true) && portal.empty());
    activeFeatures.fetch_or(bit(Feature::endPortalSand));
    assert(queueEndSand(portal,false) && queueEndSand(portal,true) && portal=="sr");
    assert(validEndSandQueue(portal));
    assert(queueEndSand(portal,false,true) && queueEndSand(portal,true,true) && portal=="srSR");
    assert(validEndSandQueue(portal) && !validSandQueue(portal) && !validEndSandQueue("Sx"));
    for(unsigned i=0;i<4;i++){
        assert(redEndSand(portal[i])==bool(i%2));
        assert(looseEndSand(portal[i])==(i>=2));
    }
    assert(!queueSand(portal,true));
    while(portal.size()<maxEndSandQueue)assert(queueEndSand(portal,true));
    assert(!queueEndSand(portal,false) && !queueEndSand(portal,true,true));
    assert(validEndSandQueue(portal) && !validEndSandQueue(portal+"s"));
    activeFeatures.fetch_and(~bit(Feature::endPortalSand));
    std::string grains;
    assert(!queueSand(grains,false) && grains.empty());
    activeFeatures.fetch_or(bit(Feature::gatewaySand));
    assert(validSandQueue("") && validSandQueue("srrs"));
    assert(!validSandQueue("rS") && !validSandQueue("x"));
    for(size_t i=0;i<maxGateQueue;i++){
        assert(queueSand(grains,i%2==1));
        assert(grains.back()==(i%2==1?'r':'s') && validSandQueue(grains));
    }
    assert(!queueSand(grains,true) && grains.size()==maxGateQueue);
    assert(!validSandQueue(grains+"r"));
    activeFeatures.fetch_and(~bit(Feature::gatewaySand));
    for(auto id:{"minecraft:dirt","minecraft:glass","minecraft:mud","minecraft:obsidian","minecraft:chest"})
        assert(protectJungleBlock(id));
    for(auto id:{"minecraft:air","minecraft:jungle_sapling","minecraft:jungle_leaves","minecraft:vine","minecraft:water"})
        assert(!protectJungleBlock(id));
    // A descending arrow must actually cross the top of the selected box.
    assert(shellContact(true,243.1f,243.1f,-.94f,242.86f)==ShellContact::lift);
    assert(shellContact(true,243.20f,243.1f,-.13f,243.07f)==ShellContact::lift);
    assert(shellContact(true,243.28f,243.1f,-.08f,243.20f)==ShellContact::passMargin);
    assert(shellContact(true,243.11f,243.1f,.11f,243.22f)==ShellContact::passMargin);
    assert(shellContact(true,243.0f,243.1f,-.1f,242.9f)==ShellContact::normal);
    assert(shellContact(false,243.1f,243.1f,-.1f,243.f)==ShellContact::normal);
    assert(shellContact(true,243.1f,243.1f,0,243.1f)==ShellContact::normal);
    assert(canKeep(7, false) && canKeep(6, true));
    assert(!canKeep(6, false) && !canKeep(7, true) && !canKeep(19, true));
    activeFeatures.fetch_and(~bit(Feature::A1));
    assert(!canKeep(7, false) && canKeep(6,true));
    activeFeatures.fetch_or(bit(Feature::A1)); activeFeatures.fetch_and(~bit(Feature::A2));
    assert(canKeep(7, false) && !canKeep(6,true));
    assert(enabled(Feature::campfireXP) && !enabled(Feature::instantDeath));
    assert(!enabled(Feature::zeroLooting));
    assert(!enabled(Feature::endPortalLava) && !enabled(Feature::hostileScaling));
    assert(difficultyHit(6,0)==0 && difficultyHit(6,1)==4 && difficultyHit(6,2)==6 && difficultyHit(6,3)==9);
    assert(difficultyHit(1,1)==1 && difficultyHit(2,1)==2 && difficultyHit(3,1)==2.5f);
    assert(difficultyHit(-1,3)==-1 && difficultyHit(6,99)==6);
    assert(isFire("minecraft:campfire") && isFire("minecraft:soul_campfire"));
    assert(!isFire("minecraft:fire") && !isFire("minecraft:soul_fire"));
    assert(isPortalSpawn("zombie_pigman") && !isPortalSpawn("piglin") && !isPortalSpawn("zombie"));
    assert(atCenter(38.490002f, -10.51f, true, false, true));
    assert(atCenter(-.5f, 0.5f, true, false, true));
    assert(std::floor(-10.51f)==-11 && std::floor(38.49f)==38);
    assert(!atCenter(1.5f, 1.5f, false, false, true));
    assert(!atCenter(1.5f, 1.5f, true, true, true));
    assert(!atCenter(1.5f, 1.5f, true, false, false));
    assert(!atCenter(1.0f, 1.0f, true, false, true));
    activeFeatures.fetch_and(~bit(Feature::S1));
    assert(!atCenter(1.5f, 1.5f, true, false, true));
    assert(isPlant("minecraft:azalea") && isPlant("minecraft:flowering_azalea"));
    assert(!isPlant("minecraft:azalea_leaves") && !isPlant("minecraft:flowering_azalea_leaves"));
    activeFeatures.fetch_and(~bit(Feature::azalea));
    assert(!isPlant("minecraft:azalea") && isPlant("minecraft:flowering_azalea"));
    activeFeatures.fetch_or(bit(Feature::azalea)); activeFeatures.fetch_and(~bit(Feature::floweringAzalea));
    assert(isPlant("minecraft:azalea") && !isPlant("minecraft:flowering_azalea"));
    for(int i=1;i<=5;++i)assert(correctedDiscount(-45,-20*i)==-25*i);
    assert(correctedDiscount(-25,-20)==-25 && correctedDiscount(-45,-120)==-45);
    assert(correctedDiscount(-45,-35)==-45 && correctedDiscount(0,0)==0);
    bool scope=false;
    {ScopedFlag outer(scope);assert(scope);{ScopedFlag inner(scope,false);assert(!scope);}assert(scope);}
    assert(!scope);
    std::puts("All BedrockLegacy rule checks passed.");
}
