#include "ui_interaction.hpp"
#include "../ui_render/key_names.hpp"
namespace neptune::ui::interaction {
namespace {
bool valid_key(std::int32_t key){return static_cast<std::uint32_t>(key)-1u<254u;}
std::uint8_t source_key(Keys& keys,std::int32_t key,std::uint32_t source){return source==2?combined_key(keys,key):source?remote_key(keys,key):local_key(keys,key);}
}
std::uint8_t remote_key(Keys& k,std::int32_t key){
    if(!valid_key(key))return 0;
    const auto index=key>>2;const auto mask=static_cast<std::uint8_t>(1u<<((key&3)*2));
    auto bit=static_cast<std::uint8_t>(k.samples[0][index]&mask);
    if(bit==(k.samples[1][index]&mask)&&bit==(k.samples[2][index]&mask)){
        k.stable[index]=bit?static_cast<std::uint8_t>(k.stable[index]|mask):static_cast<std::uint8_t>(k.stable[index]&~mask);
    }else bit=static_cast<std::uint8_t>(k.stable[index]&mask);
    return bit!=0;
}
std::uint8_t local_key(Keys& k,std::int32_t key){return valid_key(key)?static_cast<std::uint16_t>(k.async_state(k.user,key))>>15:0;}
std::uint8_t combined_key(Keys& k,std::int32_t key){if(!valid_key(key))return 0;return local_key(k,key)?1:remote_key(k,key);}
std::int16_t pressed_key(Keys& k,bool remote){for(std::int32_t key=254;key>=1;--key)if(key_names[key]&&(remote?remote_key(k,key):local_key(k,key)))return static_cast<std::int16_t>(key);return 0;}
std::int16_t typed_character(Keys& k,std::uint32_t source){
    const bool shift=source_key(k,0x10,source)!=0;
    // Original physical scan order and ASCII map; intentionally not ToUnicode/IME.
    struct Entry{std::int32_t key;char16_t normal,shifted;};
    static constexpr Entry entries[]={
        {0xc0,u'`',u'~'},{0x31,u'1',u'!'},{0x32,u'2',u'@'},{0x33,u'3',u'#'},{0x34,u'4',u'$'},
        {0x35,u'5',u'%'},{0x36,u'6',u'^'},{0x37,u'7',u'&'},{0x38,u'8',u'*'},{0x39,u'9',u'('},
        {0x30,u'0',u')'},{0xbd,u'-',u'_'},{0xbb,u'=',u'+'},{8,8,8},
        {0x51,u'q',u'Q'},{0x57,u'w',u'W'},{0x45,u'e',u'E'},{0x52,u'r',u'R'},{0x54,u't',u'T'},
        {0x59,u'y',u'Y'},{0x55,u'u',u'U'},{0x49,u'i',u'I'},{0x4f,u'o',u'O'},{0x50,u'p',u'P'},
        {0xdb,u'[',u'{'},{0xdd,u']',u'}'},{0xdc,u'\\',u'|'},
        {0x41,u'a',u'A'},{0x53,u's',u'S'},{0x44,u'd',u'D'},{0x46,u'f',u'F'},{0x47,u'g',u'G'},
        {0x48,u'h',u'H'},{0x4a,u'j',u'J'},{0x4b,u'k',u'K'},{0x4c,u'l',u'L'},
        {0xba,u';',u':'},{0xde,u'\'',u'"'},{0x5a,u'z',u'Z'},{0x58,u'x',u'X'},{0x43,u'c',u'C'},
        {0x56,u'v',u'V'},{0x42,u'b',u'B'},{0x4e,u'n',u'N'},{0x4d,u'm',u'M'},
        {0xbc,u',',u'<'},{0xbe,u'.',u'>'},{0xbf,u'/',u'?'},
        {0x60,u'0',u'0'},{0x61,u'1',u'1'},{0x62,u'2',u'2'},{0x63,u'3',u'3'},{0x64,u'4',u'4'},
        {0x65,u'5',u'5'},{0x66,u'6',u'6'},{0x67,u'7',u'7'},{0x68,u'8',u'8'},{0x69,u'9',u'9'},
        {0x6a,u'*',u'*'},{0x6b,u'+',u'+'},{0x6d,u'-',u'-'},{0x6e,u'.',u'.'},{0x6f,u'/',u'/'},{0x2e,8,8}
    };
    for(const auto& e:entries)if(source_key(k,e.key,source))return static_cast<std::int16_t>(shift?e.shifted:e.normal);
    return 0;
}
}
