#include "../src/Settings.h"
#include "../src/TitleView.h"
#include "../src/Rules.h"
#include <cassert>
#include <iostream>

using namespace legacy;
using namespace legacy::title;
struct Recording {
    Config display=Config::array();
    int lines=0;
    bool finished=false;
    void fill(Rect r,unsigned c,float a){
        assert(r.w>0 && r.h>0);
        display.push_back({"rect",r.x,r.y,r.w,r.h,c,a});
    }
    void text(Rect r,std::string t,unsigned c,float scale,bool center){
        assert(!t.empty() && r.w>0 && r.h>0 && scale>0);
        ++lines;
        display.push_back({"text",r.x,r.y,r.w,r.h,c,scale,t,center});
    }
    void finish(){finished=true;}
};
static void filterStress(){
    State s;
    auto noWrite=[](Mask){assert(false);return false;};
    auto search=[&](std::string_view key){
        s.search();
        s.activate(ClearSearch,noWrite);
        for(char c:key)s.type(c);
    };
    auto layout=Layout::place(500,420);
    auto inspect=[&](Layout const& l){
        int n=0;
        for(int id=0;id<=UndoProfile;++id){
            if(!s.shown(id))continue;
            auto r=s.bounds(l,id);
            assert(r.w>0 && r.h>0 && r.y>=0 && r.x>=0 && r.y+r.h<=l.h && r.x+r.w<=l.w);
            assert(s.hit(l,r.x+r.w/2,r.y+r.h/2)==id);
            if(row(id)){
                ++n;
                assert(!s.profiles);
                if(s.only)assert(has(s.draft,features[id].id));
                assert(matches(id,s.query));
            }
        }
        if(s.filtered() && !s.profiles)assert(n==std::min(2*windowRows,s.count-2*s.offset));
    };
    s.begin(defaults);
    for(int id=0;id<TabRestore;++id){
        search(features[id].key);
        int at=s.resultIndex(id);
        assert(at>=0);
        s.reveal(id);
        assert(s.shown(id));
        auto r=s.bounds(layout,id);
        assert(s.hit(layout,r.x+r.w/2,r.y+r.h/2)==id);
        s.activate(id,noWrite);
        assert(s.draft==(defaults^bit(features[id].id)));
        s.activate(id,noWrite);
        assert(!s.dirty());
    }
    search("ss");
    assert(s.resultIndex(int(Feature::endPortalSand))>=0 && s.resultIndex(int(Feature::gatewaySand))>=0);
    search("zym");
    assert(s.resultIndex(int(Feature::gatewayBlocks))>=0 && s.resultIndex(int(Feature::gatewaySand))>=0);
    search("ysj");
    assert(s.count>=3 && s.resultIndex(int(Feature::F13))>=0);
    search("A1");assert(s.count==1 && s.results[0]==int(Feature::A1));
    s.type('\b');assert(s.query=="a");s.type('\b');assert(!s.filtered() && s.editing);
    search("z123456789012345678901234567890");
    assert(s.query.size()==22 && !s.count);
    s.step(1);s.horizontal(1);s.vertical(-1);assert(s.shown(s.focus));
    assert(s.back() && !s.filtered() && !s.back() && !s.dirty());
    s.begin(allFeatures);
    assert(s.splitGate());
    s.activate(EnabledOnly,noWrite);
    assert(s.only && s.count==TabRestore && s.limit()==(TabRestore+1)/2-windowRows);
    for(float w:{190,240,320,360,412,500,640,960,1280})
    for(float h:{120,160,180,220,254,300,360,540,720}){
        auto l=Layout::place(w,h);
        for(int top=0;top<=s.limit();++top){
            s.scrollTo(top);
            inspect(l);
            s.scrollPress(l,s.barTop(l,top)+l.k*s.barHeight()/2);
            assert(s.top()==top && s.grip>=0);
            s.drag(l,0);assert(s.top()==0);
            s.drag(l,h);assert(s.top()==s.limit());s.cancelPress();
        }
        s.activate(Presets,noWrite);inspect(l);assert(s.back());
        search("a");inspect(l);s.activate(ClearSearch,noWrite);
    }
    s.jump(true);
    // Removing the last result must keep keyboard focus inside the viewport.
    while(s.count){
        int n=s.count;
        s.activate(s.focus,noWrite);
        assert(s.count==n-1 && s.shown(s.focus));
    }
    assert(!s.draft && !s.limit());
    s.activate(Presets,noWrite);s.activate(UndoProfile,noWrite);assert(!s.dirty());
    for(int i=0;i<65536;++i){
        auto mask=(Mask(i)*0xd1342543de82ef95ULL)&allFeatures;
        s.begin(mask);
        s.activate(Presets,noWrite);s.activate(SandProfile,noWrite);
        assert(s.draft==((mask|bit(Feature::gatewaySand)|bit(Feature::endPortalSand))&~bit(Feature::gatewayBlocks)));
        assert(!s.splitGate());
        s.activate(Presets,noWrite);s.activate(UndoProfile,noWrite);
        s.activate(Presets,noWrite);s.activate(MixedProfile,noWrite);
        assert(s.splitGate() && s.draft==(mask|bit(Feature::endPortalSand)|bit(Feature::gatewaySand)|bit(Feature::gatewayBlocks)));
        s.activate(Presets,noWrite);s.activate(UndoProfile,noWrite);
        s.activate(Presets,noWrite);s.activate(DrawProfile,noWrite);
        assert(s.draft==((mask|bit(Feature::gatewayBlocks))&~bit(Feature::gatewaySand)));
        s.activate(Presets,noWrite);s.activate(AzaleaProfile,noWrite);
        assert(s.draft==(bit(Feature::azalea)|bit(Feature::floweringAzalea)));
        s.activate(Presets,noWrite);s.activate(UndoProfile,noWrite);
        assert(!s.dirty());
        s.activate(EnabledOnly,noWrite);
        assert(s.count==std::popcount(mask));
        s.jump(true);assert(s.shown(s.focus));
        s.jump(false);s.wheel(-120);s.wheel(120);
        assert(!s.top() && !s.dirty());
    }
    // Mix key navigation with edits, empty results, hidden rows and presets.
    uint32_t seed=442006;
    s.begin(defaults);
    for(int k=0;k<500000;++k){
        seed=seed*1664525+1013904223;
        int d=(seed&0x8000)?1:-1;
        switch(seed>>28){
          case 0:s.wheel(d);break;
          case 1:s.step(d);break;
          case 2:s.vertical(d);break;
          case 3:s.horizontal(d);break;
          case 4:s.jump(d>0);break;
          case 5:s.activate(EnabledOnly,noWrite);break;
          case 6:s.activate(Presets,noWrite);break;
          case 7:s.back();break;
          case 8:s.search();s.type(char('a'+(seed%26)));break;
          case 9:s.activate(TabRestore+int(seed%3),noWrite);break;
          case 10:s.activate(d>0?AllOn:AllOff,noWrite);break;
          case 11:s.activate(ClearSearch,noWrite);break;
          case 12:if(s.profiles)s.activate(SandProfile+int(seed%(UndoProfile-SandProfile+1)),noWrite);break;
          case 13:if(s.filtered() && s.count)s.activate(s.results[seed%s.count],noWrite);break;
          default:if(s.focus!=Save && s.focus!=Cancel)s.activate(s.focus,noWrite);break;
        }
        assert(s.open && (s.draft&~allFeatures)==0);
        assert(s.top()>=0 && (s.profiles || (!s.filtered() && s.page!=TabRestore) || s.top()<=s.limit()));
        assert(s.shown(s.focus));
        if(k%1000==0)inspect(layout);
    }
    s.begin(allFeatures);search("gateway");s.vertical(1);
    Recording searchPaint;draw(layout,s,searchPaint);
    std::ofstream("search-paint.json")<<searchPaint.display.dump();
    s.activate(Presets,noWrite);
    Recording presetPaint;draw(layout,s,presetPaint);
    std::ofstream("presets-paint.json")<<presetPaint.display.dump();
    assert(s.back());s.back();s.keyboard=false;s.hover=Save;
    Recording gatePaint;draw(layout,s,gatePaint);
    assert(gatePaint.display.dump().find("落沙走刷沙，丢出的方块物品抽奖")!=std::string::npos);
    std::cout<<"PASS filters: all 41 keys, 81 screen sizes, 65536 preset masks and 500000 input events.\n";
}
static void magicRegression(){
    using magic::Status;
    auto root=fs::temp_directory_path()/("legacy-magic-test-"+std::to_string(GetCurrentProcessId()));
    assert(fs::create_directory(root));
    auto dir=root/"FixBlockActorMagic";
    assert(magic::inspect(dir)==Status::Missing && !magic::toggle(dir,Status::On));
    fs::create_directory(dir);
    auto m=dir/magic::active, off=dir/magic::parked;
    Config manifest={{"type","native"},{"name","FixBlockActorMagic"},{"entry","FixBlockActorMagic.dll"},{"platform","client"},{"version","1.0.2"}};
    writeDocument(m,manifest);
    assert(magic::inspect(dir)==Status::Invalid);
    auto dll=dir/"FixBlockActorMagic.dll";
    std::ofstream(dll)<<"test fixture";
    auto check=[&](Status mode){
        State s;s.begin(defaults);
        s.draft^=bit(Feature::S1);
        s.showMagic(mode);
        assert(!s.limit() && s.shown(MagicToggle)==magic::available(mode));
        auto l=Layout::place(500,420);
        assert(s.hit(l,l.control(Save).x,l.control(Save).y)==None);
        for(int i=MagicBack;i<=MagicToggle;++i)if(s.shown(i)){
            auto r=s.bounds(l,i);
            assert(s.hit(l,r.x+r.w/2,r.y+r.h/2)==i);
            assert(s.focus==i);
            s.stepMagic(1);
        }
        assert(s.focus==MagicBack);
        Recording out;draw(l,s,out);assert(out.finished);
        if(mode==Status::On)std::ofstream("magic-paint.json")<<out.display.dump();
        s.leaveMagic();
        assert(!s.magicOpen && s.draft==(defaults^bit(Feature::S1)) && s.focus==Magic);
    };
    for(auto mode:{Status::Missing,Status::On,Status::Off,Status::Invalid})check(mode);
    for(int i=0;i<500;++i){
        assert(magic::toggle(dir,Status::On));
        assert(magic::inspect(dir)==Status::Off && !fs::exists(m));
        assert(!magic::toggle(dir,Status::On));
        assert(magic::toggle(dir,Status::Off));
        assert(readDocument(m)==manifest && !fs::exists(off));
    }
    writeDocument(off,manifest);
    assert(magic::inspect(dir)==Status::Invalid && !magic::toggle(dir,Status::On));
    assert(readDocument(m)==manifest && readDocument(off)==manifest);
    fs::remove(off);
    for(auto k:{"entry","name","platform","type"}){
        auto invalid=manifest;invalid[k]="different";writeDocument(m,invalid);
        assert(!magic::toggle(dir,Status::On) && readDocument(m)==invalid);
    }
    std::ofstream(m)<<"{";
    assert(magic::inspect(dir)==Status::Invalid);
    fs::remove(dll);fs::remove(m);fs::remove(dir);fs::remove(root);
    std::cout<<"PASS external magic switch: 1000 transitions, stale state, conflicts, missing and invalid installations.\n";
}
int main(){
    magicRegression();
    filterStress();
    assert(foreground("start_screen","start_screen",false));
    assert(foreground("start.start_screen","",false));
    assert(!foreground("start_screen","settings_screen",false));
    assert(!foreground("start_screen","start_screen",true));
    assert(!foreground("hud_screen","hud_screen",false));
    assert(Layout::place(10,0).hit(false,0,0)==None);
    assert(std::popcount(defaults)==11 && (defaults&special)==0);
    auto readDefault=decode(readDocument("../config.example.json"));
    assert(readDefault==defaults);
    assert(decode(readDocument("../all-on.json"))==allFeatures);
    assert(decode(readDocument("../azalea-only.json"))==(bit(Feature::azalea)|bit(Feature::floweringAzalea)));
    unsigned grids=0;
    for(float w:{190,240,320,360,412,500,640,960,1280})
    for(float h:{120,160,180,220,254,300,360,540,720}){
        auto l=Layout::place(w,h);
        for(int page=TabRestore;page<=TabFix;++page){
            int last=page==TabRestore?maxScroll:0;
            for(int first=0;first<=last;++first){
                int items=0;
                for(int i=0;i<End;++i){
                    if(!visible(i,page,first))continue;
                    auto a=l.control(i,first);
                    assert(a.x>=0 && a.y>=0 && a.w>0 && a.h>0 && a.x+a.w<=w && a.y+a.h<=h);
                    assert(l.hit(i!=Entry,a.x+a.w/2,a.y+a.h/2,page,first)==i);
                    if(row(i)){
                        ++items;
                        assert(a.y>=l.map({0,56,0,0}).y-.001f);
                        assert(a.y+a.h<=l.map({0,352,0,0}).y+.001f);
                    }
                    for(int j=0;j<i;++j){
                        if(i==Entry || j==Entry || !visible(j,page,first))continue;
                        auto b=l.control(j,first);
                        assert(a.x+a.w<=b.x+.001f || b.x+b.w<=a.x+.001f ||
                               a.y+a.h<=b.y+.001f || b.y+b.h<=a.y+.001f);
                    }
                }
                assert(items==(page==TabRestore?2*windowRows:page==TabFix?5:4));
                if(page==TabRestore){
                    State model;model.begin(defaults);model.scrollTo(first);
                    auto bar=l.control(Scroll);
                    auto mid=l.thumbTop(first)+l.k*Layout::thumb/2;
                    model.scrollPress(l,mid);
                    assert(model.first==first && model.grip>=0);
                    model.drag(l,bar.y+bar.h+100);
                    assert(model.first==maxScroll);
                    model.drag(l,bar.y-100);
                    assert(model.first==0);
                    model.cancelPress();
                    model.scrollPress(l,bar.y+bar.h-2*l.k);
                    assert(model.first==1);
                    model.scrollPress(l,bar.y+2*l.k);
                    assert(model.first==0 && model.draft==defaults);
                    for(int col:{0,1}){
                        int lastGroup=-1;
                        float end=0;
                        for(int k=0;k<windowRows;++k){
                            int id=slot(col,k+firstRow(col,first));
                            auto item=listRows[first][id];
                            auto group=positions[id].group;
                            assert(bool(item.heading)==(group!=lastGroup));
                            assert(item.y-item.heading>=end);
                            lastGroup=group;end=item.y+18;
                        }
                        assert(end==347);
                    }
                }
            }
        }
        ++grids;
    }
    auto path=fs::path("title-test-settings.json");
    if(fs::exists(path))fs::remove(path);
    loadFeatures(path);
    assert(activeFeatures.load()==defaults);
    auto old=readDocument(path);
    for(int i=13;i<TabRestore;++i)old.erase(features[i].key);
    old["custom"]=42;
    // Retired JSON keys are inert and must survive a downgrade.
    old["magicBedrock"]=true;old["pistonRecovery"]=true;
    writeDocument(path,old);
    assert(upgradeFeatures(path));
    auto upgraded=readDocument(path);
    assert(upgraded.size()==features.size()+4 && upgraded["custom"]==42 && decode(upgraded)==defaults);
    for(int i=13;i<TabRestore;++i)assert(upgraded.at(features[i].key)==false);
    for(int i=0;i<Close;i++){
        assert(placeOf(order[i])==i);
    }
    auto j=readDocument(path);
    j["diagnostics"]=true;j["other"]={{"keep",43}};
    writeDocument(path,j);
    loadFeatures(path);
    auto write=[&](Mask m){saveFeatures(path,m);return true;};
    State s;
    assert(!s.press(None) && s.release(Entry)==None);
    assert(s.press(Entry) && s.release(None)==None && s.release(Entry)==None);
    assert(s.press(Entry) && s.release(Entry)==Entry);
    s.begin(defaults);
    assert(s.press(0) && s.release(1)==None && s.draft==defaults);
    assert(s.press(None) && s.release(0)==None);
    assert(s.press(1) && s.release(1)==1 && s.release(1)==None);
    assert(s.press(Save));s.dismiss();
    assert(!s.open && s.release(Save)==None);
    for(int i=0;i<TabRestore;++i){
        auto original=activeFeatures.load();
        s.begin(original);
        s.activate(pageOf(i),write);s.reveal(i);
        s.activate(i,write);
        assert(s.draft==((original&allFeatures)^bit(features[i].id)));
        assert(s.dirty() && activeFeatures.load()==original);
        s.activate(Save,write);
        assert(!s.open);
        auto after=original^bit(features[i].id);
        assert(activeFeatures.load()==after);
        activeFeatures.store(0);
        loadFeatures(path);
        assert(activeFeatures.load()==after && readDocument(path).at("other").at("keep")==43);
    }
    auto keep=activeFeatures.load();
    s.begin(keep);s.activate(Reset,write);s.activate(Cancel,write);
    assert(activeFeatures.load()==keep && decode(readDocument(path))==keep);
    for(auto id:{AllOff,AllOn,Reset}){
        s.begin(activeFeatures.load());s.activate(id,write);s.activate(Save,write);
        auto expected=id==AllOff?0u:id==AllOn?allFeatures:defaults;
        assert(activeFeatures.load()==(expected|bit(Feature::diagnostics)));
    }
    s.begin(activeFeatures.load());s.activate(AllOn,write);
    s.activate(Save,[](Mask){return false;});
    assert(s.open && s.error && s.dirty());
    s.activate(Close,write);assert(!s.open);
    s.begin(defaults);
    s.step(-1);assert(s.focus==Save);
    s.step(1);s.horizontal(1);assert(s.focus==7);s.horizontal(-1);assert(s.focus==0);
    for(unsigned iMask=0;iMask<(1u<<21);++iMask){
        Mask mask=(Mask(iMask)*0x9e3779b97f4a7c15ULL)&allFeatures;
        s.begin(mask);
        for(int i=0;i<TabRestore;++i){
            s.activate(pageOf(i),write);s.reveal(i);s.activate(i,write);assert(s.draft==(mask^bit(features[i].id)));
            s.activate(i,write);assert(!s.dirty());
        }
    }
    s.begin(defaults);
    s.activate(TabGameplay,write);
    s.activate(int(Feature::instantDeath),write);
    s.activate(TabFix,write);
    s.activate(int(Feature::endPortalLava),write);
    s.activate(TabRestore,write);
    s.activate(int(Feature::hostileScaling),write); // A hidden row cannot be toggled.
    assert(s.draft==(defaults|bit(Feature::instantDeath)|bit(Feature::endPortalLava)));
    s.activate(Cancel,write);
    for(int page=TabRestore;page<=TabFix;page++){
        s.begin(defaults);s.activate(page,write);
        int current=s.focus,visits=0;
        do{s.step(1);assert(visible(s.focus,page,s.first));++visits;}while(s.focus!=current && visits<=Close);
        assert(visits==(page==TabRestore?44:page==TabFix?17:16));
    }
    // Scrolling must not move the user's edits or leave an invisible target armed.
    s.begin(defaults);
    auto never=[](Mask){assert(false);return false;};
    s.press(slot(0,0));s.wheel(-120);
    assert(s.first==1 && s.release(slot(0,0))==None && s.release(slot(0,1))==None);
    assert(visible(s.focus,s.page,s.first));
    s.activate(slot(0,0),never);
    assert(!s.dirty());
    for(int k=0;k<10;++k)s.wheel(-1);
    assert(s.first==maxScroll && !s.dirty());
    s.wheel(0);assert(s.first==maxScroll);
    auto tail=slot(1,columnRows[1]-1);
    s.activate(tail,never);
    auto changed=defaults^bit(features[tail].id);
    assert(s.draft==changed);
    s.activate(TabFix,never);s.wheel(120);s.jump(false);
    assert(s.first==maxScroll && s.draft==changed);
    s.activate(TabRestore,never);
    assert(visible(tail,s.page,s.first));
    for(int k=0;k<=maxScroll;++k)s.wheel(1);
    assert(s.first==0 && s.draft==changed);
    s.jump(true);assert(s.first==maxScroll && s.focus==slot(0,columnRows[0]-1));
    s.horizontal(1);assert(s.focus==tail);
    for(int k=columnRows[1]-1;k>0;--k){
        s.vertical(-1);
        assert(s.focus==slot(1,k-1) && visible(s.focus,s.page,s.first));
    }
    assert(!s.first);
    s.jump(false);s.horizontal(-1);
    for(int k=1;k<columnRows[0];++k){
        s.vertical(1);
        assert(s.focus==slot(0,k) && visible(s.focus,s.page,s.first));
    }
    s.vertical(1);assert(s.focus==AllOn);
    s.vertical(-1);assert(s.focus==slot(0,columnRows[0]-1));
    s.jump(false);s.vertical(-1);assert(s.focus==TabRestore);
    s.vertical(1);assert(s.focus==slot(0,0));
    for(int tab:{TabGameplay,TabFix}){
        s.activate(tab,never);
        s.vertical(1);assert(row(s.focus) && pageOf(s.focus)==tab);
        s.vertical(-1);assert(s.focus==tab);
        s.vertical(-1);assert(s.focus==Save);
        s.vertical(-1);assert(row(s.focus) && pageOf(s.focus)==tab);
        s.vertical(1);assert(s.focus==AllOn);
    }
    s.activate(Cancel,never);
    s.wheel(-1);assert(!s.open && s.first==0);
    auto l=Layout::place(500,420);
    s.begin(defaults);
    std::array<int,TabRestore> drawn{};
    for(int offset=0;offset<=maxScroll;++offset){
        s.scrollTo(offset);
        Recording preview;
        draw(l,s,preview);
        assert(preview.finished && preview.lines>=55);
        for(auto const& cmd:preview.display)if(cmd[0]=="text"){
            auto label=cmd[7].get<std::string>();
            assert(label!="特性恢复 1" && label!="特性恢复 2");
            for(int i=0;i<TabRestore;++i)if(label==features[i].label){
                assert(visible(i,TabRestore,offset));
                ++drawn[i];
            }
        }
        if(!offset || offset==maxScroll)
            std::ofstream(offset?"more-paint.json":"title-paint.json")<<preview.display.dump();
    }
    for(int i=0;i<TabRestore;++i)assert((drawn[i]>0)==(pageOf(i)==TabRestore));
    for(int page=TabGameplay;page<=TabFix;page++){
        s.activate(page,write);
        Recording more;
        draw(l,s,more);
        assert(more.finished && more.lines>=16);
        std::ofstream(page==TabGameplay?"gameplay-paint.json":"fixes-paint.json")<<more.display.dump();
    }
    s.dismiss();
    Recording collapsed;
    draw(l,s,collapsed);assert(collapsed.finished && collapsed.lines==1);
    std::ofstream("entry-paint.json")<<collapsed.display.dump();
    // A second editor turns S1 off while the local draft switches D7 off.
    s.begin(defaults);
    s.activate(static_cast<int>(Feature::D7),write);
    auto other=readDocument(path);
    other["S1"]=false;
    writeDocument(path,other);
    s.activate(Save,[&](Mask m){saveFeatures(path,m,m^s.baseline);return true;});
    auto merged=(defaults&~bit(Feature::S1)&~bit(Feature::D7))|bit(Feature::diagnostics);
    assert(activeFeatures.load()==merged && decode(readDocument(path))==merged);
    assert(readDocument(path).at("other").at("keep")==43);
    auto retained=readDocument(path);
    assert(retained.at("magicBedrock")==true && retained.at("pistonRecovery")==true);
    auto safe=activeFeatures.load();
    {std::ofstream t(path);t<<"{";}
    try{saveFeatures(path,0);assert(false);}catch(...){}
    assert(activeFeatures.load()==safe && fs::file_size(path)==1);
    fs::remove(path);
    std::cout<<"PASS title menu: "<<grids<<" layouts, 7 scroll positions, wheel, drag, 2097152 masks, 41 save/reload cycles, keyboard, cancel, defaults and write errors.\n";
}
