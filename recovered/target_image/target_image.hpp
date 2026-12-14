#pragma once
#include "../vmm_discovery/shared_data.hpp"
#include "../vmm_discovery/target_selection.hpp"
#include <array>
#include <cstdint>

namespace neptune::target_image {
struct State {
    std::uint64_t text_limit; // original 28DC48: final 32-byte window start
    std::uint64_t data_limit; // original 28DC50: final 8-byte window start
    std::uint32_t text_rva,text_size; //28DC58 / 28DC5C
    std::uint32_t data_rva,data_size; //28DC60 / 28DC64
    std::uint32_t timestamp; //28F074
};
// B19A8. Caller supplies the readable first 4096 bytes.
bool valid_header(const std::uint8_t* page) noexcept;
// 45A8. Memory.pid is the selected process 28F054, not discovery PID 5EB124.
// page is the caller-owned 4096-byte buffer originally stored at 28DC40.
// Original section-table traversal assumes all declared entries are readable;
// this function retains that precondition rather than inventing new statuses.
std::int32_t discover(State&,const vmm_discovery::Memory&,std::uint64_t image_base,std::uint8_t* page);

// Startup-owned 28DC40 page and 45A8 outputs. Selection, decoder and geometry
// use the same TargetProcess; this owner must not cache a second PID/base.
// Invoke only while the frame/geometry workers are quiescent. State retains
// the original persistent-section semantics, including on a failed retry.
class SelectedImage {
    const memory::Handle& handle_;
    const vmm_discovery::TargetProcess& target_;
public:
    State state{};
    std::array<std::uint8_t,4096> page{};
    SelectedImage(const memory::Handle& handle,const vmm_discovery::TargetProcess& target)
        :handle_(handle),target_(target){}
    SelectedImage(const SelectedImage&)=delete;
    SelectedImage& operator=(const SelectedImage&)=delete;
    std::int32_t inspect(vmm_discovery::Read);
    const vmm_discovery::TargetProcess& target()const noexcept{return target_;}
    const memory::Handle& handle()const noexcept{return handle_;}
};
}
