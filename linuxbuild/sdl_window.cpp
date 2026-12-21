#include <SDL.h>
#include <cstdio>
#include <cstdlib>
#include "ltmacwindow.h"
#include "macos_input.h"

namespace {
SDL_Window* window = nullptr;
SDL_GLContext context = nullptr;
bool closing = false, focus = true, captured = false, wantsCursor = true;
LTMacWndProc wndProc = nullptr;
void applyCursor(bool want) {
    bool capture = focus && want;
    if (captured != capture) {
        if (SDL_SetRelativeMouseMode(capture ? SDL_TRUE : SDL_FALSE) == 0) {
            captured = capture;
            LTMacInput_ClearMouseDelta();
        }
    }
    SDL_ShowCursor(!focus || (wantsCursor && !captured) ? SDL_ENABLE : SDL_DISABLE);
}
void postMouse(unsigned msg, int x, int y) {
    if (!wndProc || captured) return;
    int w,h,dw,dh;
    SDL_GetWindowSize(window,&w,&h); SDL_GL_GetDrawableSize(window,&dw,&dh);
    if (w && h) { x = x*dw/w; y = y*dh/h; }
    auto buttons = SDL_GetMouseState(nullptr,nullptr);
    unsigned long flags = ((buttons & SDL_BUTTON_LMASK) ? 1 : 0) | ((buttons & SDL_BUTTON_RMASK) ? 2 : 0);
    long pos = (long)((unsigned long)(x & 0xffff) | ((unsigned long)(y & 0xffff) << 16));
    wndProc(window,msg,flags,pos);
}
}
extern "C" {
bool LTMacWin_Create(const char* title,int w,int h,bool fullscreen) {
    if (SDL_InitSubSystem(SDL_INIT_VIDEO|SDL_INIT_EVENTS)) { fprintf(stderr,"SDL video: %s\n",SDL_GetError()); return false; }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,1);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER,1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE,8);
    window=SDL_CreateWindow(title,SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,w,h,SDL_WINDOW_OPENGL|(fullscreen?SDL_WINDOW_FULLSCREEN_DESKTOP:0));
    if (window) context=SDL_GL_CreateContext(window);
    if (!window || !context) { fprintf(stderr,"SDL OpenGL: %s\n",SDL_GetError()); LTMacWin_Destroy(); return false; }
    SDL_GL_SetSwapInterval(1);
    SDL_StartTextInput();
    closing=false;
    return true;
}
void LTMacWin_SetDrawCallback(LTMacWin_DrawFn,void*) {} // engine owns frame loop
void LTMacWin_PumpEvents() {
    applyCursor(LTMacWin_EngineWantsCursorLock());
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        LTMacInput_HandleEvent(&e);
        switch(e.type) {
            case SDL_QUIT: closing=true; break;
            case SDL_WINDOWEVENT:
                if(e.window.event==SDL_WINDOWEVENT_CLOSE) closing=true;
                else if(e.window.event==SDL_WINDOWEVENT_FOCUS_LOST) { focus=false; LTMacInput_ClearAll(); applyCursor(false); }
                else if(e.window.event==SDL_WINDOWEVENT_FOCUS_GAINED) { focus=true; applyCursor(LTMacWin_EngineWantsCursorLock()); }
                break;
            case SDL_MOUSEMOTION: postMouse(0x0200,e.motion.x,e.motion.y); break;
            case SDL_MOUSEBUTTONDOWN: case SDL_MOUSEBUTTONUP: {
                bool down=e.type==SDL_MOUSEBUTTONDOWN;
                unsigned msg=0;
                if(e.button.button==SDL_BUTTON_LEFT) msg=down?(e.button.clicks==2?0x0203:0x0201):0x0202;
                if(e.button.button==SDL_BUTTON_RIGHT) msg=down?(e.button.clicks==2?0x0206:0x0204):0x0205;
                if(msg) postMouse(msg,e.button.x,e.button.y);
                break;
            }
            case SDL_TEXTINPUT:
                if(wndProc) for(const unsigned char* p=(const unsigned char*)e.text.text;*p;++p) if(*p<128) wndProc(window,0x0102,*p,0);
                break;
            case SDL_KEYDOWN:
                if(wndProc && e.key.keysym.sym==SDLK_BACKSPACE) wndProc(window,0x0102,8,0);
                break;
            default: break;
        }
    }
    LTMacInput_TickInjection(); LTMacInput_TickHold();
}
void LTMacWin_SwapBuffers(){ if(window) SDL_GL_SwapWindow(window); }
void LTMacWin_MakeCurrent(){ if(window && context) SDL_GL_MakeCurrent(window,context); }
bool LTMacWin_ShouldClose(){ return closing; }
void LTMacWin_RequestClose(){ closing=true; }
void LTMacWin_GetSize(int* w,int* h){ int x=0,y=0; if(window) SDL_GL_GetDrawableSize(window,&x,&y); if(w)*w=x; if(h)*h=y; }
bool LTMacWin_IsFullscreen() {
    return window && (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) != 0;
}
static int displayIndex() {
    int index=window ? SDL_GetWindowDisplayIndex(window) : 0;
    return index>=0 ? index : 0;
}
int LTMacWin_GetDisplayModes(int *widths,int *heights,int capacity) {
    if (!widths || !heights || capacity<=0) return 0;
    int count=0;
    auto add=[&](int w,int h) {
        if(w<640 || h<480 || count>=capacity) return;
        for(int i=0;i<count;++i) if(widths[i]==w && heights[i]==h) return;
        widths[count]=w; heights[count]=h; ++count;
    };
    SDL_DisplayMode desktop={};
    const int display=displayIndex();
    SDL_GetDesktopDisplayMode(display,&desktop);
    int w,h; LTMacWin_GetSize(&w,&h);
    add(w,h); add(desktop.w,desktop.h);
    // Enumerate real fullscreen modes plus useful windowed sizes. The latter
    // are not advertised as exclusive fullscreen capabilities.
    for(int i=0;i<SDL_GetNumDisplayModes(display);++i) {
        SDL_DisplayMode mode={};
        if(SDL_GetDisplayMode(display,i,&mode)==0) add(mode.w,mode.h);
    }
    const int ladder[][2]={{640,480},{800,600},{960,540},{1024,768},
        {1152,864},{1280,720},{1280,800},{1280,960},{1366,768},
        {1440,900},{1600,900},{1600,1200},{1920,1080},{1920,1200},
        {2560,1440},{2560,1600},{3840,2160}};
    for(const auto &mode:ladder)
        if((desktop.w<=0 || mode[0]<=desktop.w) &&
           (desktop.h<=0 || mode[1]<=desktop.h)) add(mode[0],mode[1]);
    // Never hand the legacy menu an empty list.
    if(!count) add(640,480);
    return count;
}
static bool saneMode(int w,int h) { return w>=640 && h>=480 && w<=16384 && h<=16384; }
bool LTMacWin_ApplyDisplayMode(int w,int h,bool fullscreen) {
    if(!window || !context || !saneMode(w,h)) return false;
    const Uint32 oldFlags=SDL_GetWindowFlags(window)&SDL_WINDOW_FULLSCREEN_DESKTOP;
    SDL_DisplayMode oldMode={};
    SDL_GetWindowDisplayMode(window,&oldMode);
    int oldW,oldH; SDL_GetWindowSize(window,&oldW,&oldH);
    int actualW,actualH; LTMacWin_GetSize(&actualW,&actualH);
    if(fullscreen==LTMacWin_IsFullscreen() && actualW==w && actualH==h)
        return true;
    if(oldFlags && SDL_SetWindowFullscreen(window,0)!=0) {
        fprintf(stderr,"[video] cannot leave fullscreen: %s\n",SDL_GetError());
        return false;
    }
    // The old SDL context/window is retained; the engine rebuilds its
    // render surfaces and camera/HUD dimensions after this function.
    SDL_SetWindowSize(window,w,h);
    int expectedW=w, expectedH=h;
    if(!fullscreen) {
        SDL_SetWindowDisplayMode(window,nullptr);
        SDL_SetWindowPosition(window,SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED);
    } else {
        const int display=displayIndex();
        SDL_DisplayMode desktop={}, wanted={}, closest={};
        SDL_GetDesktopDisplayMode(display,&desktop);
        wanted.w=w; wanted.h=h;
        // Exact non-native sizes use exclusive fullscreen where supported.
        // On Wayland/unsupported modes, keep the desktop fullscreen instead.
        bool exact=SDL_GetClosestDisplayMode(display,&wanted,&closest) &&
                   closest.w==w && closest.h==h;
        bool native=(desktop.w==w && desktop.h==h);
        bool applied=false;
        if(exact && !native && SDL_SetWindowDisplayMode(window,&closest)==0)
            applied=(SDL_SetWindowFullscreen(window,SDL_WINDOW_FULLSCREEN)==0);
        if(!applied) {
            SDL_SetWindowDisplayMode(window,nullptr);
            applied=(SDL_SetWindowFullscreen(window,SDL_WINDOW_FULLSCREEN_DESKTOP)==0);
            if(desktop.w>0 && desktop.h>0) { expectedW=desktop.w; expectedH=desktop.h; }
        }
        if(!applied) {
            fprintf(stderr,"[video] fullscreen request failed: %s; restoring window\n",SDL_GetError());
            SDL_SetWindowFullscreen(window,0);
            SDL_SetWindowSize(window,oldW,oldH);
            SDL_SetWindowDisplayMode(window,oldMode.w>0 ? &oldMode : nullptr);
            if(oldFlags) SDL_SetWindowFullscreen(window,oldFlags);
            return false;
        }
    }
    // Compositors can apply size changes asynchronously. Bound the wait,
    // don't consume input events, and always report what SDL actually gave us.
    for(int i=0;i<15;++i) {
        SDL_PumpEvents();
        LTMacWin_GetSize(&actualW,&actualH);
        if(actualW==expectedW && actualH==expectedH) break;
        SDL_Delay(10);
    }
    fprintf(stderr,"[video] requested %dx%d %s; drawable %dx%d %s\n",w,h,
        fullscreen?"fullscreen":"windowed",actualW,actualH,
        LTMacWin_IsFullscreen()?"fullscreen":"windowed");
    return true;
}
bool LTMacWin_SetVSync(bool enabled) {
    if(!window || !context) return false;
    LTMacWin_MakeCurrent();
    if(SDL_GL_SetSwapInterval(enabled?1:0)!=0)
        fprintf(stderr,"[video] swap interval unsupported: %s\n",SDL_GetError());
    return SDL_GL_GetSwapInterval()!=0;
}
bool LTMacWin_ReadVideoMode(int *w,int *h,bool *fullscreen) {
    if(!w || !h || !fullscreen) return false;
    FILE *f=fopen("nolf2-linux-video.cfg","r");
    if(!f) return false;
    int ww=0, hh=0, full=-1;
    int n=fscanf(f,"%d %d %d",&ww,&hh,&full);
    fclose(f);
    if(n!=3 || !saneMode(ww,hh) || (full!=0 && full!=1)) return false;
    *w=ww; *h=hh; *fullscreen=(full!=0);
    return true;
}
void LTMacWin_SaveVideoMode() {
    int w,h; LTMacWin_GetSize(&w,&h);
    if(!saneMode(w,h)) return;
    FILE *f=fopen("nolf2-linux-video.cfg.tmp","w");
    if(!f) { fprintf(stderr,"[video] could not write display preference\n"); return; }
    bool ok=fprintf(f,"%d %d %d\n",w,h,LTMacWin_IsFullscreen()?1:0)>0;
    if(fclose(f)!=0) ok=false;
    if(ok && rename("nolf2-linux-video.cfg.tmp","nolf2-linux-video.cfg")==0) return;
    remove("nolf2-linux-video.cfg.tmp");
    fprintf(stderr,"[video] could not save display preference\n");
}
void* LTMacWin_GetNSWindow(){ return window; }
void LTMacWin_SetTitle(const char* title){ if(window) SDL_SetWindowTitle(window,title); }
void LTMacWin_SetMouseCapture(bool capture){ applyCursor(capture); }
void LTMacWin_SetCursorVisible(bool show){ wantsCursor=show; applyCursor(LTMacWin_EngineWantsCursorLock()); }
LTMacWndProc* LTMacWin_GetWndProcSlot(){ return &wndProc; }
bool LTMacWin_IsMouseCaptured(){ return captured; }
void LTMacWin_Destroy(){ SDL_SetRelativeMouseMode(SDL_FALSE); SDL_ShowCursor(SDL_ENABLE); SDL_StopTextInput(); if(context) SDL_GL_DeleteContext(context); context=nullptr; if(window)SDL_DestroyWindow(window); window=nullptr; SDL_QuitSubSystem(SDL_INIT_VIDEO|SDL_INIT_EVENTS); }
}
