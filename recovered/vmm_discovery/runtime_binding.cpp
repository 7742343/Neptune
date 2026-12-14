#include "runtime_binding.hpp"
#include "../vmm_runtime/vmm_runtime.hpp"
namespace neptune::vmm_discovery {
bool bind_original_runtime(InitializationEnvironment& e,std::uint32_t optimization){
    if(!vmm_runtime::ready())return false;
    const auto& table=vmm_runtime::exports();using E=vmm_runtime::Export;
    auto& d=e.discovery;
    d.memory.read=table.get<Read>(E::VMMDLL_MemReadEx);
    d.module=table.get<decltype(d.module)>(E::VMMDLL_Map_GetModuleFromNameU);
    d.exports=table.get<decltype(d.exports)>(E::VMMDLL_Map_GetEATU);
    d.imports=table.get<decltype(d.imports)>(E::VMMDLL_Map_GetIATU);
    d.free_map=table.get<decltype(d.free_map)>(E::VMMDLL_MemFree);
    e.information=table.get<ProcessInformation>(E::VMMDLL_ProcessGetInformation);
    e.refresh.config_set=table.get<decltype(e.refresh.config_set)>(E::VMMDLL_ConfigSet);
    e.rectangle_read=vmm_runtime::mem_read_ex();
    e.current_pid=&GetCurrentProcessId;e.sleep=&Sleep;
    return vmm_runtime::bind_memory(e.scatter,optimization);
}
}
