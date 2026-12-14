#include "target_selection.hpp"
#include "target_candidate.hpp"

namespace neptune::vmm_discovery {
TargetSelectionStatus select_target_once(TargetProcess& output,const TargetSelectionEnvironment& e){
    output={};
    if(!e.memory.handle||!e.memory.read||!e.information||!e.refresh.config_set||!e.refresh.failed_notice
        ||!e.system_head||(e.system_head&0xffff800000000007ull)!=0xffff800000000000ull)
        return TargetSelectionStatus::unavailable;
    auto refresh=e.refresh;refresh.vmm=e.memory.handle;
    memory::refresh(refresh,0x2001100000000000ull); //493B..4951
    memory::refresh(refresh,0x2001080000000000ull); //4951..4960
    TargetProcess best{};
    std::uint16_t counter=0;
    auto process=next_process(0,counter,e.system_head,e.offsets,e.memory);
    while(process){
        const auto flags=read_field_364(process,e.offsets,e.memory);
        if(target_flags_match(flags)){
            char name[16]{};read_process_name(process,name,e.offsets,e.memory);
            if(target_name_match(name)){
                const auto working_set=read_working_set_page(process,e.fields,e.mixing_word,e.memory);
                if(target_working_set_sufficient(working_set)){
                    const auto base=read_image_base(process,e.fields,e.mixing_word,e.memory);
                    if(target_image_base_valid(base)){
                        // Original39 reads E72B0 before the strict comparison,
                        // including losing candidates; creation time only for
                        // a winner. Do not use creation time to break ties.
                        const auto pid=read_aligned_field_374(process,e.offsets,e.memory);
                        if(target_replaces_previous(working_set,best.working_set)){
                            best={static_cast<std::uint32_t>(pid),flags,process,base,
                                read_create_time(process,e.fields,e.mixing_word,e.memory),working_set};
                        }
                    }
                }
            }
        }
        process=next_process(process,counter,e.system_head,e.offsets,e.memory);
        // Original 4AC7..4ACD tests only zero. E70D0 returns a nonzero head
        // after a failed/short/invalid link or counter rollover: revisit it,
        // retaining the selected candidate, until the list actually ends.
        // Do not turn that original continuation into a new failed scan.
    }
    if(!best.eprocess)return TargetSelectionStatus::not_found;
    if(!best.pid||(best.pid&0x80000000u)||!best.creation_time)
        return TargetSelectionStatus::identity_failed;
    // Original E7B10 compares the VMM view with the selected EPROCESS.
    // A missing/stale VMM record does NOT discard the kernel-list candidate:
    // the caller refreshes 0x2001000100000000 once, then enters E7524/45A8.
    // The image read (and later TargetReader instance checks) still has to
    // succeed. Do not replace this recovery with an early identity_failed.
    if(!process_matches_eprocess(e.memory.handle,best.pid,best.eprocess,e.information))
        memory::refresh(refresh,0x2001000100000000ull);
    output=best;
    return TargetSelectionStatus::found;
}
}
