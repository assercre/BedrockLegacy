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
int main(){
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
                assert(items==(page==TabRestore?2*windowRows:page==TabFix?5:2));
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
                            assert(item.heading==(group!=lastGroup));
                            assert(item.y-(item.heading?16:0)>=end);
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
    writeDocument(path,old);
    assert(upgradeFeatures(path));
    auto upgraded=readDocument(path);
    assert(upgraded.size()==features.size()+2 && upgraded["custom"]==42 && decode(upgraded)==defaults);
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
    s.activate(17,write);
    s.activate(TabFix,write);
    s.activate(19,write);
    s.activate(TabRestore,write);
    s.activate(18,write); // A hidden row cannot be toggled.
    assert(s.draft==(defaults|bit(Feature::instantDeath)|bit(Feature::endPortalLava)));
    s.activate(Cancel,write);
    for(int page=TabRestore;page<=TabFix;page++){
        s.begin(defaults);s.activate(page,write);
        int current=s.focus,visits=0;
        do{s.step(1);assert(visible(s.focus,page,s.first));++visits;}while(s.focus!=current && visits<=Close);
        assert(visits==(page==TabRestore?45:page==TabFix?13:10));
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
    auto tail=slot(1,perColumn-1);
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
    for(int k=perColumn-1;k>0;--k){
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
    auto safe=activeFeatures.load();
    {std::ofstream t(path);t<<"{";}
    try{saveFeatures(path,0);assert(false);}catch(...){}
    assert(activeFeatures.load()==safe && fs::file_size(path)==1);
    fs::remove(path);
    std::cout<<"PASS title menu: "<<grids<<" layouts, 8 scroll positions, wheel, drag, 2097152 masks, 44 save/reload cycles, keyboard, cancel, defaults and write errors.\n";
}
