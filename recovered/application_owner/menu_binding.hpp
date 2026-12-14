#pragma once
#include "application_owner.hpp"
#include "../position_sharing_status/position_sharing_status.hpp"

namespace neptune::application {
// Process-lifetime menu adapter. The radar action is the local/LAN 77380
// consumer, NOT the removed original-server coordinate-sharing worker.
// Source and application outlive this object; it outlives the renderer.
class MenuBinding {
    Owner& application_;
    position_sharing::UiSource& sharing_;
    position_sharing::UiState sharing_ui_{};
    static void* resolve(void*,std::uint32_t,std::size_t);
    static void toggle(void*);
public:
    MenuBinding(Owner&,position_sharing::UiSource&);
    MenuBinding(const MenuBinding&)=delete;
    MenuBinding& operator=(const MenuBinding&)=delete;
    void bind(render_runtime::Boundaries&) noexcept;
    void refresh_sharing_status();
    void* field(std::uint32_t,std::size_t) noexcept;
    const position_sharing::UiState& sharing_ui()const noexcept{return sharing_ui_;}
};
}
