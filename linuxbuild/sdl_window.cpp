#include <SDL.h>
#include <cstdio>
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
void* LTMacWin_GetNSWindow(){ return window; }
void LTMacWin_SetTitle(const char* title){ if(window) SDL_SetWindowTitle(window,title); }
void LTMacWin_SetMouseCapture(bool capture){ applyCursor(capture); }
void LTMacWin_SetCursorVisible(bool show){ wantsCursor=show; applyCursor(LTMacWin_EngineWantsCursorLock()); }
LTMacWndProc* LTMacWin_GetWndProcSlot(){ return &wndProc; }
bool LTMacWin_IsMouseCaptured(){ return captured; }
void LTMacWin_Destroy(){ SDL_SetRelativeMouseMode(SDL_FALSE); SDL_ShowCursor(SDL_ENABLE); SDL_StopTextInput(); if(context) SDL_GL_DeleteContext(context); context=nullptr; if(window)SDL_DestroyWindow(window); window=nullptr; SDL_QuitSubSystem(SDL_INIT_VIDEO|SDL_INIT_EVENTS); }
}
