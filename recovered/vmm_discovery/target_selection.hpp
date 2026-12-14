#pragma once
#include "process_identity.hpp"
#include "process_layout.hpp"

namespace neptune::vmm_discovery {
// Startup's one selected process instance. PID is an ordinary process ID,
// never the kernel-access flag carried by the separate peripheral PID.
struct TargetProcess {
    std::uint32_t pid=0,flags=0;                   //28F054,28F070
    std::uint64_t eprocess=0,image_base=0;         //28F058,28F060
    std::uint64_t creation_time=0,working_set=0;
};
enum class TargetSelectionStatus {
    found,not_found,unavailable,incomplete_list,identity_failed
};
struct TargetSelectionEnvironment {
    Memory memory;
    const KernelOffsets& offsets;
    const EncodedProcessFields& fields;
    std::uint32_t mixing_word;
    std::uint64_t system_head;
    ProcessInformation information;
    memory::Refresh refresh;
};
// One4900 scan, using recovered E70D0/E7260/E7310/E7498/E7374/E72B0/E71AC
// and the observed strict working-set comparison. The outer500ms retry and
// subsequent target initialization belong to startup, not this transaction.
// PID binding is not a claim to recover4900's protected caller-home publication.
// Original E7B10 mismatch refreshes0x2001000100000000 and continues to45A8;
// it does not reject the selected kernel-list candidate. A broken/restarted
// process list restarts at its original head without discarding the best
// candidate; publication still waits for the original zero/end return. No server call.
TargetSelectionStatus select_target_once(TargetProcess&,const TargetSelectionEnvironment&);
}
