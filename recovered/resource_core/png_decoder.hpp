#pragma once
#include "resource_core.hpp"

namespace neptune::resource_core {

// Recovered PNG chunk/filter/pixel/Adam7 behavior of RVAs 0xaf8c0..0xb03c0.
// Uses vendored upstream miniz v1.14 for the identified tinfl dependency;
// the original author's exact source/version is not claimed. See PNG_CONTRACT.md.
class ReconstructedPngDecoder final : public PngDecoder {
public:
    bool decode_rgba8(ByteView png, DecodedRgba& decoded) override;
    const std::string& last_error() const noexcept { return error_; }
private:
    std::string error_;
};

} // namespace neptune::resource_core
