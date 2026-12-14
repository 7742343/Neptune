#pragma once
#include "pointer_transform.hpp"

namespace neptune::pointer_transform {
struct BuildAnchor {std::uint32_t rva,size;std::array<std::uint8_t,32> sha256;};
struct BuildIdentityProfile {
    std::uint32_t size,timestamp;std::array<std::uint8_t,32> headers;
    std::array<BuildAnchor,4> anchors;
};
const BuildIdentityProfile& current_build_identity()noexcept;
// Matching-version reference policy: exact header, or the SAME timestamp/size
// with all four full fingerprints in unique RX sections. Never a new-build
// resolver, native-code execution, target-ready override, or retry policy.
Status verify_build_identity(const Reader&,const ImageIdentity&,const BuildIdentityProfile&);
}
