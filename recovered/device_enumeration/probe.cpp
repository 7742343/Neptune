#include "device_enumeration.hpp"
#include <cstring>
using namespace neptune::devices;
struct Input {char enumerator[128],friendly[128];std::int32_t enum_ok,name_ok;};
struct Event {std::uint32_t kind,index,property,capacity,result;};
struct Result {std::uint32_t available,count,bad,event_count;enumeration::Port ports[16];Event events[512];};
namespace {
const Input* inputs;std::uint32_t total,current;bool available;Result* result;
void event(std::uint32_t kind,std::uint32_t index=0,std::uint32_t property=0,std::uint32_t capacity=0,std::uint32_t status=0){
    if(result->event_count>=512){result->bad|=0x80;return;}
    result->events[result->event_count++]={kind,index,property,capacity,status};
}
HDEVINFO WINAPI classes(const GUID* guid,PCWSTR enumerator,HWND parent,DWORD flags){
    const GUID expected{0x4d36e978,0xe325,0x11ce,{0xbf,0xc1,0x08,0x00,0x2b,0xe1,0x03,0x18}};
    if(std::memcmp(guid,&expected,16)||enumerator||parent||flags!=2)result->bad|=1;
    event(1,0,0,flags,available?1:0);return available?reinterpret_cast<HDEVINFO>(0x1eb2):INVALID_HANDLE_VALUE;
}
BOOL WINAPI next(HDEVINFO handle,DWORD index,PSP_DEVINFO_DATA info){
    if(handle!=reinterpret_cast<HDEVINFO>(0x1eb2)||info->cbSize!=32)result->bad|=2;
    current=index;event(2,index,0,0,index<total);return index<total;
}
BOOL WINAPI property(HDEVINFO handle,PSP_DEVINFO_DATA info,DWORD prop,PDWORD type,PBYTE output,DWORD capacity,PDWORD required){
    if(handle!=reinterpret_cast<HDEVINFO>(0x1eb2)||info->cbSize!=32||type||required||current>=total)result->bad|=4;
    if((prop!=SPDRP_ENUMERATOR_NAME&&prop!=SPDRP_FRIENDLYNAME)||capacity!=(prop==SPDRP_ENUMERATOR_NAME?8u:64u))result->bad|=8;
    const auto& input=inputs[current];const auto* text=prop==SPDRP_ENUMERATOR_NAME?input.enumerator:input.friendly;
    const auto length=std::strlen(text);const auto success=(prop==SPDRP_ENUMERATOR_NAME?input.enum_ok:input.name_ok)&&length+1<=capacity;
    if(success)std::memcpy(output,text,length+1);
    event(3,current,prop,capacity,success);return success;
}
BOOL WINAPI destroy(HDEVINFO handle){
    if(handle!=reinterpret_cast<HDEVINFO>(0x1eb2))result->bad|=16;
    event(4);return TRUE;
}
}
extern "C" __declspec(dllexport) void enumeration_probe(const Input* rows,std::uint32_t size,std::uint32_t valid,Result* output){
    inputs=rows;total=size;available=valid!=0;result=output;*output={};
    enumeration::Ports ports{};const enumeration::Api api{classes,next,property,destroy};
    output->available=enumeration::scan(ports,api);output->count=ports.count;
    std::memcpy(output->ports,ports.items.data(),sizeof(output->ports));
}
extern "C" __declspec(dllexport) std::uint32_t enumeration_parse(const char* input,char* output){
    enumeration::Port value;std::memcpy(value.path,output,12);
    const auto accepted=enumeration::parse_friendly_name(input,value);
    std::memcpy(output,value.path,12);return accepted;
}
