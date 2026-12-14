#pragma once
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>
namespace neptune::config {
struct Bytes { const std::uint8_t* data; std::size_t size; };
// Neptune.conf records: name + >>>> + uint32_le size + payload + <<<<.
// These functions implement the parsing/rewrite bodies of B153C/B16F8,
// separated from original B4BD0/B4D04 file I/O and allocation boundaries.
bool read_record(Bytes file,std::string_view name,void* destination,
                 std::uint32_t capacity,bool exact_size);
std::vector<std::uint8_t> rewrite_record(Bytes file,std::string_view name,Bytes payload);
} // namespace neptune::config
