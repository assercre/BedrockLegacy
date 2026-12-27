#pragma once
#include "Features.h"
#include <nlohmann/json.hpp>
#include <filesystem>
#include <fstream>
#include <system_error>
#include <windows.h>

namespace legacy {
namespace fs=std::filesystem;
using Config=nlohmann::json;
inline fs::path settingsFile;

inline Config readDocument(fs::path const& file){
    if(!fs::exists(file))return Config::object();
    std::ifstream input(file,std::ios::binary);
    if(!input)throw std::runtime_error("Cannot read BedrockLegacy settings");
    auto j=Config::parse(input);
    if(!j.is_object())throw std::runtime_error("BedrockLegacy settings must be an object");
    return j;
}
inline Mask decode(Config const& j){
    Mask m=j.value("diagnostics",false)?bit(Feature::diagnostics):0;
    for(auto const& f:features)if(j.value(f.key,f.initial))m|=bit(f.id);
    return m;
}
inline void writeDocument(fs::path const& file,Config const& j){
    auto tmp=file;
    tmp+=L".tmp."+std::to_wstring(GetCurrentProcessId());
    try{
        std::ofstream out(tmp,std::ios::binary|std::ios::trunc);
        out.exceptions(std::ios::failbit|std::ios::badbit);
        out<<j.dump(2)<<'\n';
        out.close();
        if(!MoveFileExW(tmp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
            throw std::system_error((int)GetLastError(),std::system_category(),"Save BedrockLegacy settings");
    }catch(...){
        std::error_code ec;
        fs::remove(tmp,ec);
        throw;
    }
}
// Preserve diagnostic preferences and future/additional keys. Commit runtime values
// only after Windows has replaced the file successfully.
inline void saveFeatures(fs::path const& file,Mask selection,Mask changed=allFeatures){
    Config j=readDocument(file);
    // Reload untouched preferences in case another editor (e.g. ModMenuBE)
    // saved its changes after this panel opened.
    changed&=allFeatures;
    Mask merged=(decode(j)&~changed)|(selection&changed);
    for(auto const& f:features)j[f.key]=has(merged,f.id);
    if(!j.contains("diagnostics"))j["diagnostics"]=false;
    writeDocument(file,j);
    activeFeatures.store(merged);
}
// Upgrade only at startup. A read-only world can still use the in-memory defaults.
inline bool upgradeFeatures(fs::path const& file){
    if(!fs::exists(file))return true;
    auto data=readDocument(file);
    (void)decode(data);
    bool changed=false;
    for(auto const& f:features)if(!data.contains(f.key)){
        data[f.key]=f.initial;
        changed=true;
    }
    if(changed)try{writeDocument(file,data);}catch(...){return false;}
    return true;
}
inline void loadFeatures(fs::path const& file){
    if(!fs::exists(file))saveFeatures(file,defaults);
    else activeFeatures.store(decode(readDocument(file)));
}
}
