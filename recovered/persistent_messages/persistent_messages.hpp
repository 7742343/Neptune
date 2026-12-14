#pragma once
#include <cstddef>
#include <cstdint>

namespace neptune::messages {
using Action=void(*)();
struct Node {
    char16_t* text;                 // +00
    std::uint32_t text_bytes;       // +08, includes terminator
    std::uint8_t kind;              // +0C
    std::uint8_t interaction[18];   // +0D..1E, two input sources, three controls
    std::uint8_t gap1f;             // original producer leaves padding untouched
    std::int32_t seconds;           // +20, confirmation countdown, not expiry
    std::uint32_t gap24;
    std::int64_t started;           // +28, original 100-ns clock units
    std::uint8_t confirmation;      // +30
    std::uint8_t gap31[3];
    std::int32_t choice;            // +34
    Action accept;                  // +38
    Action cancel;                  // +40
    Node* next;                     // +48, newest message first
};
static_assert(sizeof(Node)==0x50 && offsetof(Node,started)==0x28 && offsetof(Node,next)==0x48);
struct State {Node* head=nullptr;std::uint8_t active=0,exit_requested=0;};
// Aliases the application's original 2E8200 / 2E8206 bytes instead of copying
// them around an asynchronous producer. State keeps its old standalone ABI.
struct View {Node*& head;std::uint8_t& active;std::uint8_t& exit_requested;};
inline View view(State& s) noexcept{return {s.head,s.active,s.exit_requested};}
struct Api {
    void* user;
    void*(*allocate)(void*,std::size_t); // original B46F0, nonreturning on failure
    void(*release)(void*,void*);        // B4DD4
    std::int64_t(*clock)(void*);        // B270C, not Unix time
    void(*enter)(void*);               // original critical section 2E8E30
    void(*leave)(void*);
};
void enqueue(State&,const Api&,const char16_t*,std::int32_t length,std::uint8_t kind,
             std::int32_t seconds,std::uint8_t confirmation,Action accept,Action cancel,
             std::int32_t choice); // AA32C
void post(State&,const Api&,std::uint8_t kind,const char16_t*,const std::uint64_t*); // A918C
void confirm(State&,const Api&,std::int32_t seconds,Action accept,Action cancel,
             std::int32_t choice,const char16_t*,const std::uint64_t*); // A91EC
void enqueue(View,const Api&,const char16_t*,std::int32_t,std::uint8_t,
             std::int32_t,std::uint8_t,Action,Action,std::int32_t);
void post(View,const Api&,std::uint8_t,const char16_t*,const std::uint64_t*);
void confirm(View,const Api&,std::int32_t,Action,Action,std::int32_t,
             const char16_t*,const std::uint64_t*);
struct Binding {State* state;Api api;};
void post_device(void*,std::uint8_t,const char16_t*); // network-link and serial consumers
}
