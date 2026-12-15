#pragma once
#include "theme_record.hpp"
#include <array>
namespace neptune::render_selection {
// Original 2E8360 table: literal text/colors only, not mapped executable code.
inline constexpr std::array<ThemeRecord,20> original_themes{{
    {u"\u4e2d\u56fd\u7ea2-\u9c7c\u809a\u767d",u"Chinese Red-White",{0xff4513d7u,0xffe5f2f1u,0xff222222u,0xff3f951du,0xff9fc5d5u,0xffa6a3a1u}},
    {u"\u7eaf\u7eff\u8272-\u6df1\u9ed1\u8272",u"Pure Green-Black",{0xff00ff00u,0xff222222u,0xffe5f2f1u,0xffdca333u,0xff3f951du,0xff8bc8abu}},
    {u"\u94c1\u9752\u8272-\u5c71\u5439\u9ec4",u"Deep Green-Yellow",{0xff445300u,0xff17affcu,0xff222222u,0xff4119edu,0xff3f951du,0xff1a86e0u}},
    {u"\u6e56\u84dd-\u971c\u8272",u"Lake Blue-Frost",{0xffd69a00u,0xfff6f1e9u,0xff222222u,0xff2079f4u,0xffc1b750u,0xffa6a3a1u}},
    {u"\u85e4\u7d2b-\u8c61\u7259",u"Wisteria-Ivory",{0xff9f4d69u,0xfff0fbffu,0xff222222u,0xff3f951du,0xff7999c9u,0xff9fc5d5u}},
    {u"\u831c\u8272-\u6708\u767d",u"Madder-Moon White",{0xff462cb2u,0xfff0ecd6u,0xff222222u,0xffd69a00u,0xff7999c9u,0xff9fc5d5u}},
    {u"\u7fe0\u7eff-\u8c61\u7259",u"Emerald-Ivory",{0xff3f951du,0xfff0fbffu,0xff222222u,0xff4513d7u,0xff8bc8abu,0xff9fc5d5u}},
    {u"\u8d6d\u8272-\u9a7c\u8272",u"Ochre-Camel",{0xff003984u,0xff9fc5d5u,0xff222222u,0xffd69a00u,0xff7999c9u,0xff8bc8abu}},
    {u"\u8e2f\u8e85\u7c89-\u66ae\u8272",u"Pink-Dusk",{0xff9c5befu,0xff3f2d2du,0xffe5f2f1u,0xffdca333u,0xff66424au,0xff504c42u}},
    {u"\u9edb\u8272-\u6708\u767d",u"Indigo-Moon White",{0xff66424au,0xfff0ecd6u,0xff222222u,0xff33b9fdu,0xff8bc8abu,0xff9fc5d5u}},
    {u"\u54c1\u7ea2-\u58a8\u7eff",u"Magenta-Ink Green",{0xff725bf0u,0xff223b1au,0xffe5f2f1u,0xff9dae00u,0xff445300u,0xff504c42u}},
    {u"\u6731\u7802-\u85cf\u9752",u"Cinnabar-Navy",{0xff4513d7u,0xff2a1a12u,0xffe5f2f1u,0xff00d4ffu,0xff003984u,0xff445300u}},
    {u"\u91d1\u8272-\u9edb\u8272",u"Gold-Indigo",{0xff00d4ffu,0xff66424au,0xffe5f2f1u,0xffd69a00u,0xff003984u,0xff504c42u}},
    {u"\u5c71\u5439\u8272-\u66ae\u8272",u"Amber-Dusk",{0xff17affcu,0xff3f2d2du,0xffe5f2f1u,0xffa15285u,0xff66424au,0xff504c42u}},
    {u"\u65b0\u6865\u8272-\u6817\u8272",u"Teal-Chestnut",{0xffc1b750u,0xff13203bu,0xffe5f2f1u,0xff33b9fdu,0xff003984u,0xff504c42u}},
    {u"\u6a58\u9ec4-\u58a8\u7eff",u"Tangerine-Ink Green",{0xff33b9fdu,0xff223b1au,0xffe5f2f1u,0xffaa5c2au,0xff445300u,0xff504c42u}},
    {u"\u9752\u8272-\u6817\u8272",u"Cyan-Chestnut",{0xff9dae00u,0xff13203bu,0xffe5f2f1u,0xff725bf0u,0xff504c42u,0xff55554fu}},
    {u"\u78a7\u9752-\u9e26\u9752",u"Turquoise-Crow Green",{0xffd1cd78u,0xff504c42u,0xffe5f2f1u,0xffa15285u,0xff7b7877u,0xff66424au}},
    {u"\u8349\u9ec4-\u9edb\u8272",u"Grass Yellow-Indigo",{0xff70dcf0u,0xff66424au,0xffe5f2f1u,0xff725bf0u,0xff003984u,0xff504c42u}},
    {u"\u6d17\u6731-\u66ae\u8272",u"Washed Red-Dusk",{0xff7999c9u,0xff3f2d2du,0xffe5f2f1u,0xffaa5c2au,0xff66424au,0xff504c42u}},
}};
inline constexpr std::array<const char16_t*,13> original_languages{{
u"\u7b80\u4f53\u4e2d\u6587(zh_CN)",u"English(en_US)",u"Ti\u1ebfng Vi\u1ec7t(vi_VN)",u"\ud55c\uad6d\uc5b4(ko_KR)",u"\u0420\u0443\u0441\u0441\u043a\u0438\u0439(ru_RU)",u"Portugu\u00eas(pt_BR)",u"\u0e44\u0e17\u0e22(th_TH)",u"T\u00fcrk\u00e7e(tr_TR)",u"Espa\u00f1ol(es_ES)",u"Deutsch(de_DE)",u"Fran\u00e7ais(fr_FR)",u"Bahasa Melayu(ms_MY)",u"\u65e5\u672c\u8a9e(ja_JP)"
}};
inline constexpr std::array<std::int32_t,13> original_language_map{{0,1,2,3,4,5,6,7,8,9,10,11,12}};
}
