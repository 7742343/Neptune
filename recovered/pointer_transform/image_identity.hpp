#pragma once
#include "pointer_transform.hpp"

namespace neptune::pointer_transform {
bool sha256_bytes(const std::uint8_t*,std::size_t,std::array<std::uint8_t,32>&);
// Matching local reference: challenge_sampler.verify_current_image, lines
// 144..214. Hash [0, e_lfanew+24+SizeOfOptionalHeader+NumberOfSections*40),
// not SizeOfHeaders or the first page. Identity is derived from target bytes.
Status read_image_identity(const Reader&,std::uint64_t base,ImageIdentity&,
                           std::size_t* hashed_bytes=nullptr);
}
