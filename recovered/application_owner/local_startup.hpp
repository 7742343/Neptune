#pragma once
#include "../persistent_messages/persistent_messages.hpp"
#include <array>

namespace neptune::application {
enum class StartupError { same_device, kernel_failed, embree_failed };
// F51E/F53E/F55E: original persistent message, then exit only this thread.
// Call outside any C++ lock/selection guard: native thread exit does not unwind.
[[noreturn]] void fail_startup(messages::View,const messages::Api&,std::uint32_t language,StartupError);
// Same original message/exit sequence for an already selected failure text.
// Caller must have released every C++ guard before entering this function.
[[noreturn]] void fail_startup_message(messages::View,const messages::Api&,const char16_t*);
// Local replacement for the login-owned 28EFE0 input. Generated once before
// any device worker starts; the protocol transmits the IV in every envelope.
std::array<std::uint8_t,16> make_local_device_iv();
}
