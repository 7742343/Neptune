#include "display_runtime.hpp"
#include "../text_format/text_format.hpp"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <cwchar>
namespace neptune::display {
namespace {
bool alphanumeric(wchar_t c){return (c>=L'A' && c<=L'Z') || (c>=L'a' && c<=L'z') || (c>=L'0' && c<=L'9');}
std::uint32_t difference(LONG a,LONG b){return static_cast<std::uint32_t>(a)-static_cast<std::uint32_t>(b);}
void format(wchar_t* out,const char16_t* pattern,std::uint32_t a,std::uint32_t b){const std::uint64_t arguments[]{a,b};text::format(reinterpret_cast<char16_t*>(out),pattern,arguments);}
struct Callback {State* state;const System* system;const font::RasterMemory* memory;};
BOOL CALLBACK monitor_callback(HMONITOR monitor,HDC,LPRECT rectangle,LPARAM parameter){auto& c=*reinterpret_cast<Callback*>(parameter);return append(*c.state,monitor,*rectangle,*c.system,*c.memory);}
int sort_callback(const void* a,const void* b){return compare(*static_cast<const Monitor*>(a),*static_cast<const Monitor*>(b));}
}
System windows_system() noexcept {return {GetMonitorInfoW,EnumDisplaySettingsW,GetDisplayConfigBufferSizes,QueryDisplayConfig,DisplayConfigGetDeviceInfo,EnumDisplayDevicesW,EnumDisplayMonitors};}
BOOL append(State& state,HMONITOR monitor,const RECT& rectangle,const System& api,const font::RasterMemory& memory){
    if(state.count==4)return TRUE;
    auto& item=state.monitors[state.count];
    if(!item.name)item.name=static_cast<wchar_t*>(memory.allocate(memory.user,0x40));
    item.rectangle=rectangle;item.frequency=0;
    MONITORINFOEXW info;info.cbSize=sizeof(info);
    if(!api.monitor_info(monitor,reinterpret_cast<MONITORINFO*>(&info))){
        format(item.name,u"UNKNOWN %dx%d",difference(rectangle.right,rectangle.left),difference(rectangle.bottom,rectangle.top));
        ++state.count;return TRUE;
    }
    DEVMODEW mode{};mode.dmSize=sizeof(mode);
    if(!api.display_settings(info.szDevice,ENUM_CURRENT_SETTINGS,&mode))mode.dmDisplayFrequency=0;
    else if(state.maximum_frequency<mode.dmDisplayFrequency)state.maximum_frequency=mode.dmDisplayFrequency;
    item.frequency=mode.dmDisplayFrequency;
    bool named=false;UINT32 path_count,mode_count;
    if(api.config_sizes(QDC_ONLY_ACTIVE_PATHS,&path_count,&mode_count)==ERROR_SUCCESS){
        auto* paths=static_cast<DISPLAYCONFIG_PATH_INFO*>(memory.allocate(memory.user,static_cast<std::size_t>(path_count)*sizeof(DISPLAYCONFIG_PATH_INFO)));
        auto* modes=static_cast<DISPLAYCONFIG_MODE_INFO*>(memory.allocate(memory.user,static_cast<std::size_t>(mode_count)*sizeof(DISPLAYCONFIG_MODE_INFO)));
        if(api.config_query(QDC_ONLY_ACTIVE_PATHS,&path_count,paths,&mode_count,modes,nullptr)==ERROR_SUCCESS){
            for(UINT32 n=0;n<path_count;++n){
                DISPLAYCONFIG_SOURCE_DEVICE_NAME source{};source.header.type=DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME;source.header.size=sizeof(source);source.header.adapterId=paths[n].sourceInfo.adapterId;source.header.id=paths[n].sourceInfo.id;
                if(api.config_device(&source.header)!=ERROR_SUCCESS || std::wcscmp(source.viewGdiDeviceName,info.szDevice)!=0)continue;
                DISPLAYCONFIG_TARGET_DEVICE_NAME target{};target.header.type=DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME;target.header.size=sizeof(target);target.header.adapterId=paths[n].targetInfo.adapterId;target.header.id=paths[n].targetInfo.id;
                if(api.config_device(&target.header)!=ERROR_SUCCESS)continue;
                const auto length=std::min<std::size_t>(8,std::wcslen(target.monitorFriendlyDeviceName));
                if(length==0 || !std::all_of(target.monitorFriendlyDeviceName,target.monitorFriendlyDeviceName+length,alphanumeric))continue;
                std::memcpy(item.name,target.monitorFriendlyDeviceName,length*2);item.name[length]=0;named=true;break;
            }
        }
        memory.release(memory.user,paths);memory.release(memory.user,modes);
    }
    if(!named){
        DISPLAY_DEVICEW device{};device.cb=sizeof(device);
        const wchar_t* begin=nullptr;std::size_t length=8;
        if(api.display_devices(info.szDevice,0,&device,EDD_GET_DEVICE_INTERFACE_NAME)){
            if(const auto* first=std::wcschr(device.DeviceID,L'#')){
                if(const auto* second=std::wcschr(first+1,L'#')){begin=first+1;length=std::min<std::size_t>(length,second-begin);}
            }
        }
        if(!begin){
            begin=info.szDevice;
            for(const auto* c=info.szDevice;*c;++c)if(alphanumeric(*c)){begin=c;break;}
            length=std::min<std::size_t>(length,std::wcslen(begin));
        }
        std::memcpy(item.name,begin,length*2);item.name[length]=0;
    }
    format(item.name+std::wcslen(item.name),u" %dHz %dp",mode.dmDisplayFrequency,difference(info.rcMonitor.bottom,info.rcMonitor.top));
    ++state.count;return TRUE;
}
int compare(const Monitor& a,const Monitor& b){
    if(a.rectangle.left<b.rectangle.left)return -1;
    if(a.rectangle.left>b.rectangle.left)return 1;
    return (a.rectangle.top>b.rectangle.top)-(a.rectangle.top<b.rectangle.top);
}
unsigned enumerate(State& state,const System& api,const font::RasterMemory& memory){
    state.count=0;state.maximum_frequency=0;Callback callback{&state,&api,&memory};
    if(!api.enumerate(nullptr,nullptr,monitor_callback,reinterpret_cast<LPARAM>(&callback)))return 4;
    if(state.count==0)return 5;
    std::qsort(state.monitors,state.count,sizeof(Monitor),sort_callback);return 0;
}
ThreadSystem windows_threads() noexcept{return {WaitForSingleObject,CloseHandle};}
void stop(Producer& state,const ThreadSystem& api){state.enabled.exchange(0,std::memory_order_seq_cst);api.wait(state.thread,INFINITE);api.close(state.thread);if(state.has_extra)api.close(state.extra);}
}
