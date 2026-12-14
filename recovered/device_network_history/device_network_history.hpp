#pragma once
#include "../device_history/device_history.hpp"
namespace neptune::devices::network_history {
struct Scratch {std::array<std::uint8_t,33> record;};
// 8C8C. current_status is read after the connect callback, never snapshotted
// before it. It names the successful device's original registry history key.
// Type index must be in the original 0..26 range. Strings fit 16/6/9 fields.
bool try_endpoints(ConnectionSettings&,const history::Io&,const std::uint16_t& current_status,
                   const char* ip,const char* port,const char* uuid,Scratch&);
}
