#pragma once
#include "../device_datagram/device_datagram.hpp"
namespace neptune::devices {
struct SerialState {DWORD transferred=0;}; // 28E198
struct SerialApi {
    decltype(&::CreateFileA) open=&::CreateFileA;
    decltype(&::CreateEventA) event=&::CreateEventA;
    decltype(&::SetupComm) setup=&::SetupComm;
    decltype(&::SetCommTimeouts) timeouts=&::SetCommTimeouts;
    decltype(&::GetCommState) get_state=&::GetCommState;
    decltype(&::SetCommState) set_state=&::SetCommState;
    decltype(&::PurgeComm) purge=&::PurgeComm;
    decltype(&::WriteFile) write=&::WriteFile;
    decltype(&::ReadFile) read=&::ReadFile;
    decltype(&::GetLastError) error=&::GetLastError;
    decltype(&::GetOverlappedResult) result=&::GetOverlappedResult;
    decltype(&::CancelIoEx) cancel=&::CancelIoEx;
    decltype(&::CloseHandle) close=&::CloseHandle;
};
void close_serial(Transport&,const SerialApi& = {}); // 9534
std::int32_t open_serial(Transport&,Exchange&,const char*,std::uint32_t baud,std::int32_t overlapped,const SerialApi& = {}); // 95C4
std::int32_t send_serial(Transport&,Exchange&,const Counter&,const void*,std::uint32_t,const SerialApi& = {}); // 944C
std::int32_t poll_serial(Transport&,Exchange&,SerialState&,const Counter&,std::uint8_t wait,ReplyParser,void*,const SerialApi& = {}); // A90C
}
