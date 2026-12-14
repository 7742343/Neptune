#include "device_enumeration.hpp"
#include <cstdlib>
#include <cstring>

namespace neptune::devices::enumeration {
void windows_sort(void* items,std::size_t count,std::size_t size,int(__cdecl* compare)(const void*,const void*)){
    // The original imports ntdll!qsort. Use that OS routine rather than changing
    // equal-key ordering to a different compiler runtime or stable_sort.
    static const Sort sort=[](){
        const auto address=::GetProcAddress(::GetModuleHandleW(L"ntdll.dll"),"qsort");
        Sort result;static_assert(sizeof(result)==sizeof(address));std::memcpy(&result,&address,sizeof(result));return result;
    }();
    sort(items,count,size,compare);
}
bool parse_friendly_name(const char* name,Port& output){
    const auto* begin=std::strrchr(name,'(');
    if(!begin)return false;
    ++begin;
    const auto length=std::strlen(begin);
    if(length<4||length>8||std::memcmp(begin,"COM",3)||begin[length-1]!=')')return false;
    for(std::size_t i=3;i+1<length;++i)
        if(static_cast<unsigned char>(begin[i]-'0')>9)return false;
    std::memcpy(output.path,"\\\\.\\",4);
    std::memcpy(output.path+4,begin,length-1);
    output.path[length+3]=0;
    return true;
}
bool scan(Ports& output,const Api& api){
    constexpr GUID ports_class{0x4d36e978,0xe325,0x11ce,{0xbf,0xc1,0x08,0x00,0x2b,0xe1,0x03,0x18}};
    output.count=0;
    const auto set=api.classes(&ports_class,nullptr,nullptr,DIGCF_PRESENT);
    if(set==INVALID_HANDLE_VALUE)return false;
    SP_DEVINFO_DATA info{};info.cbSize=sizeof(info);
    char enumerator[8],friendly[64];
    for(DWORD index=0;output.count<output.items.size()&&api.next(set,index,&info);++index){
        if(!api.property(set,&info,SPDRP_ENUMERATOR_NAME,nullptr,
                         reinterpret_cast<BYTE*>(enumerator),sizeof(enumerator),nullptr))continue;
        // Original memcmp length is five: excludes exactly "ACPI", not prefixes
        // such as "ACPIx", not lowercase names, and not all non-USB devices.
        if(!std::memcmp(enumerator,"ACPI",5))continue;
        if(!api.property(set,&info,SPDRP_FRIENDLYNAME,nullptr,
                         reinterpret_cast<BYTE*>(friendly),sizeof(friendly),nullptr))continue;
        if(parse_friendly_name(friendly,output.items[output.count]))++output.count;
    }
    api.destroy(set);
    api.sort(output.items.data(),output.count,sizeof(Port),history::compare_serial_names);
    return true;
}
}
