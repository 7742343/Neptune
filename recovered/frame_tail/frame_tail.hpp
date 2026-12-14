#pragma once
#include "../web_radar_producer/web_radar_producer.hpp"
#include "../business_read_cycle/post_read_preamble.hpp"
#include "../business_read_cycle/selected_projection.hpp"
#include "../selected_task_advance/selected_task_advance.hpp"
#include "../config_defaults/config_controller.hpp"
#include "../peripheral_reads/peripheral_reads.hpp"
#include "../ui_frame/ui_frame.hpp"
#include <cstring>
#include <span>
namespace neptune::frame_tail {
using Tracked=identity_task_advance::Tracked;
using Point=draw::Point;
struct Drag {std::uint8_t hover,down,active,padding[5];Point anchor;};
static_assert(sizeof(Drag)==16);
struct Rank {
    std::array<Tracked*,2020> slots{}; //2CA500
    std::int32_t selected_team=-1;std::uint32_t count=0;std::int32_t compression=0; //2CE420/4/8
    Point offset{}; //2CE430
    std::array<Tracked*,2020> visible{}; //2CE440
    Drag remote{},local{}; //2D2360/70
    std::uint8_t remote_click=0,local_click=0; //2D2380/1
};
struct Colors {
    const float& icon_height; //2C3E60
    std::span<const std::uint32_t,4> special; //2C3E74..80: live subrange of actor colors
};
struct DiagnosticCounts {
    const std::int32_t& auxiliary; //2A6D90
    const std::int32_t& secondary_extra; //2A6F40
    const std::uint32_t& spatial; //2A6F80
    const std::int32_t& cluster_a;const std::int32_t& cluster_b; //2A6FF8/FC
    const std::uint32_t& reference; //2A6EB4
};
// RECT uses LONG while the existing UI viewport uses int32_t[4]. Both retain
// the original four 32-bit fields. Read the live object representation instead
// of type-punning unrelated C++ types or storing a private rectangle snapshot.
struct RectangleView {
    struct Coordinate {
        const void* storage;
        operator std::int32_t() const noexcept {
            std::int32_t value;std::memcpy(&value,storage,sizeof(value));return value;
        }
    };
    Coordinate left,top,right,bottom;
    RectangleView(const RECT& r) noexcept:left{&r.left},top{&r.top},right{&r.right},bottom{&r.bottom}{
        static_assert(sizeof(LONG)==sizeof(std::int32_t));
    }
    RectangleView(const std::int32_t (&r)[4]) noexcept:left{r},top{r+1},right{r+2},bottom{r+3}{}
};
struct Shared {
    const std::int32_t& language;const std::uint8_t& diagnostic; //28EFF4/1
    const std::uint8_t& rank_blocked; //287681
    const std::uint8_t local_marks_enabled; //local capability from the actual initialized table, not291B94
    const std::uint8_t& device_connected; //28DC92
    const std::uint16_t& total_players; //20AD44
    const std::uint8_t& peer_user_count; //296942, existing sharing byte
    RectangleView target_rectangle; //2E8794
    RectangleView client_rectangle; //2E87C0
    const float& target_scale_x;const float& target_scale_y; //2E87B8/BC
};
struct Api {
    void* user;
    bool(*cursor)(void*,ui::frame::PointI*); //GetCursorPos; return is ignored, as original
    float(*measure)(void*,float,const char16_t*,std::uint64_t,bool); //A2D1C
    ui::Synchronization flags_lock; //original 28F0E0, live critical section
    const font::RasterMemory& memory;
    std::int32_t(*persist_marks)(void*)=nullptr; // local policy; invoked under flags_lock
};
struct Context {
    Rank& rank;draw::Frames& draw;const render_metrics::State& metrics;const ui::Theme& theme;
    config::Controller& configuration;position_sharing::State& sharing;
    identity_task_advance::State& identities;object_task_reset::State& identity_cache;
    frame_reads::State& frame;read_tasks::State& tasks;object_task_stages::StateView world;
    business_read_cycle::ActorSelectionState& selection;
    business_read_cycle::SelectedProjectionState& selected_projection;
    business_read_cycle::BoneState& bones;business_read_cycle::BusinessHotkeyState& hotkeys;
    const frame_results::Outputs& camera;peripheral_reads::State& peripheral;
    ui::interaction::Runtime& interaction;ui::interaction::Keys& keys;ui::WindowStatus& status;
    remaining_task_stages::SelectedState& selected;const selected_task_advance::State& selected_advance;
    const classification_tables::Catalog& catalog;web_radar::State& radar;
    Colors colors;DiagnosticCounts counts;Shared shared;const Api& api;
};
// Actual original text resources; rva identifies data, never executable code.
const char16_t* resource(std::uint32_t);
void collect_first(Context&,Tracked&); //3368C
void collect_collisions(Context&,Tracked&); //33790
void draw_row(Context&,Point,Tracked&); //3BEC8
void draw_cursor(Context&,Point); //3CA74
bool header_hit(Point,Point,Point,float); //3CBEC
void row_click(Context&,Point,Point,float,Point,Point); //3CC38
// Original local AccountFlag mutation only. Deliberately omits 1C5C0 remote queue.
void set_local_flag(Context&,std::uint32_t,std::uint8_t,std::uint16_t); //local1A440/1A560
void diagnostic(Context&); //67199..67311 + AAE98
void draw_rank(Context&,float incoming_half); //67311..6821C
void draw_status(Context&,const business_read_cycle::PostReadGate&); //6821C..68BBD
// Full [6715C,68BC2). incoming_half is the incoming XMM13 scalar, not state.
// Existing PeerView is not copied/produced here: no original instruction writes it.
void finish(Context&,const business_read_cycle::PostReadGate&,float incoming_half);
}
