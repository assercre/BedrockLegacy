#pragma once
#include "Settings.h"

namespace legacy::magic {
enum class Status { Missing, On, Off, Invalid };
inline constexpr wchar_t project[]=L"https://github.com/FeixiangTMC/FixBlockActorMagic";
inline constexpr char active[]="manifest.json";
inline constexpr char parked[]="manifest.json.bedrocklegacy-off";

// Only an explicit user action in the separate client dialog changes the
// next startup. Never load code, edit the manifest contents or change presets.
inline Status inspect(fs::path const& dir) noexcept {
    try {
        auto attrs=GetFileAttributesW(dir.c_str());
        if(attrs==INVALID_FILE_ATTRIBUTES){
            auto err=GetLastError();
            return err==ERROR_FILE_NOT_FOUND || err==ERROR_PATH_NOT_FOUND ? Status::Missing : Status::Invalid;
        }
        if(dir.filename()!="FixBlockActorMagic" || !(attrs&FILE_ATTRIBUTE_DIRECTORY) ||
           (attrs&FILE_ATTRIBUTE_REPARSE_POINT))return Status::Invalid;
        auto file=[](fs::path const& p){
            auto a=GetFileAttributesW(p.c_str());
            if(a==INVALID_FILE_ATTRIBUTES)return GetLastError()==ERROR_FILE_NOT_FOUND?0:-1;
            return (a&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))?-1:1;
        };
        int on=file(dir/active),off=file(dir/parked);
        if(on<0 || off<0 || on+off!=1)return Status::Invalid;
        auto path=dir/(on?active:parked);
        if(fs::file_size(path)>65536)return Status::Invalid;
        auto m=readDocument(path);
        if(m.value("name","")!="FixBlockActorMagic" || m.value("type","")!="native" ||
           m.value("platform","")!="client" || m.value("entry","")!="FixBlockActorMagic.dll" ||
           file(dir/"FixBlockActorMagic.dll")!=1)return Status::Invalid;
        return on?Status::On:Status::Off;
    } catch(...) {return Status::Invalid;}
}
inline bool available(Status s){return s==Status::On || s==Status::Off;}
inline bool toggle(fs::path const& dir,Status expected) noexcept {
    try {
        if(!available(expected) || inspect(dir)!=expected)return false;
        bool on=expected==Status::On;
        // Same directory, no overwrite, even if an upgrade races the click.
        return MoveFileW((dir/(on?active:parked)).c_str(),(dir/(on?parked:active)).c_str())!=0;
    } catch(...) {return false;}
}
}
