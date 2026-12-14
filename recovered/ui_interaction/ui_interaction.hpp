#pragma once
#include "../ui_render/ui_render.hpp"
namespace neptune::ui::interaction {
// The two input sources are device/target input and local Win32 input, not servers.
struct Keys {
    std::uint8_t samples[3][64],stable[64];
    void* user;
    std::int16_t(*async_state)(void*,std::int32_t);
};
std::uint8_t remote_key(Keys&,std::int32_t); // E9E80; only AL is consumed.
std::uint8_t local_key(Keys&,std::int32_t); // EB098.
std::uint8_t combined_key(Keys&,std::int32_t); // EAFEC.
std::int16_t pressed_key(Keys&,bool remote); // EAF78, descending named keys.
std::int16_t typed_character(Keys&,std::uint32_t source); // EA8A4; 0 local, 1 remote, 2 combined.
struct Capture {
    std::uint8_t remote_active,local_active,block_controls,reserved[5];
    Node* remote_owner;
    Node* local_owner;
};
static_assert(sizeof(Capture)==0x18);
struct Platform {
    void* user;
    void(*minimize)(void*);
    void(*move_window)(void*,std::int32_t,std::int32_t);
    void(*paste)(void*,char16_t*,std::uint64_t);
};
struct Runtime {
    Capture capture;
    std::uint8_t native_window,shown,close_requested,reserved;
    std::int16_t remote_last_key,local_last_key;
    std::int32_t viewport[4];
};
static_assert(sizeof(Runtime)==0x30);
std::int16_t radio_hit(const Radio&,Point,const Theme&); // 81A84; signed16 consumer.
std::int32_t tabs_hit(const Tabs&,Point); // 81C28.
std::int16_t dropdown_hit(const Dropdown&,Point,bool,const Theme&); // 81814.
std::int32_t color_hit(const ColorSelect&,Point,const Theme&); // 815D0.
bool key_hit(const KeyBind&,Point,const Theme&); // 81A0C.
bool window_drag_hit(const Window&,Point,const Theme&); // 81CA0.
void reset(Node*,Capture&); // 81E70; includes hidden nodes and descendants.
void checkbox(Checkbox&,Point,bool,Keys&); // 9D270.
void toggle(Toggle&,Point,bool,Keys&); // 9E520.
void button(Button&,Point,bool,Keys&); // 9D1B8.
void radio(Radio&,Point,bool,Keys&,const Theme&); // 9DF8C.
void slider(Slider&,Point,bool,Keys&,const Theme&); // 9E040.
void stepper(Stepper&,Point,bool,Keys&); // 9E1F4.
void tabs(Tabs&,Point,bool,Keys&,Capture&); // 9E420.
void help(Help&,Point,bool); // 9D694.
void dropdown(Dropdown&,Point,bool,Keys&,Capture&,const Theme&); // 9D558.
void color_select(ColorSelect&,Point,bool,Keys&,Capture&,const Theme&); // 9D344.
void key_bind(KeyBind&,Point,bool,Keys&,Runtime&,const Theme&); // 9D990.
void input(Input&,Point,bool,Keys&,const Theme&,const Platform&); // 9D728.
void window(Window&,Point,bool,Keys&,Runtime&,const Theme&,const Platform&); // 9DAF4.
void dispatch(Node*,Point,bool,Keys&,Runtime&,const Theme&,const Platform&); // 9CE18.
// Bind caller-owned HWND. No synthetic key results or simulated server is used.
Keys windows_keys();
Platform windows_platform(void* hwnd);
}
