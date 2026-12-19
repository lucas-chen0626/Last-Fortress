#pragma once
#include <allegro5/allegro.h>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <allegro5/allegro_windows.h>

// Register only the foreground keyboard. Keep Allegro's event queue as the
// single ordered stream for mouse, keyboard, focus changes and simulation.
class GameKeyboard {
public:
    void attach(ALLEGRO_DISPLAY* display, ALLEGRO_EVENT_QUEUE* queue) {
        window=display;
        al_init_user_event_source(&source);
        al_register_event_source(queue,&source);
        callback=al_win_add_window_callback(window,onMessage,this);
        RAWINPUTDEVICE keyboard{1,6,0,al_get_win_window_handle(window)};
        active=callback && RegisterRawInputDevices(&keyboard,1,sizeof keyboard);
    }
    ~GameKeyboard() {
        if(!window) return;
        if(active) {
            RAWINPUTDEVICE keyboard{1,6,RIDEV_REMOVE,nullptr};
            RegisterRawInputDevices(&keyboard,1,sizeof keyboard);
        }
        if(callback) al_win_remove_window_callback(window,onMessage,this);
        al_destroy_user_event_source(&source);
    }
    bool translate(ALLEGRO_EVENT& event) const {
        if(event.type==keyEvent) {
            const auto type=event.user.data2 ? ALLEGRO_EVENT_KEY_DOWN : ALLEGRO_EVENT_KEY_UP;
            const auto code=static_cast<int>(event.user.data1);
            event={};
            event.keyboard.type=type;
            event.keyboard.keycode=code;
            return true;
        }
        // The legacy event is still available if native registration failed.
        return !active || (event.type!=ALLEGRO_EVENT_KEY_DOWN && event.type!=ALLEGRO_EVENT_KEY_UP);
    }
private:
    static constexpr unsigned keyEvent=ALLEGRO_GET_EVENT_TYPE('L','F','K','B');
    ALLEGRO_DISPLAY* window=nullptr;
    ALLEGRO_EVENT_SOURCE source{};
    bool callback=false, active=false;
    static int keycode(const RAWKEYBOARD& k) {
        UINT vk=k.VKey;
        if(vk==VK_PROCESSKEY) vk=MapVirtualKeyW(k.MakeCode,MAPVK_VSC_TO_VK);
        if(vk==VK_SHIFT) vk=MapVirtualKeyW(k.MakeCode,MAPVK_VSC_TO_VK_EX);
        if(vk>='A' && vk<='Z') return ALLEGRO_KEY_A+static_cast<int>(vk-'A');
        if(vk>='0' && vk<='9') return ALLEGRO_KEY_0+int(vk-'0');
        if(vk>=VK_NUMPAD0 && vk<=VK_NUMPAD9) return ALLEGRO_KEY_PAD_0+int(vk-VK_NUMPAD0);
        switch(vk) {
        case VK_RETURN: return ALLEGRO_KEY_ENTER;
        case VK_BACK: return ALLEGRO_KEY_BACKSPACE;
        case VK_SPACE: return ALLEGRO_KEY_SPACE;
        case VK_DECIMAL: case VK_OEM_PERIOD: return ALLEGRO_KEY_FULLSTOP;
        case VK_SUBTRACT: case VK_OEM_MINUS: return ALLEGRO_KEY_MINUS;
        case VK_LSHIFT: return ALLEGRO_KEY_LSHIFT;
        case VK_RSHIFT: return ALLEGRO_KEY_RSHIFT;
        case VK_TAB: return ALLEGRO_KEY_TAB;
        case VK_F5: return ALLEGRO_KEY_F5;
        case VK_F6: return ALLEGRO_KEY_F6;
        case VK_F7: return ALLEGRO_KEY_F7;
        case VK_F8: return ALLEGRO_KEY_F8;
        case VK_F11: return ALLEGRO_KEY_F11;
        case VK_ESCAPE: return ALLEGRO_KEY_ESCAPE;
        case VK_DELETE: return ALLEGRO_KEY_DELETE;
        case VK_LEFT: return ALLEGRO_KEY_LEFT;
        case VK_RIGHT: return ALLEGRO_KEY_RIGHT;
        case VK_UP: return ALLEGRO_KEY_UP;
        case VK_DOWN: return ALLEGRO_KEY_DOWN;
        case VK_OEM_4: return ALLEGRO_KEY_OPENBRACE;
        case VK_MENU: return (k.Flags & RI_KEY_E0) ? ALLEGRO_KEY_ALTGR : ALLEGRO_KEY_ALT;
        default: return 0;
        }
    }
    static bool onMessage(ALLEGRO_DISPLAY*,UINT msg,WPARAM param,LPARAM data,LRESULT*,void* self) {
        if(msg!=WM_INPUT || GET_RAWINPUT_CODE_WPARAM(param)!=RIM_INPUT) return false;
        RAWINPUT input{};
        UINT size=sizeof input;
        if(GetRawInputData(reinterpret_cast<HRAWINPUT>(data),RID_INPUT,&input,&size,sizeof(RAWINPUTHEADER))==UINT(-1)
           || input.header.dwType!=RIM_TYPEKEYBOARD) return false;
        int key=keycode(input.data.keyboard);
        if(key) {
            ALLEGRO_EVENT e{};
            e.user.type=keyEvent;
            e.user.data1=key;
            e.user.data2=!(input.data.keyboard.Flags & RI_KEY_BREAK);
            al_emit_user_event(&static_cast<GameKeyboard*>(self)->source,&e,nullptr);
        }
        return false;
    }
};
#endif
