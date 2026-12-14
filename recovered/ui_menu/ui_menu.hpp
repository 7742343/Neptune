#pragma once
#include "../ui_construction/ui_construction.hpp"
#include <cstring>
namespace neptune::ui::menu {
// Required live business callbacks, not placeholder implementations. The caller
// must bind these to the recovered local consumers before calling build().
struct Actions {
    void(*reset_esp)();void(*reset_ar)();void(*reset_items)();void(*reset_advanced)();
    void(*load_presets)();void(*import_presets)();void(*export_presets)();
    void(*device_connect)();void(*device_test_move)();void(*sharing_toggle)();
};
struct Validators {
    std::uint8_t(*resolution)(const char16_t*);
    std::uint8_t(*ipv4)(const char16_t*);
    std::uint8_t(*port)(const char16_t*);
    std::uint8_t(*uuid)(const char16_t*);
    std::uint8_t(*sharing_address)(const char16_t*);
};
struct Bindings {
    void* user;
    // RVAs are stable field identifiers only. Return actual reconstructed state,
    // not memory in an original EXE. Aliased fields must share storage.
    void*(*resolve)(void*,std::uint32_t rva,std::size_t minimum_width);
};
struct Menu {
    Node* root;Node* tail;
    Theme theme;Point center;
    Drawing drawing;font::RasterMemory memory;Bindings bindings;
    Actions actions;Validators validators;
    Node* allocate(std::size_t n){return static_cast<Node*>(memory.allocate(memory.user,n));}
    template<class T>T* bind(std::uint32_t rva){return static_cast<T*>(bindings.resolve(bindings.user,rva,sizeof(T)));}
};
template<class T>T& as(Node* n){return *reinterpret_cast<T*>(n);}
template<class T>T field(const Node* n,std::size_t offset){T value;std::memcpy(&value,reinterpret_cast<const std::uint8_t*>(n)+offset,sizeof(T));return value;}
void build(Menu&);
void esp_page(Menu&,Node*);
void ar_page(Menu&,Node*);
void items_page(Menu&,Node*);
void advanced_page(Menu&,Node*);
void device_panel(Menu&,Point,Point,Node*,Node*,char);
}
