#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include "../font_raster/font_raster.hpp"
namespace neptune::display {
struct Monitor {
    wchar_t* name;
    RECT rectangle;
    std::uint32_t frequency,reserved;
};
struct State {
    Monitor monitors[4];
    std::int16_t count;
    std::uint16_t reserved;
    std::uint32_t maximum_frequency;
};
static_assert(sizeof(Monitor)==32 && offsetof(Monitor,frequency)==24);
static_assert(sizeof(State)==136 && sizeof(wchar_t)==2);
struct System {
    decltype(&GetMonitorInfoW) monitor_info;
    decltype(&EnumDisplaySettingsW) display_settings;
    decltype(&GetDisplayConfigBufferSizes) config_sizes;
    decltype(&QueryDisplayConfig) config_query;
    decltype(&DisplayConfigGetDeviceInfo) config_device;
    decltype(&EnumDisplayDevicesW) display_devices;
    decltype(&EnumDisplayMonitors) enumerate;
};
System windows_system() noexcept;
// 78740: original max-four append, naming and API fallback behavior.
BOOL append(State&,HMONITOR,const RECT&,const System&,const font::RasterMemory&);
int compare(const Monitor&,const Monitor&); // 775EC, x then y, not primary-first.
// A461C monitor enumeration subpath, preserving existing name allocations.
// Returns original render-initialization error 4/5, or 0. No silent fallback.
unsigned enumerate(State&,const System&,const font::RasterMemory&);

struct Producer {
    std::atomic<std::uint32_t> enabled;
    HANDLE thread;
    std::uint8_t has_extra;
    HANDLE extra;
};
struct ThreadSystem {
    decltype(&WaitForSingleObject) wait;
    decltype(&CloseHandle) close;
};
ThreadSystem windows_threads() noexcept;
// 77FC4: clear the producer flag before waiting; do not clear handle fields.
void stop(Producer&,const ThreadSystem&);
}
