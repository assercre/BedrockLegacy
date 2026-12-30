#pragma once
#include "Settings.h"
#include "TitleView.h"
#include <ll/api/event/render/UIRenderEvent.h>
#include <ll/api/event/input/KeyInputEvent.h>
#include <ll/api/event/input/MouseInputEvent.h>
#include <mc/client/game/IClientInstance.h>
#include <mc/client/gui/GuiData.h>
#include <mc/client/gui/TextMeasureData.h>
#include <mc/client/gui/CaretMeasureData.h>
#include <mc/deps/input/RectangleArea.h>
#include <mc/deps/input/MouseAction.h>
#include <mc/deps/core/math/Color.h>
#include <mc/deps/core/string/HashedString.h>
#include <glm/vec2.hpp>
#include <shellapi.h>
#pragma comment(lib,"shell32.lib")
#include <bitset>
#include <chrono>
#include <mutex>

namespace legacy::title {
struct GamePaint {
    MinecraftUIRenderContext& ui;
    void fill(Rect r,unsigned color,float alpha){
        ui.fillRectangle({r.x,r.x+r.w,r.y,r.y+r.h},mce::Color(color),alpha);
    }
    void text(Rect r,std::string value,unsigned color,float scale,bool center){
        auto align=center?ui::TextAlignment::Center:ui::TextAlignment::Left;
        TextMeasureData style{scale,0.f,false,false,true,align};
        CaretMeasureData caret{-1,false};
        float y=r.y+(r.h-9*scale)*.5f;
        RectangleArea area{r.x,r.x+r.w,y,y+14*scale};
        ui.drawDebugText(area,std::move(value),mce::Color(color),1.f,align,style,caret);
    }
    void finish(){
        ui.flushImages(mce::Color{1.f,1.f,1.f,1.f},1.f,HashedString{"ui_fillColor"});
        ui.flushText(0.f,std::nullopt);
    }
};
class Menu {
    using Clock=std::chrono::steady_clock;
    using Time=Clock::time_point;
    using Millis=std::chrono::milliseconds;
    std::mutex guard;
    State state;
    Layout layout;
    float scale=0,px=0,py=0;
    Time until{},savedUntil{},pollAt{};
    fs::file_time_type timestamp{};
    std::bitset<256> captured;
    bool held=false,known=false;
    ll::event::ListenerPtr render,input,keys;

    // Coordinates for the event stream are physical pixels. Keep the visible
    // pointer current while cancelled modal events are withheld from the game.
    bool cursor(float& x,float& y)const{
        auto win=GetForegroundWindow();
        DWORD pid=0;
        CURSORINFO info{sizeof(CURSORINFO)};
        RECT area{};
        if(!win || !GetWindowThreadProcessId(win,&pid) || pid!=GetCurrentProcessId() ||
           !GetCursorInfo(&info) || !(info.flags&CURSOR_SHOWING) ||
           !GetClientRect(win,&area) || area.right<=0 || area.bottom<=0)return false;
        auto point=info.ptScreenPos;
        if(!ScreenToClient(win,&point))return false;
        x=layout.w*point.x/area.right;
        y=layout.h*point.y/area.bottom;
        return true;
    }
    void leave(){
        bool wasTitle=until!=Time{};
        until={};scale=0;known=false;savedUntil={};
        state.dismiss();
        if(wasTitle)sync(Clock::now(),true);
        pollAt={};
    }
    void sync(Time now,bool force=false){
        if(state.open || (!force && now<pollAt))return;
        pollAt=now+Millis(750);
        std::error_code ec;
        auto time=fs::last_write_time(settingsFile,ec);
        if(ec || (!force && time==timestamp))return;
        try{
            loadFeatures(settingsFile);
            timestamp=time;
        }catch(...){ /* Keep the last good selection during an external write. */ }
    }
    void activate(int id){
        if(state.open && (id==Magic || state.magicOpen)){
            auto dir=ll::mod::getModsRoot()/"FixBlockActorMagic";
            if(!state.magicOpen)state.showMagic(magic::inspect(dir));
            else if(id==MagicBack)state.leaveMagic();
            else if(id==MagicLink){
                if(reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr,L"open",magic::project,nullptr,nullptr,SW_SHOWNORMAL))<=32)
                    state.magicNotice="浏览器打开失败，请查阅安装包中的 GUIDE.md。";
            }else if(id==MagicToggle && state.shown(id)){
                bool ok=magic::toggle(dir,state.magicMode);
                state.showMagic(magic::inspect(dir));
                state.magicNotice=ok?"已保存。完全重启游戏后生效。":"切换失败，请检查插件文件和目录权限。";
            }
            return;
        }
        if(id==Entry && !state.open){
            sync(Clock::now(),true);
            state.begin(activeFeatures.load());
            return;
        }
        state.activate(id,[this](Mask draft){
            try{
                saveFeatures(settingsFile,draft,draft^state.baseline);
                savedUntil=Clock::now()+Millis(1000);
                return true;
            }catch(...){return false;}
        });
    }
    void mouse(ll::event::MouseInputEvent& e){
        auto id=e.actionButtonId();
        bool left=id==MouseAction::ActionLeft;
        bool release=left && e.buttonData()==MouseAction::DataUp;
        std::lock_guard lock(guard);
        if(release && held){e.cancel();held=false;}
        else if(e.isCancelled())return;
        if(Clock::now()>until || scale<=0){
            state.cancelPress();return;
        }
        float x=e.x()*scale,y=e.y()*scale;
        bool moving=id==MouseAction::ActionMove || id==MouseAction::ActionMoveRelative;
        if(id==MouseAction::ActionMoveRelative){x=px+e.dx()*scale;y=py+e.dy()*scale;}
        if(!moving)cursor(x,y);
        if(state.open && id==MouseAction::ActionWheel){
            e.cancel();
            if(state.limit() && layout.map({0,0,Layout::width,Layout::height}).hit(x,y)){
                // Bedrock delivers signed wheel data. A notch moves one item on each side.
                state.wheel(e.buttonData());
                state.hover=state.hit(layout,x,y);
            }
            return;
        }
        if(state.open && state.grip>=0 && (moving || release)){
            e.cancel();
            state.drag(layout,y);
            if(release)state.cancelPress();
            px=x;py=y;known=true;
            state.mouseAt(state.hit(layout,x,y));
            return;
        }
        int hit=state.hit(layout,x,y);
        if(moving || left){
            known=true;px=x;py=y;
            if(left || e.dx()!=0 || e.dy()!=0)state.mouseAt(hit);
            else state.hover=hit;
        }
        if(state.open)e.cancel();
        if(!left)return;
        if(release){
            if(state.release(hit)!=None){e.cancel();activate(hit);}
        }else if(hit==Scroll){
            state.scrollPress(layout,y);
            held=true;
        }else if(state.press(hit)){
            e.cancel();held=true;
        }
    }
    void key(ll::event::KeyInputEvent& e){
        int code=e.keyCode();
        if(code<0 || code>=256)return;
        std::lock_guard lock(guard);
        if(!e.isDown()){
            if(captured[code]){e.cancel();captured.reset(code);}
            return;
        }
        if(e.isCancelled() || Clock::now()>until || (!state.open && code!=VK_F7))return;
        if(code==VK_F11 || code==VK_F4 || code==VK_SHIFT || code==VK_MENU || code==VK_CONTROL)return;
        e.cancel();
        if(captured[code])return;
        captured.set(code);
        if(!state.open){activate(Entry);state.keyboard=true;return;}
        state.cancelPress();
        if(state.magicOpen){
            if(code==VK_ESCAPE || code==VK_F7)activate(MagicBack);
            else if(code==VK_RETURN || code==VK_SPACE)activate(state.focus);
            else if(code==VK_TAB || code==VK_RIGHT || code==VK_LEFT)
                state.stepMagic(code==VK_LEFT || (code==VK_TAB && GetAsyncKeyState(VK_SHIFT)<0)?-1:1);
            return;
        }
        bool ctrl=(GetAsyncKeyState(VK_CONTROL)&0x8000)!=0;
        if(ctrl && code=='F'){state.search();return;}
        if(ctrl && code=='S'){activate(Save);return;}
        if(state.editing && !ctrl){
            if((code>='A' && code<='Z') || (code>='0' && code<='9')){state.type(char(code));return;}
            if(code>=VK_NUMPAD0 && code<=VK_NUMPAD9){state.type(char('0'+code-VK_NUMPAD0));return;}
            if(code==VK_BACK){state.type('\b');return;}
            if(code==VK_RETURN){state.vertical(1);return;}
        }
        switch(code){
          case VK_ESCAPE: if(!state.back())activate(Cancel); break;
          case VK_F7: activate(Cancel); break;
          case VK_TAB: state.step((GetAsyncKeyState(VK_SHIFT)&0x8000)?-1:1);break;
          case VK_UP:state.vertical(-1);break;
          case VK_DOWN:state.vertical(1);break;
          case VK_PRIOR:case VK_HOME:state.jump(false);break;
          case VK_NEXT:case VK_END:state.jump(true);break;
          case VK_LEFT:state.horizontal(-1);break;
          case VK_RIGHT:state.horizontal(1);break;
          case VK_RETURN:case VK_SPACE:activate(state.focus);break;
        }
    }
    void paint(ll::event::AfterUIRenderEvent& ev){
        auto& screen=ev.screenView();
        auto name=screen.getScreenName();
        if(!isTitle(name)){
            // Other layers (e.g. the toast overlay) may also be drawn on the title.
            // Only clear the modal when the active screen actually changes.
            std::lock_guard lock(guard);
            if(until!=Time{}){
                auto top=ev.uiRenderContext().mClient.getScreenName();
                if(!top.empty() && !isTitle(top))leave();
            }
            return;
        }
        auto& ui=ev.uiRenderContext();
        auto& client=ui.mClient;
        auto top=client.getScreenName();
        auto gui=client.getGuiData();
        glm::vec2 size=screen.mSize, pos=screen.mPointerLocationPrevious;
        auto next=Layout::place(size.x,size.y);
        State copy;
        bool saved=false;
        {
            std::lock_guard lock(guard);
            if(!next.k || !foreground(name,top,screen.mIsExiting || screen.mIsTerminating)){
                leave();return;
            }
            auto now=Clock::now();
            sync(now,until==Time{});
            if(layout.w!=next.w || layout.h!=next.h){state.cancelPress();known=false;}
            layout=next;scale=gui->mInvGuiScale;
            until=now+Millis(350);
            float x=pos.x,y=pos.y;
            if(!cursor(x,y) && known && state.open){x=px;y=py;}
            if(!known || std::abs(x-px)>.25f || std::abs(y-py)>.25f){
                if(known)state.keyboard=false;
                px=x;py=y;known=true;
            }
            if(state.grip>=0)state.drag(layout,y);
            state.hover=state.hit(layout,x,y);
            saved=now<savedUntil;copy=state;
        }
        GamePaint output{ui};
        draw(next,copy,output,saved);
    }
public:
    bool start(){
        using namespace ll::event;
        auto& bus=EventBus::getInstance();
        render=bus.emplaceListener<AfterUIRenderEvent>([this](auto& e){
            try{paint(e);}catch(...){std::lock_guard lock(guard);leave();}
        },EventPriority::Low);
        input=bus.emplaceListener<MouseInputEvent>([this](auto& e){mouse(e);},EventPriority::Highest);
        keys=bus.emplaceListener<KeyInputEvent>([this](auto& e){key(e);},EventPriority::Highest);
        return render && input && keys;
    }
    void stop(){
        for(auto* listener:{&render,&input,&keys})if(*listener){
            ll::event::EventBus::getInstance().removeListener(*listener);
            listener->reset();
        }
        std::lock_guard lock(guard);
        leave();held=false;captured.reset();state.dismiss();
    }
};
}
