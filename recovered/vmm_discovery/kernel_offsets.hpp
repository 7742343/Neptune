#pragma once
#include <array>
#include <cstdint>
namespace neptune::vmm_discovery {
// Original globals 5EB358..5EB37C and 5EB144. Field identities remain tied to
// original consumer slots, rather than guessed Windows structure names.
struct KernelOffsets {
    std::array<std::uint32_t,10> fields;
    std::uint32_t extra_144;
};
// C9588..C9ADF uses SIGNED build comparisons. Unsupported builds leave every
// offset untouched. It does not silently install a newer version's offsets.
bool configure_kernel_offsets(KernelOffsets&,std::int32_t build) noexcept;
}
