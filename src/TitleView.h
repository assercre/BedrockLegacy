#pragma once
#include "Features.h"
#include "MagicSwitch.h"
#include <algorithm>
#include <bit>
#include <cmath>
#include <initializer_list>
#include <string>

namespace legacy::title {
struct Rect {
    float x{},y{},w{},h{};
    bool hit(float a,float b)const{return a>=x && a<x+w && b>=y && b<y+h;}
};
inline bool isTitle(std::string_view s){
    return s=="start_screen" || s=="start.start_screen" || s=="start" ||
           s.starts_with("start_screen - ") || s=="main_menu_screen";
}
inline bool foreground(std::string_view view,std::string_view top,bool leaving){
    return !leaving && isTitle(view) && (top.empty() || isTitle(top));
}
enum Action : int {
    None=-1, First=0, TabRestore=int(features.size()), TabGameplay, TabFix,
    Magic, Search, EnabledOnly, AllOn, AllOff, Reset, Presets, Cancel, Save, Close, Entry, Scroll, End,
    ClearSearch=End, SandProfile, MixedProfile, DrawProfile, AzaleaProfile, UndoProfile, MagicBack, MagicLink, MagicToggle
};
constexpr bool row(int id){return id>=First && id<TabRestore;}
static_assert(TabRestore==features.size());
constexpr Mask special=allFeatures & ~(bit(Feature::gatewaySand)-1);
constexpr int windowRows=12;
struct Group {
    int column;
    char const* label;
    bool caution;
    std::initializer_list<Feature> items;
};
// Keep stable setting IDs. The two columns share one scroll offset measured in
// items, so a heading never ends up orphaned at the bottom of the viewport.
inline constexpr Group groups[]={
    {0,"刷怪与袭击",false,{Feature::S1,Feature::S2,Feature::S3,Feature::S5,Feature::R1,Feature::R2}},
    {0,"生物与碰撞箱",false,{Feature::azalea,Feature::floweringAzalea,Feature::D1,Feature::S7,Feature::immortalMob}},
    {0,"传送门与折跃门",true,{Feature::projectilePortal,Feature::entityPortal,Feature::riderPortal,Feature::riderGateway,Feature::gatewaySand,Feature::endPortalSand,Feature::gatewayBlocks}},
    {1,"交易与兑换",false,{Feature::D6,Feature::D7}},
    {1,"药箭与击杀",false,{Feature::A1,Feature::A2,Feature::F13,Feature::campfireXP}},
    {1,"红石与附魔书",false,{Feature::seaLantern,Feature::D3a,Feature::D4,Feature::D5}},
    {1,"特殊装置与容器",true,{Feature::pickleBedrock,Feature::shulkerNesting}},
    {1,"凋灵",true,{Feature::witherBreak,Feature::witherHits}},
};
struct ItemPos { int column=-1, index=-1, group=-1; };
inline constexpr auto positions=[]{
    std::array<ItemPos,features.size()> result{};
    int count[2]{};
    for(int g=0;g<std::size(groups);++g){
        int col=groups[g].column;
        for(auto id:groups[g].items)
            result[int(id)]={col,count[col]++,g};
    }
    return result;
}();
inline constexpr auto columnRows=[]{
    std::array<int,2> count{};
    for(auto& g:groups)count[g.column]+=int(g.items.size());
    return count;
}();
constexpr int perColumn=std::max(columnRows[0],columnRows[1]), maxScroll=perColumn-windowRows;
constexpr int firstRow(int col,int first){return std::min(first,columnRows[col]-windowRows);}
constexpr int pageOf(int id){
    if(id==int(Feature::instantDeath) || id==int(Feature::hostileScaling) ||
       id==int(Feature::javaWeakLoading) || id==int(Feature::netherRoof))return TabGameplay;
    if(id==int(Feature::endPortalLava) || id==int(Feature::zeroLooting) ||
       id==int(Feature::oakDirt) || id==int(Feature::jungleBranch) || id==int(Feature::mangroveRoot))return TabFix;
    return TabRestore;
}
constexpr bool onPage(int id,int page){
    if(id==Scroll)return page==TabRestore;
    return !row(id)||pageOf(id)==page;
}
constexpr bool visible(int id,int page,int first=0){
    if(!onPage(id,page))return false;
    if(page!=TabRestore || !row(id))return true;
    first=firstRow(positions[id].column,first);
    int line=positions[id].index;
    return line>=first && line<first+windowRows;
}
constexpr int slot(int column,int index){
    for(int i=0;i<TabRestore;++i)
        if(positions[i].column==column && positions[i].index==index)return i;
    return None;
}
inline constexpr auto order=[]{
    std::array<int,Close> ids{};
    int end=0;
    for(int i=0;i<perColumn;++i)for(int c:{0,1})
        if(i<columnRows[c])ids[end++]=slot(c,i);
    for(int id=0;id<TabRestore;++id)if(positions[id].column<0)ids[end++]=id;
    for(int id=TabRestore;id<Close;++id)ids[end++]=id;
    return ids;
}();
constexpr int placeOf(int id){
    for(int i=0;i<Close;++i)if(order[i]==id)return i;
    return 0;
}
static_assert([]{
    for(int i=0;i<Close;++i)if(placeOf(order[i])!=i)return false;
    for(int i=0;i<TabRestore;++i)
        if((positions[i].column>=0)!=(pageOf(i)==TabRestore))return false;
    return true;
}());
struct RowLayout { float y=0; int heading=0; };
inline constexpr auto listRows=[]{
    std::array<std::array<RowLayout,features.size()>,maxScroll+1> layouts{};
    for(int first=0;first<=maxScroll;++first)for(int col:{0,1}){
        int start=firstRow(col,first),end=start+windowRows;
        auto head=[&](int i){return i==start || positions[slot(col,i)].group!=positions[slot(col,i-1)].group;};
        int count=0;
        for(int i=start;i<end;++i)count+=head(i);
        float y=56;
        int height=count>4?12:16;
        float gap=count>1?(292.f-19*windowRows-height*count)/(count-1):0;
        for(int i=start;i<end;++i){
            if(head(i))y+=height+(i==start?0.f:gap);
            layouts[first][slot(col,i)]={y,head(i)?height:0};
            y+=19;
        }
    }
    return layouts;
}();
struct Layout {
    static constexpr float width=412,height=410;
    float w=0,h=0,k=0,ox=0,oy=0,bk=0;
    Rect entry{};
    static Layout place(float w,float h){
        Layout l;
        if(!std::isfinite(w)||!std::isfinite(h)||w<160||h<96)return l;
        l.w=w;l.h=h;
        l.k=std::min({1.15f,(w-10)/width,(h-10)/height});
        l.ox=(w-width*l.k)*.5f;l.oy=(h-height*l.k)*.5f;
        l.bk=std::min({1.f,w/362.f,h/194.f});
        l.entry={7*l.bk,std::floor(h*.436f-11*l.bk),74*l.bk,22*l.bk};
        return l;
    }
    Rect map(Rect r)const{return {ox+k*r.x,oy+k*r.y,k*r.w,k*r.h};}
    static constexpr float arrow=11, track=292-2*arrow;
    static constexpr float thumb=track*windowRows/perColumn, travel=track-thumb;
    float thumbTop(int first)const{return oy+k*(56+arrow+travel*first/maxScroll);}
    Rect control(int id,int first=0)const{
        if(id>=TabRestore && id<=Magic)return map({10.f+99.f*(id-TabRestore),32,95,20});
        if(row(id)){
            if(pageOf(id)==TabRestore){
                if(!visible(id,TabRestore,first))return {};
                return map({10.f+193*positions[id].column,listRows[first][id].y,187,18});
            }
            int index=0;
            for(int j=0;j<id;++j)if(pageOf(j)==pageOf(id))++index;
            return map({10.f,76.f+52*index,392,46});
        }
        switch(id){
          case Search:return map({79,5,156,18});
          case EnabledOnly:return map({239,5,66,18});
          case Presets:return map({191,380,50,22});
          case Scroll:return map({393,56,9,292});
          case Entry:return entry;
          case Close:return map({383,5,22,18});
          case AllOn:return map({10,380,49,22});
          case AllOff:return map({63,380,49,22});
          case Reset:return map({116,380,71,22});
          case Cancel:return map({245,380,57,22});
          case Save:return map({306,380,96,22});
          default:return {};
        }
    }
    int hit(bool open,float x,float y,int page=TabRestore,int first=0)const{
        if(k==0)return None;
        if(!open)return entry.hit(x,y)?Entry:None;
        if(page==TabRestore && control(Scroll).hit(x,y))return Scroll;
        for(int i=0;i<Entry;++i)if(visible(i,page,first) && control(i,first).hit(x,y))return i;
        return None;
    }
};
// English config names are stable. Add initials from the panel labels and
// common device names so a player can find both sand switches with "ss".
inline constexpr std::string_view initials[]={
    "xbjjqsg","jszlcsjkcm","ptdjhcjy","skddjhcjy","shzjmslj ysj","zlzjmslj ysj",
    "jcljcfxj","zycmdjzk","ywlkhscj","yhdrstysjy gh","hjdhsdd",
    "mdzymss shuasha","qyhqt",
    "stqc","ddswshsndbh","mdmtyjshxf","ldlqdxf","dlzsyehhqcm",
    "fwjstzdmjm","swqsccsm","swqsczym","dlsjh10kpk","dlsjjg10k",
    "dxsblnt","dclmczbh","hsgbszxf","jsdzzjhdbxzz","qybydsjy","qybdysj",
    "hlnscqsc","rgsg","ynjsjpzx","xbhsdd","scsyssh","hyfjsdh tnt",
    "mdcsmss mdmss shuasha","hpcddsyfk","zymsfk cj choujiang","sysbssw",
    "java qkrjz rjz ruojiazai lazy chunk","xjjydc jz dysc nether roof"
};
static_assert(std::size(initials)==features.size());
inline bool matches(int id,std::string_view query){
    if(query.empty() || initials[id].find(query)!=std::string_view::npos)return true;
    std::string_view key=features[id].key;
    if(key.size()<query.size())return false;
    for(size_t i=0;i+query.size()<=key.size();i++){
        size_t j=0;
        while(j<query.size()){
            char c=key[i+j];
            if(c>='A' && c<='Z')c=char(c-'A'+'a');
            if(c!=query[j])break;
            ++j;
        }
        if(j==query.size())return true;
    }
    return false;
}
struct State {
    bool open=false,error=false;
    bool magicOpen=false;
    magic::Status magicMode=magic::Status::Missing;
    std::string magicNotice;
    void showMagic(magic::Status mode){
        magicMode=mode;magicOpen=true;magicNotice.clear();focus=MagicBack;
        hover=None;editing=false;cancelPress();
    }
    void leaveMagic(){
        magicOpen=false;focus=Magic;hover=None;cancelPress();
    }
    void stepMagic(int d){
        keyboard=true;
        int count=magic::available(magicMode)?3:2;
        focus=MagicBack+(focus-MagicBack+d+count)%count;
    }
    Mask draft{},baseline{};
    int focus=None,hover=None,pressed=None,page=TabRestore,first=0;
    float grip=-1;
    bool keyboard=false,only=false,editing=false,profiles=false;
    std::string query;
    // Rebuild only on edits, never for individual draw calls or mouse moves.
    std::array<int,TabRestore> results{};
    int count=0,offset=0;
    void begin(Mask m){
        *this=State{};
        baseline=draft=m&allFeatures;
        open=true;focus=slot(0,0);
    }
    void dismiss(){*this=State{};}
    bool dirty()const{return draft!=baseline;}
    bool filtered()const{return !query.empty() || only;}
    bool splitGate()const{return has(draft,Feature::gatewaySand) && has(draft,Feature::gatewayBlocks);}
    int highlight()const{return keyboard?focus:hover;}
    void mouseAt(int id){hover=id;keyboard=false;}
    bool press(int id){
        pressed=(open || id==Entry)?id:None;
        return open || pressed==Entry;
    }
    int release(int id){
        int prior=pressed;
        pressed=None;
        return prior==id?id:None;
    }
    void cancelPress(){pressed=None;grip=-1;}
    int top()const{return filtered()?offset:first;}
    int limit()const{
        if(magicOpen || profiles)return 0;
        if(filtered())return std::max(0,(count+1)/2-windowRows);
        return page==TabRestore?maxScroll:0;
    }
    float barHeight()const{return Layout::track*windowRows/(windowRows+limit());}
    float barTop(Layout const& l,int start)const{
        return l.thumbTop(0)+l.k*Layout::track*start/(windowRows+limit());
    }
    int resultIndex(int id)const{
        for(int i=0;i<count;++i)if(results[i]==id)return i;
        return -1;
    }
    bool shown(int id)const{
        if(magicOpen)return id==MagicBack || id==MagicLink || (id==MagicToggle && magic::available(magicMode));
        if(id==Scroll)return limit()>0;
        if(id==ClearSearch)return !query.empty();
        if(id>=SandProfile && id<=UndoProfile)return profiles;
        if(!row(id))return id>=TabRestore && id<=Close;
        if(profiles)return false;
        if(!filtered())return visible(id,page,first);
        int i=resultIndex(id);
        return i>=offset*2 && i<(offset+windowRows)*2;
    }
    Rect bounds(Layout const& l,int id)const{
        if(magicOpen && shown(id))return l.map({10.f+132*(id-MagicBack),313,128,28});
        if(id==ClearSearch)return l.map({216,5,18,18});
        if(id>=SandProfile && id<=UndoProfile)return l.map({10,79.f+52*(id-SandProfile),392,46});
        if(row(id) && filtered()){
            int i=resultIndex(id)-2*offset;
            if(i<0 || i>=2*windowRows)return {};
            return l.map({10.f+193*(i%2),73.f+23*(i/2),187,21});
        }
        return l.control(id,first);
    }
    int hit(Layout const& l,float x,float y)const{
        if(!l.k)return None;
        if(!open)return l.entry.hit(x,y)?Entry:None;
        if(magicOpen){
            for(int id=MagicBack;id<=MagicToggle;++id)
                if(shown(id) && bounds(l,id).hit(x,y))return id;
            return None;
        }
        if(shown(ClearSearch) && bounds(l,ClearSearch).hit(x,y))return ClearSearch;
        if(shown(Scroll) && l.control(Scroll).hit(x,y))return Scroll;
        for(int i=TabRestore;i<=Close;++i)if(l.control(i).hit(x,y))return i;
        if(profiles){
            for(int i=SandProfile;i<=UndoProfile;++i)if(bounds(l,i).hit(x,y))return i;
        }else if(filtered()){
            for(int i=offset*2;i<std::min(count,(offset+windowRows)*2);++i)
                if(bounds(l,results[i]).hit(x,y))return results[i];
        }else return l.hit(true,x,y,page,first);
        return None;
    }
    void refresh(bool reset=true){
        count=0;
        if(filtered()){
            for(int i=0;i<TabRestore;++i){
                int id=order[i];
                if((!only || has(draft,features[id].id)) && matches(id,query))results[count++]=id;
            }
        }
        offset=reset?0:std::min(offset,limit());
        hover=None;cancelPress();
    }
    void search(){
        profiles=false;editing=true;keyboard=true;focus=Search;
        cancelPress();
    }
    void type(char c){
        if(!open || !editing)return;
        if(c>='A' && c<='Z')c=char(c-'A'+'a');
        if(c=='\b'){
            if(!query.empty())query.pop_back();
        }else if(((c>='a' && c<='z') || (c>='0' && c<='9')) && query.size()<22)query+=c;
        else return;
        keyboard=true;
        refresh();
    }
    bool back(){
        if(profiles){profiles=false;focus=Presets;}
        else if(editing || filtered()){editing=only=false;query.clear();refresh();focus=Search;}
        else return false;
        cancelPress();hover=None;
        return true;
    }
    void reveal(int id){
        if(filtered()){
            int i=resultIndex(id);
            if(i>=0)offset=std::clamp(offset,std::max(0,i/2-windowRows+1),std::min(i/2,limit()));
        }else if(row(id) && pageOf(id)==TabRestore && !visible(id,TabRestore,first)){
            int i=positions[id].index;
            first=std::clamp(first,std::max(0,i-windowRows+1),std::min(i,maxScroll));
        }
    }
    void scrollTo(int line,bool byKey=false){
        if(!open || !limit())return;
        keyboard=byKey;hover=None;pressed=None;
        if(filtered()){
            offset=std::clamp(line,0,limit());
            if(row(focus)){
                int i=resultIndex(focus);
                int y=std::clamp(i/2,offset,offset+windowRows-1);
                focus=results[std::min(2*y+(i&1),count-1)];
            }
            return;
        }
        first=std::clamp(line,0,maxScroll);
        if(row(focus)){
            auto p=positions[focus];
            int start=firstRow(p.column,first);
            focus=slot(p.column,std::clamp(p.index,start,start+windowRows-1));
        }
    }
    void wheel(int data){
        if(!open || !limit() || !data)return;
        cancelPress();
        scrollTo(top()+(data>0?-1:1));
    }
    void scrollPress(Layout const& l,float y){
        cancelPress();
        if(!open || !limit() || !l.k)return;
        auto bar=l.control(Scroll);
        if(y<bar.y+l.k*Layout::arrow)scrollTo(top()-1);
        else if(y>=bar.y+bar.h-l.k*Layout::arrow)scrollTo(top()+1);
        else{
            float pos=(y-barTop(l,top()))/l.k;
            grip=pos>=0 && pos<barHeight()?pos:barHeight()*.5f;
            drag(l,y);
        }
    }
    void drag(Layout const& l,float y){
        if(grip<0 || !l.k || !limit())return;
        auto pos=((y-l.thumbTop(0))/l.k-grip)/(Layout::track-barHeight());
        scrollTo(int(std::lround(std::clamp(pos,0.f,1.f)*limit())));
    }
    void jump(bool bottom){
        if(!open || profiles || (!filtered() && page!=TabRestore))return;
        editing=false;keyboard=true;
        cancelPress();scrollTo(bottom?limit():0,true);
        if(filtered()){
            focus=count?results[bottom?count-1:0]:Search;
            return;
        }
        int col=row(focus)?positions[focus].column:0;
        focus=slot(col,bottom?columnRows[col]-1:0);
    }
    void step(int d){
        keyboard=true;editing=false;
        if(profiles){
            if(!row(focus) && focus>=TabRestore && focus<Close){
                if((d>0 && focus==Save) || (d<0 && focus==TabRestore))
                    focus=d>0?SandProfile:UndoProfile;
                else focus+=d;
            }else if(d>0 && focus==UndoProfile)focus=TabRestore;
            else if(d<0 && focus==SandProfile)focus=Save;
            else focus+=d;
            return;
        }
        do{focus=order[(placeOf(focus)+d+Close)%Close];}
        while(row(focus) && (filtered()?resultIndex(focus)<0:!onPage(focus,page)));
        reveal(focus);
    }
    void vertical(int d){
        keyboard=true;editing=false;
        if(profiles){
            if(focus>=SandProfile && focus<=UndoProfile)
                focus=focus==SandProfile && d<0?page:focus==UndoProfile && d>0?Presets:focus+d;
            else focus=d>0?SandProfile:UndoProfile;
            return;
        }
        if(filtered()){
            if(!count){focus=focus==Search?EnabledOnly:Search;return;}
            if(row(focus)){
                int i=resultIndex(focus)+2*d;
                focus=i<0?Search:i>=count?Save:results[i];
            }else focus=results[d>0?0:count-1];
            reveal(focus);
            return;
        }
        if(!row(focus)){
            bool tabs=focus>=TabRestore && focus<=EnabledOnly;
            if(tabs && d<0){focus=Save;return;}
            if(!tabs && d>0){focus=page;return;}
            if(page==TabRestore){
                int col=focus>=Cancel?1:0;
                focus=slot(col,firstRow(col,first)+(tabs?0:windowRows-1));
            }else{
                for(int j=0;j<TabRestore;++j){
                    int id=tabs?j:TabRestore-1-j;
                    if(pageOf(id)==page){focus=id;break;}
                }
            }
        }else if(page==TabRestore){
            auto p=positions[focus];
            int i=p.index+d;
            focus=i<0?page:i>=columnRows[p.column]?(p.column?Save:AllOn):slot(p.column,i);
            reveal(focus);
        }else{
            for(int i=focus+d;row(i);i+=d)if(pageOf(i)==page){focus=i;return;}
            focus=d<0?page:AllOn;
        }
    }
    void horizontal(int d){
        keyboard=true;editing=false;
        constexpr int tabs=TabFix-TabRestore+1;
        if(focus>=TabRestore && focus<=TabFix)focus=TabRestore+(focus-TabRestore+d+tabs)%tabs;
        else if(row(focus) && filtered()){
            int i=resultIndex(focus)^1;
            if(i<count)focus=results[i];
        }else if(row(focus) && page==TabRestore){
            auto p=positions[focus];
            focus=slot(1-p.column,p.index-firstRow(p.column,first)+firstRow(1-p.column,first));
        }else if(row(focus))focus=page;
        else step(d);
    }
    template<class Write>
    void activate(int id,Write write){
        if(!open)return;
        if(id==Close || id==Cancel){dismiss();return;}
        if(id==Save){
            if(!dirty() || write(draft))dismiss();
            else error=true;
            return;
        }
        if(id==Search){search();return;}
        editing=false;
        if(id>=TabRestore && id<=TabFix){
            page=id;focus=id;profiles=only=false;query.clear();refresh();return;
        }
        if(id==ClearSearch){query.clear();refresh();search();return;}
        if(id==EnabledOnly){
            profiles=false;only=!only;focus=id;refresh();return;
        }
        if(id==Presets){
            profiles=!profiles;focus=profiles?SandProfile:Presets;
            hover=None;cancelPress();return;
        }
        if(!shown(id))return;
        if(row(id))draft^=bit(features[id].id);
        else if(id==Reset)draft=defaults;
        else if(id==AllOn)draft=allFeatures;
        else if(id==AllOff)draft=0;
        else if(id==SandProfile)draft=(draft|bit(Feature::gatewaySand)|bit(Feature::endPortalSand)) & ~bit(Feature::gatewayBlocks);
        else if(id==MixedProfile)draft|=bit(Feature::gatewayBlocks)|bit(Feature::gatewaySand)|bit(Feature::endPortalSand);
        else if(id==DrawProfile)draft=(draft|bit(Feature::gatewayBlocks)) & ~bit(Feature::gatewaySand);
        else if(id==AzaleaProfile)draft=bit(Feature::azalea)|bit(Feature::floweringAzalea);
        else if(id==UndoProfile)draft=baseline;
        else return;
        if(profiles){
            profiles=only=false;query.clear();refresh();
            if(id>=SandProfile && id<=UndoProfile)id=Presets;
        }
        focus=id;error=false;
        if(only){
            int was=resultIndex(id);
            refresh(false);
            if(row(id))focus=count?results[std::min(was,count-1)]:EnabledOnly;
        }
    }
};
// A renderer implements fill(), text() and finish(). The same primitives are
// consumed by the game adapter and the headless layout checks.
template<class Paint>
void draw(Layout const& l, State const& s, Paint& p,bool saved=false){
    if(!l.k)return;
    using U=unsigned;
    constexpr U white=0xf7f8f6, dark=0x16191a, green=0x76ea69, amber=0xffcb70;
    auto slab=[&](Rect r,U c){p.fill(r,c,1.f);};
    auto txt=[&](Rect r,std::string const& t,U c,float size=1.f,bool center=false){
        p.text(r,t,c,size*l.k,center);
    };
    auto box=[&](Rect r,U c){slab(l.map(r),c);};
    auto bevel=[&](Rect r,U base,U edge,U shade,float k){
        slab(r,0x0b0d0e);
        slab({r.x+k,r.y+k,r.w-2*k,r.h-2*k},shade);
        slab({r.x+k,r.y+k,r.w-2*k,r.h-4*k},base);
        slab({r.x+k,r.y+k,r.w-2*k,k},edge);
    };
    int hover=s.highlight();
    if(!s.open){
        auto r=l.entry;
        float u=l.bk;
        bool hot=hover==Entry||s.pressed==Entry;
        bevel(r,hot?0x337a22:0xd5d7d8,hot?0x83ce53:0xffffff,hot?0x235416:0x85878b,u);
        auto c=hot?white:U(0x202526);
        for(int i=0;i<3;++i){
            float y=r.y+(6+4*i)*u;
            slab({r.x+6*u,y,12*u,u},c);
            slab({r.x+(i==1?13:8)*u,y-u,3*u,3*u},c);
        }
        p.text({r.x+19*u,r.y-u,r.w-21*u,r.h},saved?"已保存":"额外设置",c,u,true);
        p.finish();return;
    }
    p.fill({0,0,l.w,l.h},0x000000,.66f);
    box({2,3,412,410},0x0b0d0e);
    box({0,0,412,410},0x0b0d0e);
    box({1,1,410,408},0x686d70);
    box({2,2,408,406},0x25292b);
    box({2,2,408,25},0x3a4042);
    box({2,2,408,1},0x777d7e);
    box({2,27,408,1},dark);
    box({10,8,3,13},green);
    txt(l.map({19,4,56,21}),"额外设置",white,1.1f);
    if(s.magicOpen){
        box({10,34,392,316},0x303537);
        txt(l.map({22,48,370,24}),"方块实体魔法",white,1.26f);
        txt(l.map({22,80,370,20}),"FeixiangTMC / FixBlockActorMagic",green,1.06f);
        txt(l.map({22,105,370,18}),"由独立客户端插件提供。请先备份世界。",white);
        auto mode=s.magicMode;
        bool valid=magic::available(mode);
        bool on=mode==magic::Status::On;
        box({20,141,372,81},0x1a1e1f);
        std::string status=valid?(on?"下次启动时加载":"下次启动时停用"):
            mode==magic::Status::Missing?"尚未安装":"插件文件异常，未更改";
        txt(l.map({30,150,352,20}),status,valid?green:amber,1.1f);
        std::string help=valid?"仅切换插件清单文件名，完全重启游戏后生效。":
            mode==magic::Status::Missing?"从 GitHub 下载客户端包，退出游戏后解压至 mods。":
            "请检查插件目录内的 DLL 和清单，避免同时存在两份。";
        txt(l.map({30,180,352,22}),help,white,.9f);
        txt(l.map({22,239,370,22}),"独立管理，不受全开、全关、恢复默认或取消影响。",white,.9f);
        txt(l.map({22,268,370,22}),"停用前请停止装置。停用插件不会撤销世界变化。",amber,.9f);
        if(!s.magicNotice.empty())txt(l.map({22,359,370,22}),s.magicNotice,amber,.9f);
        for(int id=MagicBack;id<=MagicToggle;++id){
            if(!s.shown(id))continue;
            auto r=s.bounds(l,id);
            bool hot=id==hover;
            bevel(r,hot?0x337a22:0xd5d7d8,hot?0x83ce53:0xffffff,hot?0x235416:0x85878b,l.k);
            txt(r,id==MagicBack?"返回":id==MagicLink?"打开 GitHub":on?"下次启动停用":"下次启动启用",
                hot?white:dark,.96f,true);
        }
        p.finish();return;
    }
    auto field=l.control(Search);
    slab(field,s.editing || hover==Search?green:0x60686a);
    box({80,6,154,16},0x171b1c);
    std::string searchText=s.query;
    if(s.editing)searchText+="|";
    if(searchText.empty())searchText="搜索键名 / 拼音首字母  Ctrl+F";
    txt(l.map({84,5,145,18}),searchText,s.editing || !s.query.empty()?white:0xb8c0c1,.83f);
    if(!s.query.empty())txt(s.bounds(l,ClearSearch),"×",hover==ClearSearch?amber:white,.96f,true);
    auto enabledBtn=l.control(EnabledOnly);
    slab(enabledBtn,hover==EnabledOnly?0x51664f:s.only?0x357920:0x24282a);
    txt(enabledBtn,s.only?"✓ 只看开启":"只看开启",s.only?green:white,.88f,true);
    auto count=std::to_string(std::popcount(s.draft))+"/"+std::to_string(features.size());
    txt(l.map({307,4,74,21}),(s.dirty()?"草稿 ":"开启 ")+count,s.dirty()?amber:green,.84f,true);
    auto close=l.control(Close);
    if(hover==Close)slab(close,0xb63636);
    txt(close,"×",white,1.17f,true);
    constexpr char const* tabs[]={"特性恢复","本体修改","问题修复"};
    for(int i=TabRestore;i<=TabFix;++i){
        auto r=l.control(i);
        bool active=!s.filtered() && !s.profiles && s.page==i,hot=hover==i;
        slab(r,hot?0x51664f:active?0x365333:0x393e41);
        slab({r.x,r.y+r.h-2*l.k,r.w,2*l.k},active?green:hot?0xa1ae9d:dark);
        txt(r,tabs[i-TabRestore],active?0xb5fa92:white,.98f,true);
    }
    auto magicBtn=l.control(Magic);
    slab(magicBtn,hover==Magic?0x51664f:0x393e41);
    txt(magicBtn,"魔法开关",hover==Magic?green:amber,.98f,true);
    if(s.profiles){
        txt(l.map({11,56,390,21}),"选择配置预设，保存后生效。按 Esc 返回。",green,.94f);
        constexpr char const* labels[]={"双门刷沙","刷沙与抽奖同开","折跃门抽奖","仅杜鹃花丛","撤销这次的全部改动"};
        constexpr char const* desc[]={
            "开末地门、折跃门刷沙，关折跃门刷方块。保留其余设置。",
            "开两种刷沙和折跃门抽奖。落沙走刷沙，从背包丢方块抽奖。",
            "开折跃门刷方块，关折跃门刷沙。末地门和其余设置不变。",
            "只开普通与盛开的杜鹃花丛挤压，其余 39 项全部关闭。",
            "还原打开本面板时的 41 项选择。"
        };
        for(int i=SandProfile;i<=UndoProfile;++i){
            auto r=s.bounds(l,i);
            slab(r,i==hover?0x4a5c49:0x353b3e);
            txt({r.x+9*l.k,r.y+4*l.k,374*l.k,20*l.k},labels[i-SandProfile],i==AzaleaProfile?amber:white);
            txt({r.x+9*l.k,r.y+24*l.k,374*l.k,20*l.k},desc[i-SandProfile],0xdce3e4,.87f);
        }
    }else if(s.filtered()){
        txt(l.map({11,55,379,17}),"跨分类筛选   "+std::to_string(s.count)+" 项     点击分类或按 Esc 返回",green,.87f);
        if(!s.count)txt(l.map({10,169,392,28}),"没有匹配的开关，试试清空搜索或取消只看开启。",white,.95f,true);
    }else if(s.page!=TabRestore){
        txt(l.map({11,57,145,15}),s.page==TabGameplay?"玩法调整":"传送、战利品与树场",green,.92f);
        box({102,64,101,1},0x454c4e);
    }
    if(s.limit()){
        auto track=l.control(Scroll);
        slab(track,0x171b1c);
        float u=l.k;
        bool hot=hover==Scroll || s.grip>=0;
        Rect knob{track.x,s.barTop(l,s.top()),track.w,s.barHeight()*u};
        slab(knob,hot?0x95b38a:0x687174);
        slab({knob.x+u,knob.y+u,knob.w-2*u,knob.h-3*u},hot?0x719b63:0x51595c);
        for(int i=-1;i<=1;++i)
            slab({knob.x+2*u,knob.y+knob.h/2+3*i*u,5*u,u},hot?white:0xb5bdbf);
        for(int j=0;j<3;++j){
            box({397.f-j,59.f+j,1.f+2*j,1},s.top()?white:0x566062);
            box({397.f-j,344.f-j,1.f+2*j,1},s.top()<s.limit()?white:0x566062);
        }
    }
    for(int i=0;i<TabRestore;++i){
        if(!s.shown(i))continue;
        auto const& f=features[i];
        auto r=s.bounds(l,i);
        bool wide=!s.filtered() && s.page!=TabRestore;
        if(!s.filtered() && !wide && listRows[s.first][i].heading){
            auto& group=groups[positions[i].group];
            float h=float(listRows[s.first][i].heading);
            auto x=10.f+193*positions[i].column, y=listRows[s.first][i].y-h;
            txt(l.map({x+1,y,99,h-1}),group.label,group.caution?amber:green,.92f);
            box({x+94,y+h/2,93,1},0x454c4e);
        }
        bool active=has(s.draft,f.id),hot=i==hover;
        int stripe=s.filtered()?s.resultIndex(i)/2:wide?i:positions[i].index;
        U c=hot?0x4a5c49:(stripe%2?0x313639:0x373d40);
        slab(r,hot?U(0xc0f5a4):c);
        slab({r.x+l.k,r.y+l.k,r.w-2*l.k,r.h-2*l.k},c);
        if(has(s.baseline^s.draft,f.id))slab({r.x,r.y,2*l.k,r.h},amber);
        if(wide){
            txt({r.x+8*l.k,r.y+3*l.k,307*l.k,18*l.k},f.label,white,1.f);
            txt({r.x+8*l.k,r.y+22*l.k,320*l.k,17*l.k},f.help,0xc5d0d2,.83f);
        }else txt({r.x+6*l.k,r.y,133*l.k,r.h},f.label,white,.96f);
        txt({r.x+r.w-48*l.k,r.y,15*l.k,r.h},active?"开":"关",active?green:0xc6ced0,.84f,true);
        Rect sw{r.x+r.w-31*l.k,r.y+r.h/2-6*l.k,26*l.k,12*l.k};
        slab(sw,0x111617);
        slab({sw.x+l.k,sw.y+l.k,24*l.k,10*l.k},active?0x33831f:0x62696d);
        float knob=sw.x+(active?14:1)*l.k;
        slab({knob,sw.y+l.k,11*l.k,10*l.k},0xacb1b3);
        slab({knob,sw.y+l.k,11*l.k,8*l.k},white);
    }
    if(!s.profiles && !s.filtered() && s.page==TabGameplay){
        box({10,286,392,62},0x303537);
        txt(l.map({18,291,378,16}),"基础伤害为 6 点时",green,.92f);
        txt(l.map({18,309,378,16}),"简单 4 点     普通 6 点     困难 9 点",white,.92f);
        txt(l.map({18,327,378,16}),"按攻击来源计算，护甲、抗性和免疫仍由游戏结算。",0xc5d0d2,.84f);
    }else if(!s.profiles && !s.filtered() && s.page==TabFix){
        txt(l.map({16,332,380,17}),"五个修复可独立启用。建议先用世界副本测试树场。",0xc5d0d2,.85f);
    }
    box({10,354,392,20},0x181c1e);
    std::string hint="应用于本机主持的世界，下次进入世界时生效。";
    if(s.profiles)hint="选择预设只修改草稿。取消将放弃本次所有修改。";
    else if(s.filtered()){
        hint="下方全开、全关与恢复默认仅影响内置项目。";
        if(row(hover) && s.shown(hover))hint=features[hover].help;
    }else if(s.page==TabRestore){
        hint="滚轮上下浏览，或拖动右侧滑块。保存后重新进入世界生效。";
        if(row(hover) && visible(hover,s.page,s.first))hint=features[hover].help;
        if(hover==Scroll || s.grip>=0)hint="左列 "+std::to_string(firstRow(0,s.first)+1)+"–"+std::to_string(firstRow(0,s.first)+windowRows)+" / "+std::to_string(columnRows[0])+"    右列 "+std::to_string(firstRow(1,s.first)+1)+"–"+std::to_string(firstRow(1,s.first)+windowRows)+" / "+std::to_string(columnRows[1]);
    }
    if(s.editing || hover==Search)hint="搜索全部分类，例如 ss 刷沙、ysj 药水箭、A1 或 gateway。";
    if(hover==Magic)hint="管理 FixBlockActorMagic，或打开 GitHub 查看安装说明。";
    if(hover==EnabledOnly)hint="只看各分类中已开启的项目，关闭后会从筛选结果移除。";
    if(hover==Presets)hint="刷沙、折跃门抽奖、仅杜鹃花丛或撤销本次全部修改。";
    bool split=s.splitGate() && !s.profiles && !s.editing &&
        (hover==int(Feature::gatewaySand) || hover==int(Feature::gatewayBlocks) || hover==Save || hover==None);
    if(split)hint="折跃门两项已开启。落沙走刷沙，丢出的方块物品抽奖。";
    if(hover==AllOn)hint="打开全部 41 项，不改变独立魔法开关。";
    if(hover==AllOff)hint="关闭全部 41 项，已发生的世界变化不会回滚。";
    if(hover==Reset)hint="开启常规 11 项，关闭 30 项可选功能。";
    if(hover==Cancel||hover==Close)hint="放弃这次修改，返回开始界面。";
    if(s.error)hint="保存失败，请检查配置文件和写入权限后重试。";
    txt(l.map({16,354,382,20}),hint,s.error?0xff9b91:split?amber:0xdce3e4,.88f);
    constexpr char const* buttons[]={"全开","全关","恢复默认","预设","取消","保存并返回"};
    for(int i=AllOn;i<=Save;++i){
        auto r=l.control(i);
        bool primary=i==Save || (i==Presets && s.profiles),hot=i==hover;
        if(primary||hot)bevel(r,hot?0x428c2c:0x357920,0x87cf5e,0x204c15,l.k);
        else bevel(r,0xd2d6d7,0xf8f8f8,0x888f93,l.k);
        r.y-=l.k;
        txt(r,buttons[i-AllOn],primary||hot?white:0x171b1c,.95f,true);
    }
    p.finish();
}
}
