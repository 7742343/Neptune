#pragma once
#include <cstdint>
namespace neptune::business_read_cycle::output_status_text {
//Original UTF-16 literals; identifiers describe data resources,not executable addresses.
inline const char16_t* resource(std::uint32_t r){switch(r){
case 0x175b78:return u"  \u4eba\u5de5\u5de1\u67e5\u8b66\u544a";
case 0x175b90:return u"  Observer Warning";
case 0x175bb8:return u"\u89c2\u6218 %d \u4eba ";
case 0x175bd0:return u"Spectors %d ";
case 0x175bf0:return u"\u5b58\u6d3b %d \u961f ";
case 0x175c08:return u"Alive Teams %d ";
case 0x175c28:return u"\u51fb\u6740 %d ";
case 0x175c38:return u"Kill %d ";
case 0x175c50:return u"\u4f24\u5bb3 %0.2f ";
case 0x175c68:return u"Damage %0.2f ";
case 0x175c88:return u"\u5bf9\u624b %d\u961f(\u5df2\u9635\u4ea1) ";
case 0x175cb8:return u"Rival T%d (Eliminated) ";
case 0x175ca8:return u"\u5bf9\u624b %d\u961f ";
case 0x175ce8:return u"Rival T%d ";
case 0x175d00:return u"\u5bf9\u624b %d/%d\u961f ";
case 0x175d18:return u"Rival T%d/%d ";
case 0x175d38:return u"\u8ff7\u96fe %d ";
case 0x175d48:return u"Fog %d ";
case 0x175d58:return u"\u89c6\u91ce\u5916 %d";
case 0x175d68:return u"Outsight %d";
case 0x175d80:return u"\u89c2\u6218 %d";
case 0x175d90:return u"Spectors %d";
case 0x175e50:return u"200\u7c73\u5185\u654c\u4eba\u6570\u76ee %d \u6700\u8fd1\u8ddd\u79bb %d \u7c73 \u961f\u4f0d %d \u540d\u5b57 %s";
case 0x175ea0:return u"200M Range Enemies %d Closest %d M Team %d Name %s";
default:return nullptr;
}}
}
