#pragma once
#ifdef _WIN32
#include <windows.h>
#endif
#include "layout_ui.hpp"

namespace tc {
// Relative input moves only the HUD cursor. Keep it where the player left it
// across task switches, starting at the display center on first use.
inline void movePointerPixels(Client& c,Vec2 delta) {
    const auto w=c.camera.width,h=c.camera.height;
    auto p=c.cursor;
    if(p.x<0 || p.y<0 || p.x>=w || p.y>=h) p={w*.5f,h*.5f};
    p=p+delta;
    c.pointer({std::clamp(p.x,0.f,w-1),std::clamp(p.y,0.f,h-1)});
}
inline void movePointer(Client& c,Vec2 delta={},float scale=1.f) {
    movePointerPixels(c,delta*(scale*c.profile.prefs.mouseSpeed*.01f));
}

#ifdef _WIN32
inline RECT centerPixel(RECT client) {
    const LONG x=client.left+(client.right-client.left)/2;
    const LONG y=client.top+(client.bottom-client.top)/2;
    return {x,y,x+1,y+1};
}

// Raw absolute samples span the full target display. Use pixel deltas
// without acceleration and rebase when the device or coordinate space changes.
struct AbsoluteMotion {
    Vec2 previous{},extent{};
    HANDLE device{};
    void sample(Client& c,HANDLE source,Vec2 point,Vec2 size) {
        if(source==device && size.x==extent.x && size.y==extent.y) {
            const auto delta=point-previous;
            if(delta.x || delta.y)
                movePointerPixels(c,{delta.x*(size.x-1)/65535.f,delta.y*(size.y-1)/65535.f});
        }
        previous=point;
        extent=size;
        device=source;
    }
};

// Only the focused borderless window owns the system cursor.
class PointerLock {
    HWND owner{};
    RECT bounds{};
    AbsoluteMotion absolute;
public:
    bool locked() const {return owner!=nullptr;}
    ~PointerLock() { release(); }
    void release() {
        if(!owner) return;
        auto wnd=owner;
        owner=nullptr;
        absolute={};
        ClipCursor(nullptr);
        RAWINPUTDEVICE remove{1,2,RIDEV_REMOVE,nullptr};
        RegisterRawInputDevices(&remove,1,sizeof(remove));
        if(GetCapture()==wnd) ReleaseCapture();
        SetCursor(LoadCursorW(nullptr,IDC_ARROW));
        SetWindowPos(wnd,HWND_NOTOPMOST,0,0,0,0,SWP_NOACTIVATE|SWP_NOMOVE|SWP_NOSIZE);
    }
    void update(HWND wnd,Client& c,bool requested) {
        if(!requested || GetForegroundWindow()!=wnd || GetFocus()!=wnd ||
           !IsWindowVisible(wnd) || IsIconic(wnd)) {release();return;}
        RECT client{};
        POINT origin{};
        if(!GetClientRect(wnd,&client) || IsRectEmpty(&client) || !ClientToScreen(wnd,&origin)) {
            release();
            return;
        }
        OffsetRect(&client,origin.x,origin.y);
        const bool changed=!owner || !EqualRect(&bounds,&client);
        if(!owner) {
            RAWINPUTDEVICE mouse{1,2,0,wnd};
            if(!RegisterRawInputDevices(&mouse,1,sizeof(mouse))) return;
            owner=wnd;
        }
        if(!(GetWindowLongPtrW(wnd,GWL_EXSTYLE)&WS_EX_TOPMOST))
            SetWindowPos(wnd,HWND_TOPMOST,0,0,0,0,SWP_NOACTIVATE|SWP_NOMOVE|SWP_NOSIZE);
        if(GetCapture()!=wnd) SetCapture(wnd);
        // Windows can reset the clip without moving or resizing the window.
        const RECT one=centerPixel(client);
        RECT clip{};
        if(changed || !GetClipCursor(&clip) || !EqualRect(&clip,&one)) {
            if(!ClipCursor(&one)) {release();return;}
            SetCursorPos(one.left,one.top);
            SetCursor(nullptr);
        }
        if(changed) {
            bounds=client;
            absolute={};
            c.camera.resize(float(client.right-client.left),float(client.bottom-client.top));
            movePointer(c);
        }
    }
    void motion(HRAWINPUT input,Client& c) {
        if(!owner || GetForegroundWindow()!=owner) return;
        RAWINPUT raw{};
        UINT bytes=sizeof(raw);
        if(GetRawInputData(input,RID_INPUT,&raw,&bytes,sizeof(RAWINPUTHEADER))==UINT(-1) ||
           raw.header.dwType!=RIM_TYPEMOUSE) return;
        const auto& m=raw.data.mouse;
        const Vec2 motion{float(m.lLastX),float(m.lLastY)};
        if(m.usFlags&MOUSE_MOVE_ABSOLUTE) {
            const bool desktop=(m.usFlags&MOUSE_VIRTUAL_DESKTOP)!=0;
            const Vec2 size=desktop?Vec2{float(GetSystemMetrics(SM_CXVIRTUALSCREEN)),
                                         float(GetSystemMetrics(SM_CYVIRTUALSCREEN))}:
                                    Vec2{float(bounds.right-bounds.left),float(bounds.bottom-bounds.top)};
            absolute.sample(c,raw.header.hDevice,motion,size);
        } else if(motion.x || motion.y) {
            absolute={};
            movePointer(c,motion);
        }
    }
};

#endif
inline Vec2 edgeScroll(const Client& c) {
    const auto p=c.cursor;
    const auto& cam=c.camera;
    if(c.panel!=Panel::None || c.panning || c.mapping || c.dragging ||
       p.x<0 || p.y<0 || p.x>=cam.width || p.y>=cam.height) return {};
    const float rim=std::clamp(4*c.scale(),3.f,10.f);
    auto axis=[&](float v,float extent){return v<rim?-1.f:v>=extent-rim?1.f:0.f;};
    return {axis(p.x,cam.width),axis(p.y,cam.height)};
}

// The OS pointer stays at the centre. This is the single point used for
// hit testing, drag boxes, context tools and drawing in fullscreen.
inline void drawPointer(Client& c) {
    auto& h=c.hud;
    const auto p=c.cursor;
    const float s=std::clamp(c.scale(),.96f,2.4f);
    const auto outline=rgb(0x04111b);
    const auto v=[&](float x,float y){return p+Vec2{x,y}*s;};
    if(c.panel==Panel::None && c.tool==RepairTool) {
        for(int pass=0;pass<2;pass++) {
            const Ink ink=pass?rgb(0x73ffe1):outline;
            h.line(v(-16,16),v(-1,1),(pass?5.f:8.f)*s,ink);
            h.circle(v(-16,16),(pass?4.f:5.5f)*s,ink);
            h.circle(p,(pass?7.f:9.f)*s,ink);
        }
        h.circle(v(-16,16),1.8f*s,outline);
        h.line(p,v(7,-7),6*s,outline);
        h.circle(p,3*s,outline);
    } else if(c.panel==Panel::None && c.targeting) {
        h.ring(p,9*s,4*s,outline);
        h.ring(p,9*s,2*s,red);
        for(auto d:{Vec2{0,1},Vec2{1,0},Vec2{0,-1},Vec2{-1,0}}) {
            h.line(p+d*(5*s),p+d*(15*s),4*s,outline);
            h.line(p+d*(5*s),p+d*(15*s),2*s,white);
        }
        h.circle(p,1.5f*s,red);
    } else {
        h.tri(p,v(3,24),v(9,15),outline);h.tri(p,v(9,15),v(22,14),outline);
        h.tri(v(2,3),v(4.5f,19),v(9,13),white);h.tri(v(2,3),v(9,13),v(17,12),ice);
    }
}
} // namespace tc
