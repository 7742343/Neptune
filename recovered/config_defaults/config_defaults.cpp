#include "config_defaults.hpp"
#include <cstring>
#include <stdexcept>
#include <smmintrin.h>

namespace neptune::config {
std::uint8_t* Storage::at(std::uint32_t rva) {
    if (rva>=0x2a60e0u && rva<0x2a6381u) return values.data()+rva-0x2a60e0u;
    if (rva>=0x29f860u && rva<0x29f87cu) return sharing_data()+rva-0x29f860u;
    throw std::out_of_range("recovered config field");
}
namespace {
float float_from_bits(std::uint32_t bits) {
    float value; std::memcpy(&value,&bits,sizeof(value)); return value;
}
std::uint16_t truncate_low16(float value) {
    return static_cast<std::uint16_t>(_mm_cvttss_si32(_mm_set_ss(value)));
}
std::uint16_t nearest_low16(float value) {
    const auto v=_mm_set_ss(value);
    return static_cast<std::uint16_t>(_mm_cvttss_si32(
        _mm_round_ss(v,v,_MM_FROUND_TO_NEAREST_INT|_MM_FROUND_NO_EXC)));
}
std::uint16_t pack_three_reads(std::uint32_t hi, std::uint32_t mid, std::uint32_t lo) {
    return static_cast<std::uint16_t>(
        (((hi>>16)&255u)*31u/255u) |
        ((((mid>>8)&255u)*63u/255u)<<5) |
        (((lo&255u)*31u/255u)<<11));
}
}

// Complete original native function [0x9fcbc,0x9ff52).
std::uint32_t reset_advanced(Storage& s, const Inputs& in) {
    const bool preserve_sharing = s.sharing_data()[6] != 0;
    s.put<4>(0x2a627eu,0xbfu); // 0x9fd09
    s.put<2>(0x2a628cu,0xbfu); // 0x9fd17
    s.put<8>(0x2a6290u,0x0005000500020005ull); // constant data 0x1e7d80; 0x9fd1e
    s.put<8>(0x2a6298u,0x0002000200020002ull);
    s.put<1>(0x2a627cu,0x1u); // 0x9fd26
    s.put<1>(0x2a6282u,0x1u); // 0x9fd37
    s.put<2>(0x2a6284u,0x0u); // 0x9fd3e
    s.put<4>(0x2a6286u,0xbf0100u); // 0x9fd46
    s.put<1>(0x2a628au,0x1u); // 0x9fd50
    s.put<1>(0x2a628eu,0x0u); // 0x9fd57
    s.put<4>(0x2a62a0u,0x60002u); // 0x9fd5e
    s.put<2>(0x2a62bau,nearest_low16(in.font_size_84 * float_from_bits(0x3fe66666u))); // 0x9fd6e
    s.put<4>(0x2a62a4u,0x50001u); // 0x9fd79
    s.put<4>(0x2a62a8u,0x5000au); // 0x9fd83
    s.put<4>(0x2a62acu,0x1010101u); // 0x9fd8d
    s.put<4>(0x2a62b0u,0x1010101u); // 0x9fd97
    s.put<4>(0x2a62b4u,0x1010101u); // 0x9fda1
    s.put<1>(0x2a62b8u,0x1u); // 0x9fdab
    s.put<4>(0x2a62beu,0x7d00005u); // 0x9fdb2
    s.put<2>(0x2a62bcu,nearest_low16(in.font_size_84 * float_from_bits(0x3f19999au))); // 0x9fdbc
    s.put<4>(0x2a62c2u,0x101e0c7u); // 0x9fdc3
    s.put<1>(0x2a62c6u,0x0u); // 0x9fdcd
    if (!preserve_sharing) s.put<2>(0x29f860u,0x101u); // 0x9fdd6
    if (!preserve_sharing) s.put<1>(0x29f862u,0x1u); // 0x9fddf
    s.put<1>(0x29f867u,0x1u); // 0x9fdeb
    s.put<2>(0x29f868u,0x50u); // 0x9fdf2
    s.put<1>(0x29f86au,0x1u); // 0x9fe03
    s.put<2>(0x29f87au,0xef7bu); // 0x9fe0c
    s.put<4>(0x29f86cu,0x640050u); // 0x9fe13
    s.put<4>(0x29f870u,0x1f4f700u); // 0x9fe1d
    s.put<1>(0x29f874u,0x1u); // 0x9fe27
    s.put<4>(0x29f876u,0xa000cu); // 0x9fe2e
    s.put<4>(0x2a6160u,0xb40101u); // 0x9fe38
    s.put<4>(0x2a6164u,0x3c01f4u); // 0x9fe42
    s.put<4>(0x2a6168u,0x19000c8u); // 0x9fe4c
    const auto color0=in.read_palette(in.palette_context,7); // 0x9fe56
    const auto color1=in.read_palette(in.palette_context,7); // 0x9fe74
    const auto color2=in.read_palette(in.palette_context,7); // 0x9fe92
    s.put<4>(0x2a616eu,0x1ee0c7u); // 0x9fea2
    s.put<2>(0x2a616cu,pack_three_reads(color0,color1,color2)); // 0x9feb9
    const auto color3=in.read_palette(in.palette_context,7); // 0x9fec0
    const auto color4=in.read_palette(in.palette_context,7); // 0x9fed9
    const auto color5=in.read_palette(in.palette_context,7); // 0x9fef9
    s.put<1>(0x2a6174u,0x0u); // 0x9ff11
    s.put<1>(0x2a615au,0x1u); // 0x9ff18
    s.put<4>(0x2a615cu,0x100ddu); // 0x9ff1f
    s.put<2>(0x2a6172u,pack_three_reads(color3,color4,color5)); // 0x9ff36
    return ((color5&255u)*31u)*0x80808081u;
}

// Complete original native function [0x9ff54,0xa0125).
void reset_ar(Storage& s, const Inputs& in) {
    (void)in;
    s.put<1>(0x2a60f8u,0x1u); // 0x9ff76
    s.put<2>(0x2a60e8u,0x7e0u); // 0x9ff7c
    s.put<1>(0x2a614cu,0x1u); // 0x9ff86
    s.put<2>(0x2a6190u,0x50u); // 0x9ff8c
    s.put<2>(0x2a6198u,0x2u); // 0x9ff96
    s.put<2>(0x2a61a2u,0xa1u); // 0x9ffa2
    s.put<2>(0x2a61a8u,0x4u); // 0x9ffac
    s.put<8>(0x2a60fau,0x0002000200010002ull); // constant data 0x1e7d70; 0x9ffb6
    s.put<8>(0x2a6102u,0x0002000000020000ull);
    s.put<1>(0x2a6175u,0x1u); // 0x9ffbe
    s.put<1>(0x2a6178u,0x1u); // 0x9ffcc
    s.put<1>(0x2a6192u,0x1u); // 0x9ffd2
    s.put<1>(0x2a619au,0x1u); // 0x9ffd8
    s.put<2>(0x2a61b0u,0x3cu); // 0x9ffe3
    s.put<4>(0x2a60e0u,0x7c0079u); // 0x9ffea
    s.put<4>(0x2a60e4u,0x640101u); // 0x9fff4
    s.put<1>(0x2a60eau,0x0u); // 0x9fffe
    s.put<4>(0x2a60ecu,0x64ef7bu); // 0xa0005
    s.put<4>(0x2a60f0u,0xa20100u); // 0xa000f
    s.put<4>(0x2a60f4u,0xa203e7u); // 0xa0019
    s.put<8>(0x2a610au,0x05dc025800000000ull); // constant data 0x1e7d90; 0xa0023
    s.put<8>(0x2a6112u,0x00190050006405dcull);
    s.put<4>(0x2a611au,0xa000a0u); // 0xa002b
    s.put<4>(0x2a611eu,0xa0u); // 0xa0035
    s.put<4>(0x2a6122u,0x1e0001u); // 0xa003f
    s.put<4>(0x2a6126u,0x140019u); // 0xa0049
    s.put<4>(0x2a612au,0xc80028u); // 0xa0053
    s.put<4>(0x2a612eu,0x1000101u); // 0xa005d
    s.put<4>(0x2a6132u,0x1010101u); // 0xa0067
    s.put<2>(0x2a6136u,0x101u); // 0xa0071
    s.put<8>(0x2a6138u,0x00b4006400640078ull); // constant data 0x1e7da0; 0xa007a
    s.put<8>(0x2a6140u,0x0064006400640032ull);
    s.put<4>(0x2a6148u,0x640064u); // 0xa0082
    s.put<4>(0x2a614eu,0x100dcu); // 0xa008c
    s.put<4>(0x2a6152u,0x10100a0u); // 0xa0096
    s.put<4>(0x2a6156u,0x1010101u); // 0xa00a0
    s.put<2>(0x2a6176u,0x101u); // 0xa00aa
    s.put<4>(0x2a617au,0xa001eu); // 0xa00b3
    s.put<4>(0x2a617eu,0x5000fu); // 0xa00bd
    s.put<4>(0x2a6182u,0x1e0019u); // 0xa00c7
    s.put<2>(0x2a6186u,0x101u); // 0xa00d1
    s.put<4>(0x2a6188u,0x500101u); // 0xa00da
    s.put<4>(0x2a618cu,0x640064u); // 0xa00e4
    s.put<4>(0x2a6194u,0x6400a0u); // 0xa00ee
    s.put<4>(0x2a619cu,0x200a2u); // 0xa00f8
    s.put<1>(0x2a61a0u,0x0u); // 0xa0102
    s.put<4>(0x2a61a4u,0x3200100u); // 0xa0109
    s.put<1>(0x2a61aau,0x0u); // 0xa0113
    s.put<4>(0x2a61acu,0x12c001eu); // 0xa011a
}

// Complete original native function [0xa0128,0xa060a).
std::uint32_t reset_esp(Storage& s, const Inputs& in) {
    s.put<2>(0x2a61cau,0x96u); // 0xa015e
    s.put<4>(0x2a61b2u,0x130078u); // 0xa0173
    s.put<4>(0x2a61b6u,0x10100c0u); // 0xa0188
    s.put<4>(0x2a61bau,0x1010001u); // 0xa0192
    s.put<4>(0x2a61beu,0x4b00101u); // 0xa01a0
    s.put<4>(0x2a61c2u,0x4b00258u); // 0xa01aa
    s.put<4>(0x2a61c6u,0x25804b0u); // 0xa01b4
    s.put<2>(0x2a61ceu,truncate_low16(in.font_size_8c)); // 0xa01c4
    s.put<2>(0x2a61eeu,0x1eu); // 0xa01ce
    s.put<1>(0x2a61ccu,0x1u); // 0xa01dd
    s.put<4>(0x2a61d0u,0x1000000u); // 0xa01e3
    s.put<4>(0x2a61d4u,0x640101u); // 0xa01ed
    s.put<2>(0x2a61d8u,0x101u); // 0xa01f7
    s.put<1>(0x2a61dau,0x0u); // 0xa0200
    s.put<4>(0x2a61dcu,0xd088000fu); // 0xa0207
    s.put<4>(0x2a61e0u,0x4db707e0u); // 0xa0211
    s.put<2>(0x2a61e4u,0x9d14u); // 0xa021b
    s.put<2>(0x2a620au,truncate_low16(in.font_size_84)); // 0xa0223
    s.put<4>(0x2a61e6u,0xef7b0000u); // 0xa022e
    s.put<4>(0x2a61eau,0x12c4db7u); // 0xa0238
    s.put<1>(0x2a61f0u,0x0u); // 0xa0242
    s.put<4>(0x2a61f2u,0x640001u); // 0xa0249
    s.put<4>(0x2a61f6u,0x100100u); // 0xa0253
    s.put<4>(0x2a61fau,0x101u); // 0xa025d
    s.put<4>(0x2a61feu,0x640000u); // 0xa0267
    s.put<2>(0x2a620cu,nearest_low16(in.scale_78 * 9.0f)); // 0xa0271
    s.put<2>(0x2a620eu,nearest_low16(in.scale_78 * 9.0f)); // 0xa0278
    s.put<2>(0x2a6216u,0x1c2u); // 0xa0284
    s.put<4>(0x2a6202u,0x1000000u); // 0xa028b
    s.put<4>(0x2a6206u,0x1010001u); // 0xa0295
    s.put<2>(0x2a6210u,0x101u); // 0xa029f
    s.put<4>(0x2a6212u,0x30101u); // 0xa02a8
    const auto color0=in.read_palette(in.palette_context,3); // 0xa02b2
    const auto color1=in.read_palette(in.palette_context,3); // 0xa02d0
    const auto color2=in.read_palette(in.palette_context,3); // 0xa02ee
    s.put<2>(0x2a621au,0x55u); // 0xa0311
    s.put<2>(0x2a6218u,pack_three_reads(color0,color1,color2)); // 0xa0318
    s.put<4>(0x2a621cu,0x100u); // 0xa0322
    s.put<2>(0x2a6220u,0xau); // 0xa0330
    const auto color3=in.read_palette(in.palette_context,4); // 0xa033a
    const auto color4=in.read_palette(in.palette_context,4); // 0xa0354
    const auto color5=in.read_palette(in.palette_context,4); // 0xa0373
    s.put<2>(0x2a6222u,pack_three_reads(color3,color4,color5)); // 0xa0390
    const auto color6=in.read_palette(in.palette_context,19); // 0xa0397
    const auto color7=in.read_palette(in.palette_context,19); // 0xa03b0
    const auto color8=in.read_palette(in.palette_context,19); // 0xa03d0
    s.put<2>(0x2a6224u,pack_three_reads(color6,color7,color8)); // 0xa03f1
    const auto color9=in.read_palette(in.palette_context,1); // 0xa03f8
    const auto color10=in.read_palette(in.palette_context,1); // 0xa0411
    const auto color11=in.read_palette(in.palette_context,1); // 0xa042f
    s.put<4>(0x2a6228u,0xdc239d14u); // 0xa0442
    s.put<2>(0x2a6240u,0x0u); // 0xa044c
    s.put<2>(0x2a6250u,0x0u); // 0xa0453
    s.put<2>(0x2a622eu,0x101u); // 0xa045c
    s.put<4>(0x2a6230u,0xef7b0101u); // 0xa0470
    s.put<4>(0x2a6234u,0x64f700u); // 0xa0484
    s.put<2>(0x2a6226u,pack_three_reads(color9,color10,color11)); // 0xa048e
    s.put<2>(0x2a623cu,0xdc23u); // 0xa049a
    s.put<2>(0x2a622cu,truncate_low16(in.font_size_84)); // 0xa04a1
    s.put<2>(0x2a6238u,0x64u); // 0xa04a8
    s.put<1>(0x2a623au,0x1u); // 0xa04b0
    s.put<2>(0x2a623eu,truncate_low16(in.font_size_84)); // 0xa04b7
    s.put<1>(0x2a6242u,0x1u); // 0xa04be
    s.put<2>(0x2a6244u,0x64u); // 0xa04c5
    s.put<4>(0x2a6246u,0x640101u); // 0xa04cd
    s.put<2>(0x2a624au,0x64u); // 0xa04d7
    s.put<1>(0x2a624cu,0x1u); // 0xa04df
    s.put<2>(0x2a624eu,truncate_low16(in.font_size_84)); // 0xa04e6
    s.put<1>(0x2a6252u,0x1u); // 0xa04ed
    s.put<4>(0x2a6254u,0x1010064u); // 0xa04f4
    s.put<2>(0x2a6258u,0x101u); // 0xa04fe
    s.put<4>(0x2a625au,0x20000u); // 0xa0507
    s.put<2>(0x2a625eu,0x100u); // 0xa0511
    s.put<4>(0x2a6260u,0x500001u); // 0xa051a
    s.put<2>(0x2a6264u,0x101u); // 0xa0524
    const auto color12=in.read_palette(in.palette_context,2); // 0xa052d
    const auto color13=in.read_palette(in.palette_context,2); // 0xa054b
    const auto color14=in.read_palette(in.palette_context,2); // 0xa056b
    s.put<2>(0x2a6266u,pack_three_reads(color12,color13,color14)); // 0xa0589
    const auto color15=in.read_palette(in.palette_context,4); // 0xa0590
    const auto color16=in.read_palette(in.palette_context,4); // 0xa05aa
    const auto color17=in.read_palette(in.palette_context,4); // 0xa05cb
    s.put<2>(0x2a6268u,pack_three_reads(color15,color16,color17)); // 0xa05f5
    return ((color17&255u)*31u)*0x80808081u;
}

// Complete original native function [0xa060c,0xa0803).
void reset_items(Storage& s, const Inputs& in) {
    s.put<4>(0x2a626au,0x9d140032u); // 0xa0611
    s.put<2>(0x2a6272u,0xdc23u); // 0xa061b
    s.put<4>(0x2a626eu,0x351a4db7u); // 0xa062a
    s.put<1>(0x2a6278u,0x1u); // 0xa0634
    s.put<4>(0x2a62c8u,0x1010101u); // 0xa063b
    s.put<4>(0x2a62ccu,0x1010001u); // 0xa0645
    s.put<4>(0x2a62d0u,0x1010100u); // 0xa064f
    s.put<4>(0x2a62d4u,0x1000101u); // 0xa0659
    s.put<4>(0x2a62d8u,0x1010101u); // 0xa0663
    s.put<4>(0x2a62dcu,0x1010001u); // 0xa066d
    s.put<2>(0x2a6274u,truncate_low16(in.font_size_84)); // 0xa0677
    s.put<2>(0x2a6276u,0x2u); // 0xa0683
    s.put<2>(0x2a627au,0x64u); // 0xa068f
    s.put<4>(0x2a6338u,0x0u); // 0xa0698
    s.put<8>(0x2a6378u,0x0u); // 0xa069e
    s.put<1>(0x2a6380u,0x0u); // 0xa06a5
    s.put<4>(0x2a62e0u,0x1010101u); // 0xa06ab
    s.put<4>(0x2a62e4u,0x1010001u); // 0xa06b5
    s.put<4>(0x2a62e8u,0x1010101u); // 0xa06bf
    s.put<4>(0x2a62ecu,0x1010101u); // 0xa06c9
    s.put<4>(0x2a62f0u,0x1u); // 0xa06d3
    s.put<4>(0x2a62f4u,0x1010101u); // 0xa06dd
    s.put<4>(0x2a62f8u,0x1010101u); // 0xa06e7
    s.put<4>(0x2a62fcu,0x101u); // 0xa06f1
    s.put<4>(0x2a6300u,0x1010100u); // 0xa06fb
    s.put<4>(0x2a6304u,0x1010101u); // 0xa0705
    s.put<4>(0x2a6308u,0x1010101u); // 0xa070f
    s.put<4>(0x2a630cu,0x1010101u); // 0xa0719
    s.put<4>(0x2a6310u,0x1010101u); // 0xa0723
    s.put<4>(0x2a6314u,0x1010101u); // 0xa072d
    s.put<4>(0x2a6318u,0x1010101u); // 0xa0737
    s.put<4>(0x2a631cu,0x1010101u); // 0xa0741
    s.put<4>(0x2a6320u,0x1010101u); // 0xa074b
    s.put<4>(0x2a6324u,0x1010101u); // 0xa0755
    s.put<4>(0x2a6328u,0x1010101u); // 0xa075f
    s.put<4>(0x2a632cu,0x101u); // 0xa0769
    s.put<8>(0x2a6330u,0x10100u); // 0xa0773
    s.put<8>(0x2a633cu,0x100u); // 0xa077e
    s.put<4>(0x2a6344u,0x1010100u); // 0xa0789
    s.put<4>(0x2a6348u,0x1010101u); // 0xa0793
    s.put<4>(0x2a634cu,0x1010101u); // 0xa079d
    s.put<4>(0x2a6350u,0x1010101u); // 0xa07a7
    s.put<4>(0x2a6354u,0x1010101u); // 0xa07b1
    s.put<4>(0x2a6358u,0x10101u); // 0xa07bb
    s.put<4>(0x2a635cu,0x1010000u); // 0xa07c5
    s.put<4>(0x2a6360u,0x1010101u); // 0xa07cf
    s.put<4>(0x2a6364u,0x101u); // 0xa07d9
    s.put<4>(0x2a6368u,0x1000001u); // 0xa07e3
    s.put<4>(0x2a636cu,0x1010001u); // 0xa07ed
    s.put<8>(0x2a6370u,0x10101u); // 0xa07f7
}
} // namespace neptune::config
