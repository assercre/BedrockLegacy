#pragma once
#include "Rules.h"
#include <optional>
namespace legacy {
// A loose stack and a falling block are distinct even when both contain sand.
// Never claim an unresolved falling block if a sand machine might own it.
inline bool lotteryAcceptsBlock(Mask flags,bool falling,std::string_view id){
    if(!has(flags,Feature::gatewayBlocks))return false;
    if(!falling || !has(flags,Feature::gatewaySand))return true;
    return !id.empty() && !isSand(id);
}

// Rotate the starting gate after each bounded pass. Idle or unloaded gates
// cannot spend the spawn budget. The callback may erase its own entry.
template<class Map,class Send>
void visitGateBatches(Map& batches,std::optional<typename Map::key_type>& cursor,Send send){
    auto it=cursor?batches.lower_bound(*cursor):batches.begin();
    size_t left=batches.size();
    int budget=8;
    while(left && budget && !batches.empty()){
        if(it==batches.end())it=batches.begin();
        auto cur=it++;
        --left;
        if(send(cur))--budget;
    }
    if(!left || batches.empty())cursor.reset();
    else cursor=(it==batches.end()?batches.begin():it)->first;
}
}
