#include "target_candidate.hpp"
#include <cstring>

namespace neptune::vmm_discovery {
bool target_flags_match(std::uint32_t flags)noexcept{
    // Native4984..499C: all required bits, none of the exclusion bits.
    return (flags&0x04040001u)==0x04040001u&&(flags&0x0200002cu)==0;
}
bool target_name_match(const char name[16])noexcept{
    //109CB0 is case-sensitive; E7310 supplies a bounded terminated buffer.
    constexpr char expected[]="TslGame.exe";
    return std::memcmp(name,expected,sizeof(expected))==0;
}
bool target_working_set_sufficient(std::uint64_t bytes)noexcept{
    // Full original parent continuation74: boundary0x063ff000 ->0x06400000
    // (100MiB), independent of the profile+0x10 QWORD in the tested domain.
    return bytes>=0x06400000ull;
}
bool target_image_base_valid(std::uint64_t base)noexcept{
    // Original candidate38 matrix: user canonical,8-byte aligned,>=64KiB.
    return !(base&0xffff800000000007ull)&&(base&0x7fffffff0000ull);
}
bool target_replaces_previous(std::uint64_t bytes,std::uint64_t previous)noexcept{
    // Original39: strict unsigned greater; even first0 does not win over0.
    // Creation time is read only after winning, not used to break ties.
    return bytes>previous;
}
}
