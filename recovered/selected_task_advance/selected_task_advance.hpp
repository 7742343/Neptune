#pragma once
#include "../remaining_task_stages/selected_stages.hpp"

namespace neptune::selected_task_advance {
// A live view of the 0x2C configuration bytes at original RVA 2A6280.
// With object_catalog's options owner, base is catalog.state.options + 0x80.
// No configuration snapshot, fallback values or independent option owner.
struct Configuration {const std::uint8_t* base;};
struct State {
    std::array<std::int32_t,11> counts; // 2A6B30..2A6B58
    std::array<std::uint64_t,3> attachment_masks; // 2A6D48..2A6D58
    std::array<std::uint64_t,3> weapon_masks; // 2A6D70..2A6D80
};
// Complete 52D08. The prepare/consume producer contract supplies kinds 1..11
// for nonzero item entries, and at most six attachments for each weapon.
void merge(read_tasks::State&,remaining_task_stages::SelectedState&,State&,
           const frame_reads::State&,const Configuration&,
           const classification_tables::Catalog&);
// Complete task5 advance, 5173C. retain_request is written only on completion.
// Pending tasks use the real 51A64 expiry; normal completion calls merge.
std::uint8_t advance(read_tasks::State&,remaining_task_stages::SelectedState&,
                     State&,frame_reads::State&,const Configuration&,
                     const classification_tables::Catalog&,
                     std::uint8_t* retain_request);
}
