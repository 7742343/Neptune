#include "date_formatter.hpp"
#include "../text_format_ansi/text_format_ansi.hpp"
#include <windows.h>
namespace neptune::vmm_discovery {
char* format_startup_time(std::uint64_t value,char* output){
    FILETIME input{static_cast<DWORD>(value),static_cast<DWORD>(value>>32)},local;
    SYSTEMTIME time;
    FileTimeToLocalFileTime(&input,&local);
    FileTimeToSystemTime(&local,&time);
    const std::uint64_t args[]={time.wYear,time.wMonth,time.wDay,time.wHour,time.wMinute,time.wSecond};
    text_ansi::format(output,"%d-%02d-%02d %02d:%02d:%02d",args);
    return output;
}
}
