#pragma once
#include <cstddef>
#include <cstdint>

namespace neptune::text {
enum Flag : std::uint32_t {
    zero=1,left=2,plus=4,space=8,alternate=0x10,upper=0x20,
    character=0x40,short_integer=0x80,long_integer=0x100,
    long_long=0x200,precision_set=0x400
};
// Reconstructed original UTF-16 formatter, not the system printf dialect.
// Caller owns the output capacity, valid terminated strings and argument data.
// Each argument occupies one 8-byte Windows x64 slot. v2 is two inline floats;
// v/v3/v4 contain a pointer to 3/3/4 floats. s and S are UTF-16 and signed bytes.
std::uint32_t format(char16_t*,const char16_t*,const std::uint64_t*); // B0CD8
std::uint32_t decimal(const char16_t*&); // AC4F4
std::size_t reverse(char16_t*,std::size_t,const char16_t*,std::size_t,std::uint32_t,std::uint32_t); // AC444
std::size_t unsigned32(char16_t*,std::size_t,std::uint32_t,bool,std::uint32_t,std::uint32_t,std::uint32_t,std::uint32_t); // AC0B8
std::size_t unsigned64(char16_t*,std::size_t,std::uint64_t,bool,std::uint32_t,std::uint32_t,std::uint32_t,std::uint32_t); // AC290
// Supported finite precision is 0..41. Larger original precisions index beyond
// the recovered ten-entry power table; they are not a defined formatting API.
std::size_t floating(char16_t*,std::size_t,double,std::uint32_t,std::uint32_t,std::uint32_t); // ABA88
}
