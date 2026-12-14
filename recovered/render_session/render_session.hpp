#pragma once
#include "../graphics_device/graphics_device.hpp"
#include "../render_window/render_window.hpp"
#include "../render_selection/render_selection.hpp"
#include "../render_tail/render_tail.hpp"
#include "../frame_window/frame_window.hpp"
#include "../font_lifetime/font_lifetime.hpp"
#include "../ui_menu/ui_menu.hpp"
#include "../ui_interaction/ui_interaction.hpp"
#include "../resource_core/png_decoder.hpp"
#include <atomic>

namespace neptune::render_session {
// A45BC's ready event is also consumed outside the login path. Preserve it.
// fatal is the unresolved outer shutdown/error owner, never a success stub.
struct Initialization {
    std::uint8_t status = 0;
    HANDLE event = nullptr;
    void* user = nullptr;
    void (*fatal)(void*,std::uint8_t,std::uint32_t) = nullptr;
    std::atomic<std::uint8_t> local_ready{0}; //2E81F1; startup writes, render consumes.
};
void report(Initialization&,std::uint8_t,std::uint32_t);
// A564E..A5688, also preserving the outer 2E81F0 condition. Reuses event;
// capture and shown are live 2E8200/2E8204, never copied startup state.
bool finish_local_startup(Initialization&,std::uint8_t& pending,
                          std::uint8_t capture_blocked,std::uint8_t& shown);

struct System {
    render_window::System window;
    display::System displays;
    graphics::SystemApi graphics;
    display::ThreadSystem threads;
    decltype(&SetThreadExecutionState) execution_state;
};
System windows_system() noexcept;

struct Inputs {
    resource_core::ByteView font;
    resource_core::ByteView png_archive; // Local PNG-only Asserts format.
    graphics::ShaderCode shaders;
    display::RectangleSource rectangle;
    display::MemReadEx read;
    const render_selection::ThemeRecord* themes;
    ui::Synchronization language_lock;
    render_selection::StartupMonitor startup_monitor{};
    // Discovery and InitializeEx publish after the initial window is ready.
    // Optional aliases preserve those publications across Environment copies.
    display::RectangleSource* live_rectangle=nullptr;
    const std::uintptr_t* live_vmm=nullptr;
    display::RectangleSource current_rectangle() const noexcept;
};

// The A461C render owner. No original image, executable bytes, login callback,
// network server, test input provider or synthetic device lives in this type.
struct State {
    font::RasterMemory memory;
    resource_core::FailurePolicy& failures;
    resource_core::BitmapAtlasAllocator allocator;
    graphics::State device{};
    graphics::AtlasView atlas;
    render_window::Window window{};
    display::State displays{};
    display::ScaleState scale{};
    RECT client_rectangle{}; // 2E87C0, distinct from monitor RECT 2E8794.
    bool startup_scale_pending=false; // A4A93 -> A55F4, until target I/O is ready.
    render_selection::State selection{};
    render_metrics::State metrics{};
    graphics::ArcTables arcs{};
    geometry::Buffers geometry{};
    geometry::Point path[1440]{};
    geometry::LineTextures lines{};
    std::uint32_t staging[1024]{};
    font::RasterContext* raster = nullptr;
    font::FontGroup* groups = nullptr;
    font::FontCache fonts;
    geometry::TextScratch scratch{}; // 2E7F40: survives rebuild.
    resource_core::TextureIndex::Slots* textures = nullptr; // 2E7F38.
    ui::GeometryBinding drawing;
    frame::FrameClock clock{};
    frame::FpsCounter fps{};
    render_tail::State pacing{};

    State(const font::RasterMemory&,resource_core::FailurePolicy&);
    State(const State&) = delete;
    State& operator=(const State&) = delete;
};

// A4D04..A4DD6; exact float arithmetic, ROUNDPS and CVTTSS2SI semantics.
RECT startup_rectangle(const RECT& monitor,float row_height);

// Local branch of A471C..A5339, assembled from recovered consumers. The caller
// must supply actual menu field/action bindings and real target-memory reader.
// Returned count concerns PNGs only; no remote credential branch is invoked.
resource_core::PngLoadSummary rebuild(State&,ui::menu::Menu&,settings::State&,
    render_options::State&,display::Producer&,Initialization&,const Inputs&,const System&);
// Same release/rebuild algorithm with original shared capture reset and language
// revision bound to live UI owners. Producer stop precedes both resets.
resource_core::PngLoadSummary rebuild(State&,ui::menu::Menu&,settings::State&,
    render_options::State&,display::Producer&,Initialization&,const Inputs&,const System&,
    ui::interaction::Runtime&,ui::WindowStatus&);

// Original rebuild release order; intentionally retains text scratch and
// monitor-name allocations. This is not a substitute for complete CAA4 exit.
void release_window(State&,ui::menu::Menu&,Initialization&,const System&);
// Explicit final ownership cleanup for the reconstructed caller, not a claim
// that the still-unresolved original termination wrapper has been recovered.
void release_retained(State&);
// Bind original UI fields directly to this owner, never to a stale selection
// snapshot left over from the pre-integration component tests.
void* menu_field(State&,std::uint32_t rva,std::size_t width) noexcept;
void begin_frame(State&,ui::menu::Menu&,const frame::CounterApi&);
render_tail::Result end_frame(State&,const render_options::State&,bool draw_flag,
    const frame::CounterApi&,const render_tail::System&,bool startup=false);
}
