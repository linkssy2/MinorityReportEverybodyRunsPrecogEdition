#pragma once
#include <SDL3/SDL.h>
#include <atomic>
#include <string>
#include "common/pc_controls.h"

// Preserve the numeric binding IDs in existing profiles. No Win32 calls on Linux.
using HWND=SDL_Window*;
using UINT=unsigned;
enum { VK_LBUTTON=1,VK_RBUTTON=2,VK_MBUTTON=4,VK_XBUTTON1,VK_XBUTTON2,
 VK_BACK=8,VK_TAB,VK_RETURN=13,VK_SHIFT=16,VK_CONTROL,VK_MENU,VK_CAPITAL=20,
 VK_ESCAPE=27,VK_SPACE=32,VK_PRIOR,VK_LEFT=37,VK_UP,VK_RIGHT,VK_DOWN,VK_DELETE=46,
 VK_LWIN=91,VK_RWIN,VK_F1=112,VK_F3=114,VK_F4,VK_F10=121,VK_LSHIFT=160,VK_RSHIFT,
 VK_LCONTROL,VK_RCONTROL,VK_LMENU,VK_RMENU };
enum { WM_ACTIVATE=1,WM_SETFOCUS,WM_KILLFOCUS,WM_DESTROY,WM_SIZE,WM_MOUSEMOVE,WM_MOVE,
 WM_LBUTTONDOWN,WM_LBUTTONUP,WM_RBUTTONDOWN,WM_RBUTTONUP,WM_MBUTTONDOWN,WM_MBUTTONUP,
 WM_XBUTTONDOWN,WM_XBUTTONUP,WM_KEYDOWN,WM_KEYUP,WM_SYSKEYDOWN,WM_SYSKEYUP,WM_MOUSEWHEEL,
 WM_CLOSE,WM_INPUT,WM_APP=100,WA_INACTIVE=0,XBUTTON1=1,WHEEL_DELTA=120 };
constexpr unsigned LOWORD(uintptr_t v){return v&65535;}
constexpr unsigned HIWORD(uintptr_t v){return (v>>16)&65535;}
struct RECT { int right,bottom; };
inline bool GetClientRect(HWND w,RECT* r){return SDL_GetWindowSize(w,&r->right,&r->bottom);}
inline std::atomic<HWND> activeWindow{};
inline HWND GetForegroundWindow(){return activeWindow.load();}
inline Uint32 cursorEvent=0;
inline bool PostMessageW(HWND,unsigned msg,int,int){
    SDL_Event e{};
    e.type=msg==WM_CLOSE?Uint32(SDL_EVENT_QUIT):cursorEvent;
    if(!e.type)return false;
    e.user.code=msg;
    return SDL_PushEvent(&e);
}
inline unsigned BindingId(SDL_Scancode s){
    if(s>=SDL_SCANCODE_A && s<=SDL_SCANCODE_Z)return 'A'+s-SDL_SCANCODE_A;
    if(s>=SDL_SCANCODE_1 && s<=SDL_SCANCODE_9)return '1'+s-SDL_SCANCODE_1;
    if(s>=SDL_SCANCODE_F1 && s<=SDL_SCANCODE_F12)return VK_F1+s-SDL_SCANCODE_F1;
    switch(s){
    case SDL_SCANCODE_0: return '0';
    case SDL_SCANCODE_RETURN: return 13;
    case SDL_SCANCODE_SPACE: return 32;
    case SDL_SCANCODE_TAB: return 9;
    case SDL_SCANCODE_ESCAPE: return 27;
    case SDL_SCANCODE_LEFT: return 37;
    case SDL_SCANCODE_RIGHT: return 39;
    case SDL_SCANCODE_UP: return 38;
    case SDL_SCANCODE_DOWN: return 40;
    case SDL_SCANCODE_DELETE: return 46;
    case SDL_SCANCODE_BACKSPACE: return 8;
    case SDL_SCANCODE_PAGEUP: return 33;
    case SDL_SCANCODE_PAGEDOWN: return 34;
    case SDL_SCANCODE_HOME: return 36;
    case SDL_SCANCODE_END: return 35;
    case SDL_SCANCODE_LSHIFT: return 16;
    case SDL_SCANCODE_RSHIFT: return 16;
    case SDL_SCANCODE_LCTRL: return 17;
    case SDL_SCANCODE_RCTRL: return 17;
    case SDL_SCANCODE_LALT: return 18;
    case SDL_SCANCODE_RALT: return 18;
    case SDL_SCANCODE_CAPSLOCK: return 20;
    case SDL_SCANCODE_COMMA: return 188;
    case SDL_SCANCODE_PERIOD: return 190;
    case SDL_SCANCODE_MINUS: return 189;
    case SDL_SCANCODE_EQUALS: return 187;
    case SDL_SCANCODE_GRAVE: return 192;
    case SDL_SCANCODE_SLASH: return 191;
    case SDL_SCANCODE_SEMICOLON: return 186;
    case SDL_SCANCODE_APOSTROPHE: return 222;
    case SDL_SCANCODE_LEFTBRACKET: return 219;
    case SDL_SCANCODE_RIGHTBRACKET: return 221;
    case SDL_SCANCODE_BACKSLASH: return 220;
    default:return 0;
    }
}
inline std::string BindingName(unsigned id){
    for(int i=1;i<SDL_SCANCODE_COUNT;++i)
        if(BindingId(SDL_Scancode(i))==id)return SDL_GetScancodeName(SDL_Scancode(i));
    return std::to_string(id);
}
void PrecogEvent(const SDL_Event& e){
    intptr_t result{};
    auto send=[&](unsigned msg,uintptr_t wp=0,intptr_t lp=0){pc::Message(nullptr,msg,wp,lp,&result);};
    auto xy=[](float x,float y){return uint16_t(int(x))|(unsigned(uint16_t(int(y)))<<16);};
    if(cursorEvent && e.type==cursorEvent){send(e.user.code);return;}
    switch(e.type){
    case SDL_EVENT_WINDOW_FOCUS_GAINED:activeWindow=SDL_GetKeyboardFocus();send(WM_SETFOCUS);break;
    case SDL_EVENT_WINDOW_FOCUS_LOST:activeWindow=nullptr;send(WM_KILLFOCUS);break;
    case SDL_EVENT_WINDOW_RESIZED:send(WM_SIZE);break;
    case SDL_EVENT_KEY_DOWN:case SDL_EVENT_KEY_UP:
        if(auto k=BindingId(e.key.scancode);k && !e.key.repeat)send(e.key.down?WM_KEYDOWN:WM_KEYUP,k);
        break;
    case SDL_EVENT_MOUSE_MOTION:
        send(WM_MOUSEMOVE,0,xy(e.motion.x,e.motion.y));
        send(WM_INPUT,0,reinterpret_cast<intptr_t>(&e.motion));break;
    case SDL_EVENT_MOUSE_WHEEL:send(WM_MOUSEWHEEL,unsigned(int(e.wheel.y*120))<<16);break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:case SDL_EVENT_MOUSE_BUTTON_UP:{
        constexpr unsigned buttons[]={0,WM_LBUTTONDOWN,WM_MBUTTONDOWN,WM_RBUTTONDOWN,WM_XBUTTONDOWN,WM_XBUTTONDOWN};
        auto b=e.button.button;
        if(b && b<=5)send(buttons[b]+!e.button.down,b==4?65536:0,xy(e.button.x,e.button.y));
        break;
    }}
}
