#pragma once
#include "resources.hpp"
#include "startup_services.hpp"
#include "menu_binding.hpp"
#include "local_startup.hpp"
#include "../business_owner/target_session.hpp"
#include <memory>

namespace neptune::application {
// File locations, not runtime-success inputs. The isolated native consumer
// changes only these paths/registry root; it uses all the same production code.
struct LocalApplicationFiles {
    startup_local::Paths paths;
    std::filesystem::path package,vmm_directory,embree_directory;
    RegistryPaths registry;
};
enum class LocalPhase { constructed,resources,renderer,device_wait,optimization,
                        system_discovery,kernel_layout,local_storage,target_search,
                        target_prepare,active };

// Process-lifetime composition. This owner must NOT be destroyed while any
// renderer/device/radar/geometry thread exists. Native CAA4/CB08 closes the
// process; target owners alone are retired under FrameDispatch::Selection.
// This entry is still a reconstruction candidate. Device IV and local marks
// are explicit local adaptations, not recovered login/server result producers.
class LocalApplication {
    LocalApplicationFiles files_;
    const std::array<std::uint8_t,16> device_iv_;
    std::uint8_t game_type_=0;
    // Offline startup supplies the full-index state formerly published by
    // original12E90 after signature acceptance (287684 <- 1). The renderer,
    // geometry buffers and DrawIndexed count calculation stay unchanged.
    std::uint8_t draw_=1;
    std::uint8_t timing_=0,escape_=0;
    std::uint8_t rank_blocked_=0;
    std::uint8_t previous_game_type_=0;
    std::uint16_t previous_item_keys_=0;
    std::uint32_t optimization_blocker_=0,mixing_word_=0;
    float center_x_=0,center_y_=0;
    business_owner::Globals globals_;
    NativeServices platform_;
    std::unique_ptr<business_owner::Owner> business_;
    std::unique_ptr<Owner> application_;
    std::unique_ptr<Resources> resources_;
    MenuBinding menu_;
    business_owner::FrameDispatch dispatch_;
    StartupServices startup_;
    std::unique_ptr<business_owner::TargetSession> target_;
    std::atomic<LocalPhase> phase_{LocalPhase::constructed};
    void mark(LocalPhase);
    // Returns a terminal failure only after Selection has released its lock.
    // Failed partial owners stay alive with the process; never unsafe retries.
    const char16_t* prepare_target();
    [[noreturn]] void target_loop();
    [[noreturn]] void terminal(const char16_t*);
    [[noreturn]] void startup_error(StartupError);
public:
    explicit LocalApplication(LocalApplicationFiles);
    LocalApplication(const LocalApplication&)=delete;
    LocalApplication& operator=(const LocalApplication&)=delete;
    [[noreturn]] void run();
    LocalPhase phase()const noexcept{return phase_.load(std::memory_order_acquire);}
    bool retry_prompt_pending();
    Owner& owner()noexcept{return *application_;}
    business_owner::Owner& business()noexcept{return *business_;}
};
}
