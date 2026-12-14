#pragma once
#include <cstddef>
#include <cstdint>

namespace neptune::text_ansi {
enum Flag : std::uint32_t {
    zero=1,left=2,plus=4,space=8,alternate=0x10,upper=0x20,
    character=0x40,short_integer=0x80,long_integer=0x100,
    long_long=0x200,precision_set=0x400
};
// Original byte formatter, not the system printf dialect. Caller provides the
// output capacity, terminated inputs and one 8-byte Windows x64 slot per value.
// s: zero-terminated bytes; S: UTF-16 truncated to low bytes; e: complemented
// bytes ending at 0xff. v2: two inline floats; v/v3/v4: pointer to 3/3/4 floats.
std::uint32_t format(char*,const char*,const std::uint64_t*); // B045C
std::uint32_t decimal(const char*&); // AB798
std::size_t reverse(char*,std::size_t,const char*,std::size_t,std::uint32_t,std::uint32_t); // AC380
std::size_t unsigned32(char*,std::size_t,std::uint32_t,bool,std::uint32_t,std::uint32_t,std::uint32_t,std::uint32_t); // ABFD8 + ABD6C
std::size_t unsigned64(char*,std::size_t,std::uint64_t,bool,std::uint32_t,std::uint32_t,std::uint32_t,std::uint32_t); // AC1A8 + ABD6C
// Original finite precision domain 0..41; beyond it the native routine indexes
// outside the recovered power table. Integer bases are 2,8,10,16.
std::size_t floating(char*,std::size_t,double,std::uint32_t,std::uint32_t,std::uint32_t); // AB7C0
}
