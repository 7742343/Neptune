#pragma once
#include "../device_history/device_history.hpp"
#include <setupapi.h>

namespace neptune::devices::enumeration {
struct Port { char path[12]; };
struct Ports {
    std::array<Port,16> items;
    std::uint32_t count=0;
};
using Sort=void(__cdecl*)(void*,std::size_t,std::size_t,int(__cdecl*)(const void*,const void*));
void windows_sort(void*,std::size_t,std::size_t,int(__cdecl*)(const void*,const void*));
struct Api {
    decltype(&::SetupDiGetClassDevsW) classes=&::SetupDiGetClassDevsW;
    decltype(&::SetupDiEnumDeviceInfo) next=&::SetupDiEnumDeviceInfo;
    decltype(&::SetupDiGetDeviceRegistryPropertyA) property=&::SetupDiGetDeviceRegistryPropertyA;
    decltype(&::SetupDiDestroyDeviceInfoList) destroy=&::SetupDiDestroyDeviceInfoList;
    Sort sort=&windows_sort;
};
// Discovery stage inside protected 976C, not the complete connection worker.
// Inputs are API-terminated narrow strings. The original accepts "(COM)" and
// preserves duplicate names; it does not enforce a nonzero port number.
bool parse_friendly_name(const char*,Port&);
// False only when SetupDiGetClassDevsW returns INVALID_HANDLE_VALUE. At most
// sixteen accepted ports, numerically sorted by the recovered 8380 comparator.
bool scan(Ports&,const Api& = {});
}
