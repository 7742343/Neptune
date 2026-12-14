#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "../identity_task_advance/identity_task_advance.hpp"
#include "../startup_environment/startup_environment.hpp"

namespace neptune::startup_business {
struct Request {
    std::uint32_t identifier;
    std::uint8_t operation;
    std::uint8_t retained[3];
    Request* next;
};
static_assert(sizeof(Request)==0x10&&offsetof(Request,next)==8);
struct Queue {
    Request* head=nullptr; //28F0A0
    Request* tail=nullptr; //28F0A8
    CRITICAL_SECTION lock{}; //28F0B0
};
// The table pointer is the existing identity consumer's 28F0D8, not a copy.
// Initialize once on the startup thread; destroy only after all users exit.
class Storage {
    identity_task_advance::State& identities_;
    object_task_reset::Memory memory_{};
    bool initialized_=false;
public:
    CRITICAL_SECTION identity_lock{}; //28F0E0
    Queue requests;
    explicit Storage(identity_task_advance::State& state) noexcept:identities_(state){}
    ~Storage();
    Storage(const Storage&)=delete;
    Storage& operator=(const Storage&)=delete;
    // Exact local order: 1A38C then 1C63C. No account or remote operation.
    void initialize(const object_task_reset::Memory&);
    // Local replacement for the remote black/white-list store. Only the two
    // persistent user marks are stored; live retained/generation flags are not.
    // Restore before publishing local_ready. save_marks requires identity_lock.
    std::int32_t load_marks(const recovered::StartupEnvironment&);
    std::int32_t save_marks(const recovered::StartupEnvironment&);
    static constexpr const char* marks_key="local_account_marks_v1";
    // Full 1C5C0; local marks enqueue uses this same head/tail/lock.
    void enqueue(std::uint32_t identifier,std::uint8_t operation);
    bool initialized() const noexcept{return initialized_;}
    identity_task_advance::AccountFlag* flags() const noexcept{return identities_.account_flags;}
};
}
