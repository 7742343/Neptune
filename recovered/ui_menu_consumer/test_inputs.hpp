#pragma once
#include <array>
#include <cstdint>
#include <cstddef>
#include <stdexcept>
// TEST INPUTS ONLY. Device and sharing producers remain explicit boundaries.
// Original captured disconnected text is data, not a simulated success.
namespace neptune::ui::menu::consumer_test {
struct Auxiliary {
    std::uint8_t f_28dc92{};
    std::array<char16_t,16> f_28e230{};
    std::array<char16_t,6> f_28e250{};
    std::array<char16_t,9> f_28e25c{};
    std::array<const char16_t*,13> f_28e270{{u"\u72b6\u6001:  \u6240\u6709\u76d2\u5b50\u8fde\u63a5\u5931\u8d25",u"State:  All KMBox connections failed",u"Tr\u1ea1ng th\u00e1i:  T\u1ea5t c\u1ea3 KMBox l\u1ed7i k\u1ebft n\u1ed1i",u"\uc0c1\ud0dc:  \ubaa8\ub4e0 KMBox \uc5f0\uacb0 \uc2e4\ud328",u"\u0421\u043e\u0441\u0442\u043e\u044f\u043d\u0438\u0435:  \u0412\u0441\u0435 KMBox \u043d\u0435 \u043f\u043e\u0434\u043a\u043b\u044e\u0447\u0435\u043d\u044b",u"Estado:  Todos os KMBox falharam",u"\u0e2a\u0e16\u0e32\u0e19\u0e30:  KMBox \u0e17\u0e31\u0e49\u0e07\u0e2b\u0e21\u0e14\u0e40\u0e0a\u0e37\u0e48\u0e2d\u0e21\u0e15\u0e48\u0e2d\u0e25\u0e49\u0e21\u0e40\u0e2b\u0e25\u0e27",u"Durum:  T\u00fcm KMBox ba\u011flant\u0131lar\u0131 ba\u015far\u0131s\u0131z",u"Estado:  Todas las conexiones KMBox fallaron",u"Status:  Alle KMBox-Verbindungen fehlgeschlagen",u"\u00c9tat :  Toutes les connexions KMBox ont \u00e9chou\u00e9",u"Status:  Semua sambungan KMBox gagal",u"\u72b6\u614b:  \u3059\u3079\u3066\u306eKMBox\u63a5\u7d9a\u306b\u5931\u6557"}};
    std::uint8_t f_28eff1{};
    std::uint8_t f_28f153{};
    std::array<const char16_t*,13> f_29f990{{u"\u672a\u8fde\u63a5",u"Disconnected",u"Ch\u01b0a k\u1ebft n\u1ed1i",u"\uc5f0\uacb0 \uc548 \ub428",u"\u041d\u0435\u0442 \u043f\u043e\u0434\u043a\u043b\u044e\u0447\u0435\u043d\u0438\u044f",u"Desconectado",u"\u0e22\u0e31\u0e07\u0e44\u0e21\u0e48\u0e40\u0e0a\u0e37\u0e48\u0e2d\u0e21\u0e15\u0e48\u0e2d",u"Ba\u011fl\u0131 de\u011fil",u"Desconectado",u"Getrennt",u"D\u00e9connect\u00e9",u"Tidak disambung",u"\u672a\u63a5\u7d9a"}};
    std::array<const char16_t*,13> f_29fa00{{u"\u5ef6\u8fdf: -ms | \u6536\u53d1: -/- pps",u"RTT: -ms | PPS: -/-",u"Ping: -ms | PPS: -/-",u"\uc9c0\uc5f0: -ms | PPS: -/-",u"\u041f\u0438\u043d\u0433: -ms | PPS: -/-",u"Ping: -ms | PPS: -/-",u"\u0e1b\u0e34\u0e07: -ms | PPS: -/-",u"Gecikme: -ms | PPS: -/-",u"Latencia: -ms | PPS: -/-",u"Latenz: -ms | PPS: -/-",u"Latence : -ms | PPS : -/-",u"Kependaman: -ms | PPS: -/-",u"\u9045\u5ef6: -ms | PPS: -/-"}};
    std::array<const char16_t*,13> f_29fa70{{u"\u901f\u5ea6: -B/s / -B/s",u"Speed: -B/s / -B/s",u"T\u1ed1c \u0111\u1ed9: -B/s / -B/s",u"\uc18d\ub3c4: -B/s / -B/s",u"\u0421\u043a\u043e\u0440\u043e\u0441\u0442\u044c: -B/s / -B/s",u"Velocidade: -B/s / -B/s",u"\u0e04\u0e27\u0e32\u0e21\u0e40\u0e23\u0e47\u0e27: -B/s / -B/s",u"H\u0131z: -B/s / -B/s",u"Velocidad: -B/s / -B/s",u"Geschw.: -B/s / -B/s",u"Vitesse : -B/s / -B/s",u"Kelajuan: -B/s / -B/s",u"\u901f\u5ea6: -B/s / -B/s"}};
    std::uint8_t f_2a5d0f{};
    std::array<char16_t,31> f_2a7410{};
    std::array<char16_t,6> f_2a744e{};
    std::array<const char16_t*,13> f_2a7460{{u"\u72b6\u6001: \u672a\u8fde\u63a5",u"Status: Not connected",u"Tr\u1ea1ng th\u00e1i: Ch\u01b0a k\u1ebft n\u1ed1i",u"\uc0c1\ud0dc: \uc5f0\uacb0 \uc548 \ub428",u"\u0421\u043e\u0441\u0442\u043e\u044f\u043d\u0438\u0435: \u041d\u0435\u0442 \u043f\u043e\u0434\u043a\u043b\u044e\u0447\u0435\u043d\u0438\u044f",u"Status: N\u00e3o conectado",u"\u0e2a\u0e16\u0e32\u0e19\u0e30: \u0e22\u0e31\u0e07\u0e44\u0e21\u0e48\u0e40\u0e0a\u0e37\u0e48\u0e2d\u0e21\u0e15\u0e48\u0e2d",u"Durum: Ba\u011fl\u0131 de\u011fil",u"Estado: Sin conexi\u00f3n",u"Status: Nicht verbunden",u"Statut : Non connect\u00e9",u"Status: Tidak disambung",u"\u72b6\u614b: \u672a\u63a5\u7d9a"}};
    std::array<const char16_t*,13> f_2a74d0{{u"\u8fde\u63a5\u7f51\u9875\u96f7\u8fbe",u"Connect Web Radar",u"K\u1ebft n\u1ed1i radar web",u"\uc6f9 \ub808\uc774\ub354 \uc5f0\uacb0",u"\u041f\u043e\u0434\u043a\u043b\u044e\u0447\u0438\u0442\u044c \u0432\u0435\u0431-\u0440\u0430\u0434\u0430\u0440",u"Conectar Radar Web",u"\u0e40\u0e0a\u0e37\u0e48\u0e2d\u0e21\u0e15\u0e48\u0e2d\u0e40\u0e23\u0e14\u0e32\u0e23\u0e4c\u0e40\u0e27\u0e47\u0e1a",u"Web Radar\u0131 Ba\u011fla",u"Conectar radar web",u"Web-Radar verbinden",u"Connecter radar web",u"Sambung radar web",u"Web\u30ec\u30fc\u30c0\u30fc\u3092\u63a5\u7d9a"}};
    std::array<const char16_t*,13> f_2e8208{{u"\u7b80\u4f53\u4e2d\u6587(zh_CN)",u"English(en_US)",u"Ti\u1ebfng Vi\u1ec7t(vi_VN)",u"\ud55c\uad6d\uc5b4(ko_KR)",u"\u0420\u0443\u0441\u0441\u043a\u0438\u0439(ru_RU)",u"Portugu\u00eas(pt_BR)",u"\u0e44\u0e17\u0e22(th_TH)",u"T\u00fcrk\u00e7e(tr_TR)",u"Espa\u00f1ol(es_ES)",u"Deutsch(de_DE)",u"Fran\u00e7ais(fr_FR)",u"Bahasa Melayu(ms_MY)",u"\u65e5\u672c\u8a9e(ja_JP)"}};
    std::int16_t f_2e82a4{};
    std::int16_t f_2e82a8{};
    std::int16_t f_2e82ac{};
    std::int16_t f_2e82b0{};
    std::array<const char16_t*,20> f_2e82c0{{u"\u4e2d\u56fd\u7ea2-\u9c7c\u809a\u767d",u"\u7eaf\u7eff\u8272-\u6df1\u9ed1\u8272",u"\u94c1\u9752\u8272-\u5c71\u5439\u9ec4",u"\u6e56\u84dd-\u971c\u8272",u"\u85e4\u7d2b-\u8c61\u7259",u"\u831c\u8272-\u6708\u767d",u"\u7fe0\u7eff-\u8c61\u7259",u"\u8d6d\u8272-\u9a7c\u8272",u"\u8e2f\u8e85\u7c89-\u66ae\u8272",u"\u9edb\u8272-\u6708\u767d",u"\u54c1\u7ea2-\u58a8\u7eff",u"\u6731\u7802-\u85cf\u9752",u"\u91d1\u8272-\u9edb\u8272",u"\u5c71\u5439\u8272-\u66ae\u8272",u"\u65b0\u6865\u8272-\u6817\u8272",u"\u6a58\u9ec4-\u58a8\u7eff",u"\u9752\u8272-\u6817\u8272",u"\u78a7\u9752-\u9e26\u9752",u"\u8349\u9ec4-\u9edb\u8272",u"\u6d17\u6731-\u66ae\u8272"}};
    std::int16_t f_2e8680{};
    std::int16_t f_2e8684{};
    std::uint8_t f_2e8686{};
    std::array<char16_t,11> f_2e8688{};
    std::uint8_t f_2e86bd{};
    std::uint8_t f_2e86bf{};
    std::uint8_t f_2e86c1{};
    std::int16_t f_2e86c4{};
    std::uint8_t f_2e86c7{};
    std::array<const char16_t*,4> f_2e8768{{nullptr}};
    std::int16_t f_2e8788{};
    std::int16_t f_2e8792{};
    float f_2e8e88{};
    float f_2e8e8c{};
    std::uint8_t f_5e8ee8{};
    void* resolve(std::uint32_t rva,std::size_t width){
        switch(rva){
        case 0x28dc92:if(width<=sizeof(f_28dc92))return &f_28dc92;break;
        case 0x28e230:if(width<=sizeof(f_28e230))return &f_28e230;break;
        case 0x28e250:if(width<=sizeof(f_28e250))return &f_28e250;break;
        case 0x28e25c:if(width<=sizeof(f_28e25c))return &f_28e25c;break;
        case 0x28e270:if(width<=sizeof(f_28e270))return &f_28e270;break;
        case 0x28eff1:if(width<=sizeof(f_28eff1))return &f_28eff1;break;
        case 0x28f153:if(width<=sizeof(f_28f153))return &f_28f153;break;
        case 0x29f990:if(width<=sizeof(f_29f990))return &f_29f990;break;
        case 0x29fa00:if(width<=sizeof(f_29fa00))return &f_29fa00;break;
        case 0x29fa70:if(width<=sizeof(f_29fa70))return &f_29fa70;break;
        case 0x2a5d0f:if(width<=sizeof(f_2a5d0f))return &f_2a5d0f;break;
        case 0x2a7410:if(width<=sizeof(f_2a7410))return &f_2a7410;break;
        case 0x2a744e:if(width<=sizeof(f_2a744e))return &f_2a744e;break;
        case 0x2a7460:if(width<=sizeof(f_2a7460))return &f_2a7460;break;
        case 0x2a74d0:if(width<=sizeof(f_2a74d0))return &f_2a74d0;break;
        case 0x2e8208:if(width<=sizeof(f_2e8208))return &f_2e8208;break;
        case 0x2e82a4:if(width<=sizeof(f_2e82a4))return &f_2e82a4;break;
        case 0x2e82a8:if(width<=sizeof(f_2e82a8))return &f_2e82a8;break;
        case 0x2e82ac:if(width<=sizeof(f_2e82ac))return &f_2e82ac;break;
        case 0x2e82b0:if(width<=sizeof(f_2e82b0))return &f_2e82b0;break;
        case 0x2e82c0:if(width<=sizeof(f_2e82c0))return &f_2e82c0;break;
        case 0x2e8680:if(width<=sizeof(f_2e8680))return &f_2e8680;break;
        case 0x2e8684:if(width<=sizeof(f_2e8684))return &f_2e8684;break;
        case 0x2e8686:if(width<=sizeof(f_2e8686))return &f_2e8686;break;
        case 0x2e8688:if(width<=sizeof(f_2e8688))return &f_2e8688;break;
        case 0x2e86bd:if(width<=sizeof(f_2e86bd))return &f_2e86bd;break;
        case 0x2e86bf:if(width<=sizeof(f_2e86bf))return &f_2e86bf;break;
        case 0x2e86c1:if(width<=sizeof(f_2e86c1))return &f_2e86c1;break;
        case 0x2e86c4:if(width<=sizeof(f_2e86c4))return &f_2e86c4;break;
        case 0x2e86c7:if(width<=sizeof(f_2e86c7))return &f_2e86c7;break;
        case 0x2e8768:if(width<=sizeof(f_2e8768))return &f_2e8768;break;
        case 0x2e8788:if(width<=sizeof(f_2e8788))return &f_2e8788;break;
        case 0x2e8792:if(width<=sizeof(f_2e8792))return &f_2e8792;break;
        case 0x2e8e88:if(width<=sizeof(f_2e8e88))return &f_2e8e88;break;
        case 0x2e8e8c:if(width<=sizeof(f_2e8e8c))return &f_2e8e8c;break;
        case 0x5e8ee8:if(width<=sizeof(f_5e8ee8))return &f_5e8ee8;break;
        }
        throw std::runtime_error("Unbound or oversized menu field");
    }
};
struct ThemeRecord {const char16_t* native;const char16_t* fallback;std::uint32_t colors[6];};
inline constexpr ThemeRecord original_themes[]={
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
};
}
