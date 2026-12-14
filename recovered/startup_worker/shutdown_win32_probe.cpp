#include "shutdown_win32.hpp"
#include "../vmm_runtime/vmm_runtime.hpp"
#include <cstdio>
#include <cwchar>

using neptune::recovered::Win32ShutdownOwner;
DWORD WINAPI repeat_entry(void* owner) {
    static_cast<Win32ShutdownOwner*>(owner)->begin();
}
int wmain(int argc,wchar_t** argv) {
    if(argc<2) return 20;
    std::atomic<std::uint64_t> flags{0};
    Win32ShutdownOwner owner(flags);
    if(std::wcscmp(argv[1],L"--repeat")==0) {
        flags.store(UINT64_C(0x8000000000000001));
        DWORD id=0;HANDLE thread=CreateThread(nullptr,0,repeat_entry,&owner,0,&id);
        if(!thread) return 21;
        const auto waited=WaitForSingleObject(thread,3000);
        DWORD code=0xffffffff;const auto queried=GetExitCodeThread(thread,&code);
        CloseHandle(thread);
        if(waited!=WAIT_OBJECT_0||!queried||code!=0||flags.load()!=UINT64_C(0x8000000000000001)) return 22;
        std::puts("{\"case\":\"repeat\",\"thread_exit\":0,\"parent_survived\":true,\"flags_preserved\":true}");
        return 0;
    }
    if(std::wcscmp(argv[1],L"--loaded-first")==0) {
        if(argc!=3) return 23;
        const auto loaded=neptune::vmm_runtime::load_checked(argv[2]);
        if(!loaded.ready) return 24;
        if(!neptune::vmm_runtime::exports().get<neptune::vmm_runtime::CloseAll>(
            neptune::vmm_runtime::Export::VMMDLL_CloseAll)) return 25;
        std::puts("{\"case\":\"loaded-first\",\"original_libraries_loaded\":true,\"close_all_export_bound\":true}");
        std::fflush(stdout);owner.begin();
    }
    if(std::wcscmp(argv[1],L"--first")==0) {
        std::puts("{\"case\":\"first\",\"flags_before\":0}");
        std::fflush(stdout);owner.begin();
    }
    if(std::wcscmp(argv[1],L"--delay")==0) {
        std::puts("{\"case\":\"delay\",\"sleep_ms\":500}");
        std::fflush(stdout);owner.delayed_termination();return 26;
    }
    return 27;
}
