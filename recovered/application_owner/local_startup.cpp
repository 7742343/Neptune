#include "local_startup.hpp"
#include "startup_errors.hpp"
#include <windows.h>
#include <bcrypt.h>
#include <intrin.h>
#include <stdexcept>
#include <string>

extern "C" __declspec(dllimport) void NTAPI RtlExitUserThread(LONG);

namespace neptune::application {
[[noreturn]] void fail_startup(messages::View state,const messages::Api& api,
                             std::uint32_t language,StartupError error){
    const char16_t* const* tables[]{startup_text::same_device,startup_text::kernel_failed,
                                  startup_text::embree_failed};
    // Original language initialization limits the index to these 13 entries.
    fail_startup_message(state,api,tables[static_cast<unsigned>(error)][language]);
}
[[noreturn]] void fail_startup_message(messages::View state,const messages::Api& api,const char16_t* text){
    messages::post(state,api,1,text,nullptr);
    RtlExitUserThread(0);
    __debugbreak(); // Original INT3 after the nonreturning native call.
#if defined(_MSC_VER)
    __assume(0);
#else
    __builtin_unreachable();
#endif
}
std::array<std::uint8_t,16> make_local_device_iv(){
    std::array<std::uint8_t,16> value{};
    const auto status=BCryptGenRandom(nullptr,value.data(),static_cast<ULONG>(value.size()),
                                    BCRYPT_USE_SYSTEM_PREFERRED_RNG);
    if(status<0)throw std::runtime_error("Local device IV generation failed: "+std::to_string(status));
    return value;
}
}
