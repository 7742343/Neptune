#pragma once
#include "../circles/circles.hpp"
namespace neptune::ui {
using Point=geometry::Point;
struct Node {
    std::int32_t kind;
    std::uint8_t visible,reserved_05[3];
    Point origin,position,size;
    Node* children;
    Node* next;
    Node* allocation_next;
};
static_assert(sizeof(Node)==0x38 && offsetof(Node,allocation_next)==0x30);
struct Panel {Node node;const char16_t* label;float font_size,title_height,title_width;std::uint32_t reserved_4c;};
struct Checkbox {Node node;const char16_t* label;std::uint8_t* value;std::uint8_t remote_down,local_down,local_hover,remote_hover,reserved_4c[4];};
struct Toggle {
    Node node;const char16_t* label;std::uint8_t* value;
    std::uint8_t hovered,pressed,remote_down,local_down,observed,reserved_4d[3];
    std::int64_t changed_at;
    float font_size,text_height;
};
static_assert(sizeof(Panel)==0x50 && sizeof(Checkbox)==0x50 && sizeof(Toggle)==0x60);
static_assert(offsetof(Toggle,changed_at)==0x50 && offsetof(Panel,title_width)==0x48);
struct Theme {
    std::uint32_t colors[6]; // Original theme offsets 10,14,18,1C,20,24.
    float line_height,text_size;
    std::int64_t now,clock_divisor;
    float row_height;
    std::int32_t preset_index;
    std::int32_t viewport[4];
};
// Required drawing consumer; production adapter below uses recovered geometry.
struct Drawing {
    void* user;
    void(*rectangle)(void*,const Point*,const Point*,std::uint32_t,float,std::uint16_t);
    void(*outline)(void*,const Point*,const Point*,std::uint32_t,float,std::uint16_t,float);
    void(*circle)(void*,const Point*,float,std::uint32_t,std::int32_t);
    void(*text)(void*,const Point*,std::uint32_t,float,const char16_t*,std::uint16_t);
    void(*text_n)(void*,const Point*,std::uint32_t,float,const char16_t*,std::int32_t,std::uint16_t);
    float(*measure)(void*,float,const char16_t*,std::uint64_t);
    float(*font_height)(void*,float);
    void(*fail_fast)(void*,std::uint32_t);
    void(*circle_outline)(void*,const Point*,float,std::uint32_t,std::int32_t,float);
    void(*line)(void*,const Point*,const Point*,std::uint32_t,float);
    void(*triangle)(void*,const Point*,std::uint32_t);
    void(*quad)(void*,const Point*,std::uint32_t);
};
struct Popup {
    Point position;float width;std::uint32_t reserved;
    const char16_t*const* options;std::int16_t* count;
    std::int16_t selected,rows,columns,last_rows;
};
struct Window {
    Node node;const char16_t* label;
    Point close_position;float close_radius;std::uint8_t close_hover,close_pressed,remote_close_down,local_close_down;
    Point minimize_position;float minimize_radius;std::uint8_t minimize_hover,minimize_pressed,remote_minimize_down,local_minimize_down;
    std::uint8_t remote_drag_hover,local_drag_hover,remote_drag_down,local_drag_down,remote_dragging,local_dragging,pad_66[2];
    Point remote_drag_anchor,local_drag_anchor,remote_cursor,local_cursor;
    Point pressed_hint;const char16_t* pressed_label;
    Point hovered_hint;const char16_t* hovered_label;
    Popup hovered_popup,pressed_popup;
    Point hovered_color_position;std::uint32_t hovered_color;
    Point pressed_color_position;std::uint32_t pressed_color;
};
static_assert(sizeof(Popup)==0x28 && sizeof(Window)==0x110 && offsetof(Window,hovered_popup)==0xa8);
struct Help {
    Node node;const char16_t* label;Window* owner;
    std::uint8_t hovered,pressed,pad_4a[2];Point hovered_position,pressed_position;
    std::uint8_t alternate,pad_5d[3];
};
struct Label {
    Node node;const char16_t* label;const std::uint8_t* highlight;
    const char16_t** dynamic;std::uint8_t indexed,pad_51[3];
    float font_size,text_height;std::uint32_t pad_5c;
};
struct Slider {
    Node node;const char16_t* label;std::int16_t* value;
    float displayed,from;std::int64_t changed_at;
    std::int16_t minimum,maximum,step,pad_5e;
    const char16_t* suffix;
    std::uint8_t remote_down,local_down,hovered,pressed;
    float font_size,text_height;std::uint32_t pad_74;
};
struct Stepper {
    Node node;const char16_t* label;std::int16_t* value;
    std::int16_t minimum,maximum,step,pad_4e;
    const char16_t* suffix;std::uint8_t left_hover,right_hover,left_pressed,right_pressed;
    std::uint8_t local_left_down,local_right_down,remote_left_down,remote_right_down;float font_size,text_height;
    float left0,left1,right0,right1,suffix_x,top,bottom,hit_bottom,gap,radius;
};
static_assert(sizeof(Help)==0x60 && sizeof(Label)==0x60 && sizeof(Slider)==0x78 && sizeof(Stepper)==0x90);
static_assert(offsetof(Help,hovered_position)==0x4c && offsetof(Slider,changed_at)==0x50 && offsetof(Stepper,radius)==0x8c);
struct Button {
    Node node;const char16_t* label;void(*activate)();
    std::uint8_t remote_down,local_down,hovered,pressed,reserved_4c[4];
    const char16_t** dynamic;std::uint8_t indexed,reserved_59[3];
    float font_size,text_height,right_padding;
};
struct Input {
    Node node;const char16_t* label;std::uint8_t masked,reserved_41[3];
    float width,font_size,text_height;char16_t* value;
    std::uint64_t capacity;
    std::uint8_t remote_down,local_down,hovered,pressed,focused,editing;std::int16_t last_character;
    std::int64_t blink_offset,last_character_at,last_paste_at;
    std::uint8_t(*validate)(const char16_t*);
};
struct KeyBind {
    Node node;const char16_t* label;std::int16_t* value;
    std::uint8_t hovered,pressed,remote_down,local_down,capturing,pending,reserved_4e[2];
    float font_size,text_height;
};
struct ColorSelect {
    Node node;const char16_t* label;std::uint16_t* value;
    std::uint8_t hovered,pressed,remote_down,local_down,opening,pending,reserved_4e[2];
    std::uint32_t hovered_color,pressed_color;Window* owner;
    float font_size,text_height;std::uint8_t overflow_x,overflow_y,reserved_6a[6];
};
static_assert(sizeof(Button)==0x68 && sizeof(Input)==0x88 && sizeof(KeyBind)==0x58 && sizeof(ColorSelect)==0x70);
static_assert(offsetof(Input,validate)==0x80 && offsetof(ColorSelect,owner)==0x58);
struct Radio {
    Node node;const char16_t* label;std::uint8_t horizontal,reserved_41[7];
    const char16_t* first;const char16_t* second;const char16_t* third;
    float reserved_60,first_width,second_width,third_width;
    std::int16_t* value;std::uint8_t remote_hover,local_hover,remote_down,local_down;float font_size,text_height;std::uint32_t reserved_84;
};
struct Tabs {
    Node node;Window* owner;std::uint8_t remote_down,local_down,local_hover,remote_hover;
    std::int32_t hovered,pressed,count,selected;float header_bottom;
    Panel* pages[10];Point begin[10],caption[10],end[10];
};
struct Dropdown {
    Node node;const char16_t* label;const char16_t*const* options;
    std::int16_t* count;std::int16_t* value;
    std::uint8_t opening,pending,remote_down,local_down,hovered,pressed;
    std::int16_t pressed_index,hovered_index;std::uint8_t reserved_62[6];
    Window* owner;std::uint8_t highlight,inline_layout,reserved_72[2];
    float width;Point begin,end;float caption_offset,font_size,text_height;std::uint32_t reserved_94;
};
static_assert(sizeof(Radio)==0x88 && sizeof(Tabs)==0x198 && sizeof(Dropdown)==0x98);
static_assert(offsetof(Tabs,begin)==0xa8 && offsetof(Tabs,end)==0x148 && offsetof(Dropdown,owner)==0x68);
void panel(Panel&,Point,const Theme&,const Drawing&); // 7C6FC, kind 2.
void checkbox(Checkbox&,Point,const Theme&,const Drawing&); // 7BC1C, kind 6.
void toggle(Toggle&,Point,const Theme&,const Drawing&); // 7EADC, kind 7.
void help(Help&,Point,const Theme&,const Drawing&); // 7C8C4, kind 1.
void label(Label&,Point,const Theme&,const Drawing&); // 7D000, kind 5.
void slider(Slider&,Point,const Theme&,const Drawing&); // 7DF4C, kind 9.
void stepper(Stepper&,Point,const Theme&,const Drawing&); // 7E2BC, kind 15.
void button(Button&,Point,const Theme&,const Drawing&); // 7B8A0, kind 10.
void input(Input&,Point,const Theme&,const Drawing&); // 7C9F0, kind 11. Validation is local and retained.
void key_bind(KeyBind&,Point,const Theme&,const Drawing&); // 7CDFC, kind 13.
void color_select(ColorSelect&,Point,const Theme&,const Drawing&); // 7BDA4, kind 14.
float measure_button_lines(const char16_t*,float,std::int32_t*,const Drawing&); // 81DA0.
void radio(Radio&,Point,const Theme&,const Drawing&); // 7D674, kind 8.
void tabs(Tabs&,Point,const Theme&,const Drawing&); // 7E694, kind 4.
void dropdown(Dropdown&,Point,const Theme&,const Drawing&); // 7C1E8, kind 12.
void popup_layout(Point,float,std::int32_t,std::int16_t&,std::int16_t&,std::int16_t&,const Theme&); // 778E4.
struct WindowStatus {
    std::uint32_t current_generation,displayed_generation;
    const char16_t*const* translations;
    std::uint8_t primary_enabled,secondary_enabled,reserved[6];
    std::uint32_t primary_bytes,secondary_bytes;
    char16_t primary[256],secondary[512];
};
static_assert(sizeof(WindowStatus)==0x620 && offsetof(WindowStatus,primary)==0x20);
struct Synchronization {void* user;void(*enter)(void*);void(*leave)(void*);};
// Bind an existing CRITICAL_SECTION; caller owns its initialized lifetime.
Synchronization windows_synchronization(void*) noexcept;
void set_status(WindowStatus&,const char16_t*,std::uint64_t); // AB010.
void status_line(Window&,const char16_t*,std::uint32_t,const Theme&,const Drawing&); // 77A18.
void window(Window&,Point,const Theme&,const Drawing&,WindowStatus&,const Synchronization&); // 7D170, kind 0.
void render(Node*,Point,const Theme&,const Drawing&,WindowStatus&,const Synchronization&); // 81EEC, all original kinds.
void release_nodes(Node*&,const font::RasterMemory&); // 9CDE8, allocation list, not child tree.
struct GeometryBinding {geometry::Buffers* buffers;font::FontCache* cache;geometry::TextScratch* scratch;const geometry::LineTextures* lines;};
Drawing geometry_drawing(GeometryBinding&) noexcept;
}
