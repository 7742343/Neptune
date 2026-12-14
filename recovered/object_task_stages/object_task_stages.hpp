#pragma once
#include "../read_tasks/read_tasks.hpp"
#include "../object_name_cache/object_name_cache.hpp"
#include <cstring>
namespace neptune::object_task_stages {
struct RemoteList {std::uint64_t address;std::int32_t count;};
struct Circle {std::array<float,2> center;float radius;};
struct Bounds {std::uint64_t retained;std::uint32_t extent,category;}; // original owner 2A7570, extent +8/category +C
static_assert(sizeof(Bounds)==16&&offsetof(Bounds,category)==12);
struct State {
    std::uint32_t value; // 2A5448
    RemoteList circles;std::uint64_t circle; // 2A5450/58,2A5460
    Circle inner,outer; // 2A5468/70,2A5478/80
    RemoteList values; // 2A5488/90
    std::array<std::uint32_t,256> retained,received; // 2A54A0,2A58A0
    std::uint32_t bytes; // 2A5CA0
    std::uint64_t auxiliary;std::array<std::uint32_t,4> auxiliary_values;std::uint32_t auxiliary_bytes;
    // 2A5CA8,2A5CB0,2A5CC0
    const Bounds* bounds;
};
// The original bounds are the prefix of a complete catalog Entry. Read its
// representation without inventing a Bounds object inside an Entry. The old
// 16-byte Bounds remains only for isolated algorithm tests, never for payloads.
struct BoundsView {
    const void* address;
    BoundsView(const Bounds& b) noexcept:address(&b){}
    BoundsView(const object_names::Entry& e) noexcept:address(&e){}
    explicit BoundsView(const void* p) noexcept:address(p){}
    template<class T>T at(std::size_t offset) const noexcept {
        T value;std::memcpy(&value,static_cast<const std::uint8_t*>(address)+offset,sizeof(value));return value;
    }
    std::uint32_t extent() const noexcept{return at<std::uint32_t>(8);}
    std::uint32_t category() const noexcept{return at<std::uint32_t>(12);}
    const char16_t* name() const noexcept{return at<const char16_t*>(0x18);}
    const char* payload() const noexcept{return at<const char*>(0x20);}
};
// A view of the original pointer slot, not a second pointer to synchronize.
// Production binds Cache::first; standalone probes retain their original ABI.
class BoundsSlot {
    const Bounds** isolated_=nullptr;
    object_names::Entry** catalog_=nullptr;
public:
    explicit BoundsSlot(const Bounds*& p) noexcept:isolated_(&p){}
    explicit BoundsSlot(object_names::Entry*& p) noexcept:catalog_(&p){}
    BoundsView get() const noexcept {
        return BoundsView(catalog_?static_cast<const void*>(*catalog_):static_cast<const void*>(*isolated_));
    }
    BoundsSlot& operator=(BoundsView v) noexcept {
        if(catalog_)*catalog_=static_cast<object_names::Entry*>(const_cast<void*>(v.address));
        else *isolated_=static_cast<const Bounds*>(v.address);
        return *this;
    }
    BoundsSlot& operator=(object_names::Entry* p) noexcept{return *this=BoundsView(p);}
    bool operator==(BoundsView v) const noexcept{return get().address==v.address;}
    const void* storage() const noexcept{return catalog_?static_cast<const void*>(catalog_):static_cast<const void*>(isolated_);}
};
// Actual production fields, excluding the pointer already owned by Cache.
struct Storage {
    std::uint32_t value=0;
    RemoteList circles{};std::uint64_t circle=0;
    Circle inner{},outer{};
    RemoteList values{};
    std::array<std::uint32_t,256> retained{},received{};
    std::uint32_t bytes=0;
    std::uint64_t auxiliary=0;std::array<std::uint32_t,4> auxiliary_values{};std::uint32_t auxiliary_bytes=0;
};
struct StateView {
    std::uint32_t& value;
    RemoteList& circles;std::uint64_t& circle;
    Circle &inner,&outer;
    RemoteList& values;
    std::array<std::uint32_t,256> &retained,&received;
    std::uint32_t& bytes;
    std::uint64_t& auxiliary;std::array<std::uint32_t,4>& auxiliary_values;std::uint32_t& auxiliary_bytes;
    BoundsSlot bounds;
private:
    template<class T>StateView(T& s,BoundsSlot slot) noexcept
        :value(s.value),circles(s.circles),circle(s.circle),inner(s.inner),outer(s.outer),values(s.values),
         retained(s.retained),received(s.received),bytes(s.bytes),auxiliary(s.auxiliary),
         auxiliary_values(s.auxiliary_values),auxiliary_bytes(s.auxiliary_bytes),bounds(slot){}
public:
    StateView(State& s) noexcept:StateView(s,BoundsSlot(s.bounds)){}
    StateView(Storage& s,object_names::Entry*& p) noexcept:StateView(s,BoundsSlot(p)){}
};
bool valid_circle(const Circle&,BoundsView); // complete 37B78
void prepare(read_tasks::State&,StateView,const frame_reads::Reader&); // 534D8
void consume(read_tasks::State&,StateView); // 53744
}
