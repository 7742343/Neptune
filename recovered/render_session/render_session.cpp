#include "render_session.hpp"
#include "../resource_core/texture_lifetime.hpp"
#include <exception>
#include <new>
#include <cstring>
#include <xmmintrin.h>

namespace neptune::render_session {
namespace {
void failure(void* p,std::uint8_t code,std::uint32_t detail) {
    report(*static_cast<Initialization*>(p),code,detail);
}
}
void report(Initialization& s,std::uint8_t code,std::uint32_t detail) {
    if(s.status==0) { s.status=code; SetEvent(s.event); }
    if(code!=1) { s.fatal(s.user,code,detail); std::terminate(); }
}
bool finish_local_startup(Initialization& s,std::uint8_t& pending,
                          std::uint8_t capture_blocked,std::uint8_t& shown){
    if(!pending||!s.local_ready.load(std::memory_order_seq_cst)||capture_blocked)return false;
    SetEvent(s.event);
    shown=1;
    pending=0;
    return true;
}
System windows_system() noexcept {
    return {render_window::windows_system(),display::windows_system(),
        graphics::windows_system(),display::windows_threads(),SetThreadExecutionState};
}
display::RectangleSource Inputs::current_rectangle() const noexcept {
    auto source=live_rectangle?*live_rectangle:rectangle;
    if(live_vmm)source.handle=reinterpret_cast<void*>(*live_vmm);
    return source;
}
RECT startup_rectangle(const RECT& monitor,float row_height){
    const auto center=[](LONG first,LONG second){
        const auto bits=static_cast<std::uint32_t>(first)+static_cast<std::uint32_t>(second);
        std::int32_t sum;std::memcpy(&sum,&bits,4);
        return _mm_cvtss_f32(_mm_mul_ss(_mm_cvtsi32_ss(_mm_setzero_ps(),sum),_mm_set_ss(0.5f)));
    };
    const auto convert=[](float value){return _mm_cvttss_si32(_mm_set_ss(value));};
    const float x=center(monitor.left,monitor.right),y=center(monitor.top,monitor.bottom);
    const float width=row_height*18.5f,height=row_height*7.0f;
    return {convert(frame::floor(x-width)),convert(frame::floor(y-height)),
            convert(frame::ceiling(width+x)),convert(frame::ceiling(height+y))};
}
State::State(const font::RasterMemory& m,resource_core::FailurePolicy& f)
    :memory(m),failures(f),allocator(f),atlas(device,allocator),
     fonts{nullptr,nullptr,staging,m,&atlas},drawing{&geometry,&fonts,&scratch,&lines} {
    geometry.path=path;
}
void release_window(State& s,ui::menu::Menu& menu,Initialization& init,const System& api) {
    ui::release_nodes(menu.root,s.memory); // 9CDE8, allocation chain, not child tree.
    auto* slots=reinterpret_cast<resource_core::TextureSlot*>(s.textures);
    resource_core::release_texture_slots(slots,s.memory);
    s.textures=nullptr;
    graphics::release(s.device,s.geometry,s.allocator,s.memory);
    render_window::close(s.window,api.window,{&init,failure});
    font::release_groups(s.groups,s.memory);
    font::release_raster(s.raster,s.memory);
    s.fonts.groups=s.groups;s.fonts.font=s.raster;
}
namespace {
resource_core::PngLoadSummary rebuild_bound(State& s,ui::menu::Menu& menu,settings::State& settings,
    render_options::State& options,display::Producer& producer,Initialization& init,
    const Inputs& input,const System& api,ui::interaction::Runtime* interaction,ui::WindowStatus* status) {
    api.execution_state(ES_CONTINUOUS);
    if(settings.producer_mode==2) { display::stop(producer,api.threads);settings.producer_mode=0; }
    if(interaction){
        interaction->capture.remote_active=0;interaction->capture.local_active=0;
        interaction->capture.remote_owner=nullptr;interaction->capture.local_owner=nullptr;
    }
    if(status)render_selection::apply_visual_settings(s.selection,settings,input.themes,input.language_lock,status->current_generation);
    else render_selection::apply_visual_settings(s.selection,settings,input.themes,input.language_lock);
    release_window(s,menu,init,api);
    render_window::register_class(s.window,api.window,{&init,failure});
    if(const auto error=display::enumerate(s.displays,api.displays,s.memory))
        report(init,static_cast<std::uint8_t>(error),0);
    options.maximum_frequency=s.displays.maximum_frequency;
    const bool startup=settings.popup_notifications!=0;
    s.startup_scale_pending=startup;
    if(startup)render_selection::initialize_startup_monitor(s.selection,s.displays,s.scale,input.startup_monitor);
    else render_selection::initialize_monitor(s.selection,options,s.displays,s.scale,
        input.current_rectangle(),input.read,{&init,failure});
    const auto& rectangle=s.scale.display_rectangle;
    render_metrics::dimensions(s.metrics,{rectangle.left,rectangle.top,rectangle.right,rectangle.bottom});
    const auto font_error=font::create_raster(s.raster,input.font.data,
        static_cast<std::uint32_t>(input.font.size),s.memory);
    if(font_error)report(init,8,static_cast<std::uint32_t>(font_error));
    font::create_groups(s.groups,s.memory);
    s.fonts.groups=s.groups;s.fonts.font=s.raster;
    render_metrics::font_heights(s.metrics,s.fonts);
    s.client_rectangle=startup?startup_rectangle(rectangle,s.metrics.line_heights[2]):rectangle;
    render_window::create(s.window,s.client_rectangle,options,api.window,{&init,failure},startup);
    if(!graphics::initialize(s.device,s.window.handle,s.client_rectangle,input.shaders,api.graphics,
        s.geometry,s.memory,s.lines,s.staging,s.atlas,s.arcs)) report(init,9,0);
    resource_core::PngLoadSummary loaded{};
    if(!startup){
    resource_core::TextureSlot* slots=nullptr;
    resource_core::create_texture_slots(slots,s.memory);
    // Establish the trivial array object's lifetime without altering A8A8C's
    // zeroed 0x7000 allocation or introducing a second consumer table.
    s.textures=::new(static_cast<void*>(slots)) resource_core::TextureIndex::Slots;
    resource_core::TextureIndex index(s.failures,*s.textures);
    resource_core::ReconstructedPngDecoder decoder;
    const auto archive=resource_core::AssertsArchive::parse(input.png_archive,s.failures);
    loaded=resource_core::load_png_entries(archive,index,decoder,s.atlas,s.failures);
    }
    report(init,1,0);
    api.execution_state(ES_CONTINUOUS|ES_DISPLAY_REQUIRED|ES_SYSTEM_REQUIRED);
    render_selection::bind_theme(menu.theme,s.selection,settings,s.metrics,s.client_rectangle);
    menu.center={s.metrics.half_width,s.metrics.half_height};
    menu.drawing=ui::geometry_drawing(s.drawing);menu.memory=s.memory;
    // Account controls are removed; startup messages still use the original
    // font, theme, input and D3D owner. Build the business menu after discovery.
    if(!startup)ui::menu::build(menu);
    return loaded;
}
}
resource_core::PngLoadSummary rebuild(State& s,ui::menu::Menu& menu,settings::State& settings,
    render_options::State& options,display::Producer& producer,Initialization& init,
    const Inputs& input,const System& api){return rebuild_bound(s,menu,settings,options,producer,init,input,api,nullptr,nullptr);}
resource_core::PngLoadSummary rebuild(State& s,ui::menu::Menu& menu,settings::State& settings,
    render_options::State& options,display::Producer& producer,Initialization& init,
    const Inputs& input,const System& api,ui::interaction::Runtime& interaction,ui::WindowStatus& status){return rebuild_bound(s,menu,settings,options,producer,init,input,api,&interaction,&status);}
void release_retained(State& s) {
    font::release_text_scratch(s.scratch.glyphs,s.memory);
    s.scratch.capacity=0;
    if(s.geometry.normals) {
        s.memory.release(s.memory.user,s.geometry.normals);
        s.geometry.normals=nullptr;s.geometry.normal_capacity=0;
    }
    for(auto& monitor:s.displays.monitors)if(monitor.name) {
        s.memory.release(s.memory.user,monitor.name);monitor.name=nullptr;
    }
}
void* menu_field(State& s,std::uint32_t rva,std::size_t width) noexcept {
    if(rva==0x2e82c0&&width<=sizeof(s.selection.theme_names))return s.selection.theme_names.data();
    if(rva==0x2e8768&&width<=sizeof(s.selection.monitor_names))return s.selection.monitor_names.data();
    if(rva==0x2e8788&&width<=sizeof(s.displays.count))return &s.displays.count;
    if(rva==0x2e8e88&&width<=4)return &s.metrics.font_sizes[2];
    if(rva==0x2e8e8c&&width<=4)return &s.metrics.font_sizes[3];
    return nullptr;
}
void begin_frame(State& s,ui::menu::Menu& menu,const frame::CounterApi& clock) {
    frame::begin(s.geometry,s.clock,clock);
    s.scratch.now=s.clock.now;s.scratch.clock_divisor=s.clock.divisor;
    menu.theme.now=s.clock.now;menu.theme.clock_divisor=s.clock.divisor;
}
render_tail::Result end_frame(State& s,const render_options::State& options,bool draw_flag,
    const frame::CounterApi& clock,const render_tail::System& present,bool startup) {
    graphics::submit(s.device,s.geometry,{bool(options.transparent),draw_flag,startup});
    frame::end(s.fps,s.clock.divisor,clock);
    s.pacing.completed=s.fps.completed;
    s.pacing.fps_limit=options.fps_limit;s.pacing.maximum_frequency=options.maximum_frequency;
    return render_tail::present_and_pace(s.pacing,present);
}
}
