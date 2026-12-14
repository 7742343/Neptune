#pragma once
#include "../read_task_tables/read_task_tables.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
namespace neptune::reference_tasks {
using Memory=read_task_tables::Memory;
struct Node {
    std::uint64_t address,retained;
    std::uint32_t result,generation;
    const std::uint32_t* reference;
    std::uint8_t scheduled;std::array<std::uint8_t,7> padding;
    Node* next;
};
static_assert(sizeof(Node)==0x30&&offsetof(Node,next)==0x28);
struct State {
    Node* buckets;Node** due;std::int32_t capacity,due_count; // 2A6F10/18,2A6EB8,2A6F20
    std::uint32_t expired,alive; // 2A6F30,2A6EB4
    std::uint32_t generation_snapshot;std::uint8_t active; // 2A7948,2A5476
    std::uint32_t phase,index,batch_size; // 2A6F34,2A6F24,2A6F2C
};
void prepare(State&,const Memory&); // 746C8, 2048 buckets plus actual collision chains
void count(State&); // 7489C, does not free or clear live nodes
std::uint8_t begin(State&,std::uint32_t generation,const Memory&); // 53DCC, task 12
void insert(State&,std::uint64_t address,const std::uint32_t* reference,const Memory&); // 747D4
}
