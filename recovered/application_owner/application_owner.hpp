#pragma once
#include "../render_runtime/render_runtime.hpp"
#include "../device_runtime/device_runtime.hpp"
#include "../startup_local/startup_local.hpp"
#include "../vmm_startup/vmm_startup.hpp"
#include "../vmm_optimization/vmm_optimization.hpp"
#include "../vmm_discovery/runtime_binding.hpp"
#include "../vmm_discovery/process_layout.hpp"
#include "../vmm_discovery/target_selection.hpp"
#include "../pointer_transform/vmm_binding.hpp"
#include "../live_bindings/radar_read_binding.hpp"
#include "../startup_business/startup_business.hpp"
#include "../target_image/target_image.hpp"
#include <optional>
#include <string>

namespace neptune::application {
// Required platform/resource interfaces. No default emulated device, account,
// original-image callback or always-success producer is supplied.
struct Services {
    font::RasterMemory memory;
    resource_core::FailurePolicy& failures;
    config::FileApi files;
    recovered::StartupEnvironment registry;
    messages::Api messages;
    notifications::MemoryApi notices;
    const std::array<std::uint8_t,16>& device_iv;
    std::int64_t ticks_per_ms;
    devices::host_info::Api host;
    recovered::ProcessLookupEnvironment processes;
    // Native bootstrap and application CAA4 must share one shutdown-once word.
    // Isolated component owners may retain their existing private word.
    std::atomic<std::uint64_t>* shutdown_flags=nullptr;
};
struct BusinessOwners {
    render_runtime::Shared render;
    frame_reads::State& reads;
    startup_business::Storage& local;
    object_names::Cache& mode1_names;
    std::uint8_t* sharing_configuration=nullptr; // actual29F860, first0x1c bytes only
};

// Stable process-lifetime assembly of the recovered native owners. This is a
// library, not an invented WinMain or a substitute for unfinished discovery /
// the mandatory real 54A28 producer. Keep it alive through every worker's exit.
class Owner {
private:
    Services services_;
    BusinessOwners business_;
    std::string directory_;
    std::atomic<std::uint64_t> owned_shutdown_flags_{0};
public:
    settings::State settings{};
    startup_local::LanguageNames language_names{};
    startup_local::Font font;
    render_options::State options{};
    config::Controller configuration{};
    render_session::State session;
    render_session::Initialization initialization{};
    ui::menu::Menu menu{};
    display::Producer producer{};
    producer::TimingCounters timing_counters{};
    producer::TimingView timing; //2876B8/2876B0/209010 bind business.reads.time
    draw::Frames frames{};
    object_names::Cache& mode1_names;
    object_names::Cache mode2_names{};
    notifications::State notices{};
    ui::interaction::Keys keys;
    ui::interaction::Runtime interaction{};
    ui::WindowStatus status{};
    peripheral_reads::State peripheral{};
    peripheral_results::State peripheral_results{};
    memory::Scatter inactive_scatter{};
    std::uint32_t peripheral_pid=0;
    memory::Handle vmm=0;
    float vmm_speed=0; //28F050, the one original benchmark output, not a Boolean option
    vmm_discovery::InitializationState system_discovery{};
    vmm_discovery::KernelIdentity kernel_identity{};
    vmm_discovery::ProcessLayout process_layout{};
    vmm_discovery::EncodedProcessFields process_fields{}; //5EB134/138/13C/140
    vmm_discovery::TargetProcess target{};
    target_image::SelectedImage image;
    messages::Node* message_head=nullptr;
    std::atomic<std::uint64_t>& shutdown_flags;
    recovered::Win32ShutdownOwner shutdown;
    web_radar::State radar;
private:
    config::LocalStore store_;
    config::ControllerEnvironment configuration_api_;
    devices::native_runtime::Owner devices_;
    web_radar::Runtime radar_runtime_;
    live_bindings::RadarReads radar_reads_;
    vmm_startup::Owner vmm_startup_;
    std::optional<render_runtime::Runtime> renderer_;
    bool startup_event_owned_=false;
    static bool read(void*,const char*,void*,std::uint32_t,bool);
    static bool write(void*,const char*,const void*,std::uint32_t);
    static bool erase(void*,const char*);
    static void toast(void*,const char16_t*,const std::uint64_t*,std::uint32_t);
    static void message(void*,std::uint8_t,const char16_t*);
    static void notify(void*,const char16_t*);
public:
    Owner(const Services&,BusinessOwners,std::string data_directory);
    ~Owner(); // All workers must have exited before their owners are destroyed.
    Owner(const Owner&)=delete;
    Owner& operator=(const Owner&)=delete;
    Owner(Owner&&)=delete;
    Owner& operator=(Owner&&)=delete;
    messages::View message_view() noexcept;
    notifications::View notification_view() noexcept;
    render_runtime::Owners render_owners() noexcept;
    const config::ControllerEnvironment& configuration_api() const noexcept{return configuration_api_;}
    devices::native_runtime::Owner& devices() noexcept{return devices_;}
    web_radar::Runtime& web_radar_runtime() noexcept{return radar_runtime_;}
    vmm_startup::Owner& device_startup() noexcept{return vmm_startup_;}
    bool radar_owner_shared() const noexcept{
        return radar_reads_.same_owner()&&radar_runtime_.uses_active(session.pacing.active);
    }
    // Original local language/font/options sequence only. Config registration,
    // protected discovery and startup thread ordering remain explicit callers.
    startup_local::FontStatus initialize_local(startup_core::ByteView packaged_font={});
    // E2D0/E30F/E314..E4B0, before constructing/starting the renderer. The
    // original device and saved-radar workers are real and may outlive this
    // call. Does not wait for a fake device or publish business readiness.
    void initialize_auxiliaries(std::uint8_t& previous_game_type);
    // E103..E133: the same auto-reset 2E81E8 is used by A45BC and A564E.
    void create_startup_event();
    // Local continuation only: 1A38C -> 1C63C -> 2E81F1=1 -> second wait.
    // Crash-handler setup belongs before this call; account/upload code does not.
    std::uint32_t initialize_business_and_wait();
    // Complete synchronous E920C; 0/1/2 retains its original result meaning.
    // Diagnostic consumers are supplied by actual startup, never a fake device.
    std::uint32_t optimize_device(void* notice_user,
        void(*sampling_notice)(void*,vmm_sampling::Notice,std::uint32_t,std::uint32_t),
        void(*optimization_notice)(void*,vmm_optimization::Notice,double,std::uint32_t));
    // The render input owns the rectangle source; no second permanent copy.
    // keyboard/cursor/ready bind the same fields used by the actual reader.
    vmm_discovery::InitializationView discovery_view(display::RectangleSource&,
        const char* basename,const std::uint32_t& mixing_word) noexcept;
    std::int32_t discover_system(display::RectangleSource&,const char* basename,
        const std::uint32_t& mixing_word,
        vmm_discovery::InitializationEnvironment);
    // Local replacement for server-provided layout data, using exact kernel
    // identity and the original live VMM handle. No build-number guessing.
    // Startup supplies the same mixing word used by the process consumers.
    vmm_discovery::LayoutStatus discover_process_fields(std::uint32_t mixing_word);
    // Startup-only transaction, with frame/geometry workers quiescent. Real
    // original VMM exports and previously discovered kernel layout required.
    // Does not publish render/game readiness or start any worker.
    vmm_discovery::TargetSelectionStatus select_target_once(std::uint32_t mixing_word,
        void* notice_user,void(*refresh_failure)(void*,std::uint64_t));
    pointer_transform::TargetView target_view() const noexcept;
    // Original45A8 after successful target selection; preserves all -1..-5
    // statuses and persistent section outputs. Does not start workers or
    // publish game/render readiness. Uses the designated original VMM reader.
    std::int32_t discover_target_image();
    // Original exports and resources are required; startup deliberately runs
    // before InitializeEx. A business-mode construction still requires VMM.
    // target_source() is the live rectangle owner passed to discover_system.
    // Does not start a thread or relax any target-memory failure.
    render_runtime::Runtime& construct_renderer(render_runtime::Environment);
    // E536..E56E: actual A461C worker, close its handle, then consume the first
    // shared auto-reset event. Inspect initialization.status after this wait.
    std::uint32_t start_renderer_and_wait();
    render_runtime::Runtime* renderer() noexcept{return renderer_?&*renderer_:nullptr;}
};
}
