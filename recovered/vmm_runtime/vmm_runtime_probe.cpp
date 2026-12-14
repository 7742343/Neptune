#include "vmm_runtime.hpp"
#include "../frame_reads/frame_reads.hpp"
#include <cwchar>
#include <iostream>
#include <string>
#include <vector>
namespace V=neptune::vmm_runtime;
namespace M=neptune::memory;
namespace F=neptune::frame_reads;
namespace {
std::string utf8(const wchar_t* value){
    const int count=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,value,-1,nullptr,0,nullptr,nullptr);
    if(count<=0)return {};
    std::string result(static_cast<std::size_t>(count),0);
    WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,value,-1,result.data(),count,nullptr,nullptr);
    result.pop_back();return result;
}
struct Session {M::Handle handle;~Session(){V::exports().get<V::Close>(V::Export::VMMDLL_Close)(handle);}};
struct Scatter {M::Batch& batch;const M::System& system;~Scatter(){M::close(&batch.scatter,system);}};
bool no_custom(const M::System& system){
    const auto& x=system.operations[1];return !x.initialize&&!x.clear&&!x.close&&!x.execute&&!x.execute_read&&!x.prepare_read&&!x.prepare_write&&!system.convert;
}
template<class Function>std::uintptr_t address(Function function){std::uintptr_t value;std::memcpy(&value,&function,sizeof(value));return value;}
bool exact_standard(const M::System& system){
    const auto& x=system.operations[0];const auto& a=V::exports().addresses;
    return address(x.initialize)==a[static_cast<std::size_t>(V::Export::VMMDLL_Scatter_Initialize)]&&
        address(x.clear)==a[static_cast<std::size_t>(V::Export::VMMDLL_Scatter_Clear)]&&
        address(x.close)==a[static_cast<std::size_t>(V::Export::VMMDLL_Scatter_CloseHandle)]&&
        address(x.execute)==a[static_cast<std::size_t>(V::Export::VMMDLL_Scatter_Execute)]&&
        address(x.prepare_read)==a[static_cast<std::size_t>(V::Export::VMMDLL_Scatter_PrepareEx)]&&
        address(x.prepare_write)==a[static_cast<std::size_t>(V::Export::VMMDLL_Scatter_PrepareWriteEx)]&&x.execute_read;
}
}
int wmain(int argc,wchar_t** argv){
    wchar_t hostname[256]{};DWORD hostname_bytes=256;
    if(!GetComputerNameW(hostname,&hostname_bytes)||_wcsicmp(hostname,L"PC-20260922EB2"))return 90;
    if(argc!=2&&argc!=6){std::cerr<<"Usage: vmm_runtime_probe <absolute-runtime-dir> [--read|--world <existing-device> <pid> <address>]\n";return 2;}
    if(argc==6&&std::wcscmp(argv[2],L"--read")&&std::wcscmp(argv[2],L"--world"))return 2;
    const auto result=V::load_checked(argv[1]);
    if(!result.ready){
        std::cout<<"{\"status\":\"LOAD_FAILED\",\"library_error\":"<<result.library_error<<",\"validation_error\":"<<result.validation_error
                 <<",\"missing_required\":\""<<(result.missing_required_export?result.missing_required_export:"")<<"\"}\n";return 1;
    }
    M::System zero{},optimized{};const bool bound=V::bind_memory(zero,0)&&V::bind_memory(optimized,1);
    const bool mapping=bound&&zero.optimization==0&&optimized.optimization==1&&no_custom(zero)&&no_custom(optimized)&&exact_standard(zero)&&exact_standard(optimized);
    std::cout<<"{\"status\":\""<<(mapping?"BINDING_PASS":"BINDING_FAIL")<<"\",\"resolved\":"<<result.resolved
             <<",\"required_resolved\":"<<result.required_resolved<<",\"iat_replacements\":"<<result.iat_replacements
             <<",\"custom_bound\":false,\"standard_slot_identity\":"<<(mapping?"true":"false")
             <<",\"dll_hash_lock\":false,\"exports\":[";
    for(std::size_t i=0;i<V::export_count;++i){
        const auto& item=V::descriptors()[i];if(i)std::cout<<',';
        std::cout<<"{\"name\":\""<<item.name<<"\",\"slot\":\"0x"<<std::hex<<item.original_slot
                 <<"\",\"address\":\"0x"<<V::exports().addresses[i]<<std::dec<<"\"}";
    }
    std::cout<<"],\"real_memory_io\":false,\"whole_application\":false}\n";
    if(!mapping)return 1;
    if(argc==2)return 0;
    const auto device=utf8(argv[3]);const auto pid=static_cast<std::uint32_t>(std::stoull(argv[4],nullptr,0));
    const auto va=static_cast<std::uint64_t>(std::stoull(argv[5],nullptr,0));
    const char* arguments[]={"","-device",device.c_str()};
    Session session{V::exports().get<V::Initialize>(V::Export::VMMDLL_Initialize)(3,arguments)};
    if(!session.handle){std::cout<<"{\"status\":\"DEVICE_INITIALIZATION_FAILED\",\"binding_pass\":true,\"real_memory_io\":false}\n";return 3;}
    M::Batch batch{};Scatter cleanup{batch,optimized};
    if(!M::initialize(&batch.scatter,session.handle,pid,0x101,optimized)){
        std::cout<<"{\"status\":\"SCATTER_INITIALIZATION_FAILED\",\"binding_pass\":true,\"real_memory_io\":false}\n";return 4;
    }
    const auto direct=V::mem_read_ex();bool equal=false;std::int32_t execute_result=0;
    std::uint32_t read_a=0,read_b=0;DWORD expected_a_bytes=0,expected_b_bytes=0;
    if(!std::wcscmp(argv[2],L"--read")){
        std::uint64_t expected=0xccccccccccccccccULL,actual=expected;
        const auto expected_ok=direct(reinterpret_cast<void*>(session.handle),pid,va,reinterpret_cast<PBYTE>(&expected),8,&expected_a_bytes,0x101);
        const auto prepare_ok=M::read_u64(batch,va,&actual,optimized);
        execute_result=M::execute_read(&batch.scatter,0xdeadbeef,optimized);
        // read_u64's original ABI intentionally supplies no bytes-read output.
        equal=expected_ok&&expected_a_bytes==8&&prepare_ok&&execute_result&&expected==actual&&batch.count==1;
    }else{
        F::State frame{};frame.world.object=va;F::Reader reader{batch,optimized};
        std::uint64_t expected_a=0;std::uint32_t expected_b=0;
        const auto first=direct(reinterpret_cast<void*>(session.handle),pid,va+0x1dc,reinterpret_cast<PBYTE>(&expected_a),8,&expected_a_bytes,0x101);
        const auto second=direct(reinterpret_cast<void*>(session.handle),pid,va+0x19c,reinterpret_cast<PBYTE>(&expected_b),4,&expected_b_bytes,0x101);
        F::world(frame,reader);execute_result=M::execute_read(&batch.scatter,0xdeadbeef,optimized);
        read_a=frame.world.pair_bytes;read_b=frame.world.marker_bytes;
        equal=first&&second&&execute_result&&read_a==8&&read_b==4&&expected_a_bytes==8&&expected_b_bytes==4&&
              frame.world.pair==expected_a&&frame.world.marker==expected_b&&batch.count==2&&frame.world.scheduled;
    }
    equal=equal&&batch.scatter.kind==0&&batch.scatter.requested_kind==1;
    std::cout<<"{\"status\":\""<<(equal?"REAL_CONSUMER_PASS":"REAL_CONSUMER_FAIL")<<"\",\"consumer\":\""
             <<(!std::wcscmp(argv[2],L"--read")?"memory::read_u64":"frame_reads::world")<<"\",\"request_count\":"<<batch.count
             <<",\"kind\":"<<batch.scatter.kind<<",\"requested_kind\":"<<batch.scatter.requested_kind<<",\"execute_result\":"<<execute_result
             <<",\"bytes_a\":"<<read_a<<",\"bytes_b\":"<<read_b<<",\"direct_bytes_a\":"<<expected_a_bytes<<",\"direct_bytes_b\":"<<expected_b_bytes
             <<",\"real_memory_io\":true,\"physical_dma\":null,\"game_acceptance\":false,\"whole_application\":false}\n";
    return equal?0:5;
}
