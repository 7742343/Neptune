#include "sharing_local.hpp"
#include <bit>
#include <cstring>
namespace neptune::business_read_cycle {
bool update_offline_sharing(SharingLocalState& s,position_sharing::State& shared,std::int64_t now){
    std::uint64_t connection;
    std::memcpy(&connection,shared.reserved_0000.data(),sizeof(connection));
    if(connection||InterlockedCompareExchange(&shared.active_identifier,0,0))return false;
    const auto elapsed=std::bit_cast<std::int64_t>(std::uint64_t(now)-std::uint64_t(s.last_poll));
    if(elapsed>1000){
        s.last_poll=now;
        position_sharing::reset_for_missing_actor(shared);
    }
    if(s.was_connected){
        auto* bytes=reinterpret_cast<std::uint8_t*>(&shared);
        std::memset(bytes+0x29c5bc-0x296840,0,0x6e0);
        std::memset(bytes+0x29cd10-0x296840,0,0x14a0);
        std::memset(bytes+0x296900-0x296840,0,8);
        s.last_world_time=0;s.last_send=0;s.discrepancy_world_time=0;
        s.discrepancy_since=0;s.stable_count=0;
    }
    s.was_connected=0;
    //56770 sees no connection and branches56ADC ->56AE4. Do not delete the
    //selected-motion stage, and do not enter the send-only32DE0/32DF0 visitors.
    return true;
}
}
