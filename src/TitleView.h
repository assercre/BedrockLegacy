#pragma once
#include "Features.h"
#include <algorithm>
#include <bit>
#include <cmath>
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
    None=-1, First=0, TabRestore=39, TabMore, TabGameplay, TabFix, AllOn, AllOff, Reset, Cancel, Save, Close, Entry, End
};
constexpr bool row(int id){return id>=First && id<TabRestore;}
static_assert(TabRestore==features.size());
constexpr int pageOf(int id){
    if(id>=30)return TabMore;
    if(id<17 || (id>=21 && id<=26))return TabRestore;
    if(id>=static_cast<int>(Feature::endPortalLava))return TabFix;
    return TabGameplay;
}
constexpr bool visible(int id,int page){return !row(id)||pageOf(id)==page;}
constexpr Mask special=allFeatures & ~(bit(Feature::magicBedrock)-1);
constexpr int order[]={0,1,2,3,4,5,6,11,12,7,8,9,10,13,14,15,16,21,22,23,24,25,26,17,18,19,20,27,28,29,30,31,32,33,34,35,36,37,38,TabRestore,TabMore,TabGameplay,TabFix,AllOn,AllOff,Reset,Cancel,Save};
static_assert(std::size(order)==Close);
constexpr int placeOf(int id){
    for(int i=0;i<Close;++i)if(order[i]==id)return i;
    return 0;
}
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
    Rect control(int id)const{
        if(id>=TabRestore && id<=TabFix)return map({10.f+99.f*(id-TabRestore),32,95,20});
        if(row(id)){
            if(id>=21 && id<=26)return map({id<24?10.f:209.f,292.f+19*((id-21)%3),193,18});
            if(id>=30)return map({10.f,74.f+31*(id-30),392,30});
            if(id>=17){
                int index=id>=27?id-25:id>=19?id-19:id-17;
                return map({10.f,76.f+52*index,392,46});
            }
            int ix=placeOf(id), n=ix%9;
            float y=n<4?44.f+19*n:137.f+19*(n-4);
            if(ix<9 && n>=7)y+=17;
            return map({ix<9?10.f:209.f,y+26,193,18});
        }
        switch(id){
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
    int hit(bool open,float x,float y,int page=TabRestore)const{
        if(k==0)return None;
        if(!open)return entry.hit(x,y)?Entry:None;
        for(int i=0;i<Entry;++i)if(visible(i,page) && control(i).hit(x,y))return i;
        return None;
    }
};
struct State {
    bool open=false,error=false;
    Mask draft{},baseline{};
    int focus=None,hover=None,pressed=None,page=TabRestore;
    bool keyboard=false;
    void begin(Mask m){
        *this=State{};
        baseline=draft=m&allFeatures;
        open=true;focus=0;
    }
    void dismiss(){*this=State{};}
    bool dirty()const{return draft!=baseline;}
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
    void step(int d){
        keyboard=true;
        do{focus=order[(placeOf(focus)+d+Close)%Close];}while(!visible(focus,page));
    }
    void horizontal(int d){
        keyboard=true;
        if(focus>=TabRestore && focus<=TabFix)focus=TabRestore+(focus-TabRestore+d+4)%4;
        else if(focus>=21 && focus<=26)focus+=focus<24?3:-3;
        else if(row(focus) && page==TabRestore){int i=placeOf(focus);focus=order[i<9?std::min(i+9,16):i-9];}
        else if(row(focus))focus=page;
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
        if(id>=TabRestore && id<=TabFix){
            page=id;focus=id;hover=None;pressed=None;return;
        }
        if(row(id)){
            if(!visible(id,page))return;
            draft^=bit(features[id].id);
        }
        else if(id==Reset)draft=defaults;
        else if(id==AllOn)draft=allFeatures;
        else if(id==AllOff)draft=0;
        else return;
        focus=id;error=false;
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
    txt(l.map({19,4,83,21}),"额外设置",white,1.15f);
    txt(l.map({90,5,145,19}),"基岩版生电",0xc4cccf,.9f);
    auto count=std::to_string(std::popcount(s.draft))+" / 39";
    txt(l.map({264,4,114,21}),(s.dirty()?"未保存   ":"已开启   ")+count,s.dirty()?amber:green,.9f,true);
    auto close=l.control(Close);
    if(hover==Close)slab(close,0xb63636);
    txt(close,"×",white,1.17f,true);
    constexpr char const* tabs[]={"特性恢复 1","特性恢复 2","本体修改","问题修复"};
    for(int i=TabRestore;i<=TabFix;++i){
        auto r=l.control(i);
        bool active=s.page==i,hot=hover==i;
        slab(r,hot?0x51664f:active?0x365333:0x393e41);
        slab({r.x,r.y+r.h-2*l.k,r.w,2*l.k},active?green:hot?0xa1ae9d:dark);
        txt(r,tabs[i-TabRestore],active?0xb5fa92:white,.98f,true);
    }
    auto section=[&](float x,float y,char const* title,U col){
        y+=26;
        txt(l.map({x+1,y,145,15}),title,col,.92f);
        box({x+92,y+7,101,1},0x454c4e);
    };
    if(s.page==TabRestore){
    section(10,29,"刷怪与挤压",green);
    section(209,29,"交易与生电",green);
    section(10,121,"药箭与袭击",green);
    section(10,195,"特殊装置",amber);
    section(209,121,"移动空气与容器",amber);
    section(10,250,"下界传送门",amber);
    section(209,250,"折跃门与凋灵",amber);
    }else section(10,31,s.page==TabMore?"袭击、刷怪与生电":s.page==TabGameplay?"玩法调整":"传送、战利品与树场",green);
    for(int i=0;i<TabRestore;++i){
        if(!visible(i,s.page))continue;
        auto const& f=features[i];
        auto r=l.control(i);
        bool active=has(s.draft,f.id),hot=i==hover;
        U c=hot?0x4a5c49:((placeOf(i)%9)%2?0x313639:0x373d40);
        slab(r,hot?U(0xc0f5a4):c);
        slab({r.x+l.k,r.y+l.k,r.w-2*l.k,r.h-2*l.k},c);
        if(has(s.baseline^s.draft,f.id))slab({r.x,r.y,2*l.k,r.h},amber);
        bool wide=s.page!=TabRestore;
        if(s.page==TabMore){
            txt({r.x+8*l.k,r.y+l.k,320*l.k,14*l.k},f.label,white,.94f);
            txt({r.x+8*l.k,r.y+14*l.k,326*l.k,14*l.k},f.help,0xc5d0d2,.81f);
        }else if(wide){
            txt({r.x+8*l.k,r.y+3*l.k,307*l.k,18*l.k},f.label,white,1.f);
            txt({r.x+8*l.k,r.y+22*l.k,320*l.k,17*l.k},f.help,0xc5d0d2,.83f);
        }else txt({r.x+6*l.k,r.y,139*l.k,r.h},f.label,white,.96f);
        txt({r.x+r.w-48*l.k,r.y,15*l.k,r.h},active?"开":"关",active?green:0xc6ced0,.84f,true);
        Rect sw{r.x+r.w-31*l.k,r.y+r.h/2-6*l.k,26*l.k,12*l.k};
        slab(sw,0x111617);
        slab({sw.x+l.k,sw.y+l.k,24*l.k,10*l.k},active?0x33831f:0x62696d);
        float knob=sw.x+(active?14:1)*l.k;
        slab({knob,sw.y+l.k,11*l.k,10*l.k},0xacb1b3);
        slab({knob,sw.y+l.k,11*l.k,8*l.k},white);
    }
    if(s.page==TabRestore){
        txt(l.map({212,241,187,16}),"特殊装置与移动空气默认关闭",amber,.81f);
        txt(l.map({212,257,187,16}),"开启前请先备份世界",amber,.81f);
    }else if(s.page==TabGameplay){
        box({10,185,392,83},0x303537);
        txt(l.map({18,191,378,16}),"基础伤害为 6 点时",green,.92f);
        txt(l.map({18,209,378,16}),"简单 4 点     普通 6 点     困难 9 点",white,.92f);
        txt(l.map({18,227,378,16}),"按攻击来源计算，护甲、抗性和免疫仍由游戏结算。",0xc5d0d2,.84f);
        txt(l.map({18,245,378,16}),"尸体清除不影响玩家、末影龙和凋灵的死亡流程。",0xc5d0d2,.84f);
    }else if(s.page==TabFix){
        txt(l.map({16,332,380,17}),"五个修复可独立启用。建议先用世界副本测试树场。",0xc5d0d2,.85f);
    }
    box({10,354,392,20},0x181c1e);
    std::string hint="应用于本机主持的世界，下次进入世界时生效。";
    if(row(hover) && s.page==TabRestore)hint=features[hover].help;
    if(hover==AllOn)hint="打开全部 39 项，含无限方块与破基岩。";
    if(hover==AllOff)hint="关闭全部 39 项，已发生的世界变化不会回滚。";
    if(hover==Reset)hint="开启常规 11 项，关闭 28 项可选功能。";
    if(hover==Cancel||hover==Close)hint="放弃这次修改，返回开始界面。";
    if(s.error)hint="保存失败，请检查配置文件和写入权限后重试。";
    txt(l.map({16,354,382,20}),hint,s.error?0xff9b91:0xdce3e4,.88f);
    constexpr char const* buttons[]={"全开","全关","恢复默认","取消","保存并返回"};
    for(int i=AllOn;i<=Save;++i){
        auto r=l.control(i);
        bool primary=i==Save,hot=i==hover;
        if(primary||hot)bevel(r,hot?0x428c2c:0x357920,0x87cf5e,0x204c15,l.k);
        else bevel(r,0xd2d6d7,0xf8f8f8,0x888f93,l.k);
        r.y-=l.k;
        txt(r,buttons[i-AllOn],primary||hot?white:0x171b1c,.95f,true);
    }
    p.finish();
}
}
