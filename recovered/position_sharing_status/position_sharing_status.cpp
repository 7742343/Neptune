#include "position_sharing_status.hpp"
#include "status_labels.hpp"
#include "../text_format/text_format.hpp"

namespace neptune::position_sharing {
namespace {
std::uint64_t pointer(const char16_t* p){return reinterpret_cast<std::uintptr_t>(p);}
LONG read(LONG& value){return InterlockedCompareExchange(&value,0,0);}
void copy(char16_t* out,const char16_t* value){
    const std::uint64_t args[]{pointer(value)};text::format(out,u"%s",args);
}
const char16_t* exchange(const char16_t*& slot,const char16_t* value){
    return static_cast<const char16_t*>(InterlockedExchangePointer(
        static_cast<void* volatile*>(static_cast<void*>(&slot)),const_cast<char16_t*>(value)));
}
}
UiBindings bindings(UiState& state) noexcept {
    return {&state.connected,state.text.status.data(),state.text.traffic.data(),state.text.speed.data()};
}
void format_byte_rate(char16_t* out,std::int32_t value){
    if(value<1024){
        const std::uint64_t args[]{static_cast<std::uint32_t>(value)};
        text::format(out,u"%ld B/s",args);
    }else if(value<10240){
        const auto scaled=static_cast<std::int32_t>((std::int64_t{value}*100)/1024);
        const std::uint64_t args[]{static_cast<std::uint32_t>(scaled/100),static_cast<std::uint32_t>(scaled%100)};
        text::format(out,u"%d.%02d KB/s",args);
    }else if(value<102400){
        const auto scaled=static_cast<std::int32_t>((std::int64_t{value}*10)/1024);
        const std::uint64_t args[]{static_cast<std::uint32_t>(scaled/10),static_cast<std::uint32_t>(scaled%10)};
        text::format(out,u"%d.%d KB/s",args);
    }else{
        const std::uint64_t args[]{static_cast<std::uint32_t>(value)>>10};
        text::format(out,u"%ld KB/s",args);
    }
}
const char16_t* publish_status(UiSource& source,UiState& ui){
    auto& output=ui.text;const auto next=output.buffer_index^1u;
    const auto phase=read(source.connection_status);
    if(source.protocol_mismatch){
        for(std::size_t language=0;language<13;++language){
            copy(output.status_buffers[language][next].data(),status_labels::protocol[language]);
            copy(output.traffic_buffers[language][next].data(),status_labels::traffic_empty[language]);
            copy(output.speed_buffers[language][next].data(),status_labels::speed_empty[language]);
        }
        // Original mismatch branch deliberately leaves 28F153 unchanged.
    }else{
        const auto label=static_cast<std::uint32_t>(phase)-1u<3u?phase:0;
        const auto rtt=read(source.round_trip_ms);
        const auto transmitted=read(source.transmitted_packets_per_second);
        const auto received=read(source.received_packets_per_second);
        const auto transmitted_bytes=read(source.transmitted_bytes_per_second);
        const auto received_bytes=read(source.received_bytes_per_second);
        ui.connected=static_cast<std::uint8_t>(phase==3);
        char16_t received_rate[32]{},transmitted_rate[32]{};
        if(phase==3){format_byte_rate(received_rate,received_bytes);format_byte_rate(transmitted_rate,transmitted_bytes);}
        for(std::size_t language=0;language<13;++language){
            auto* status=output.status_buffers[language][next].data();
            if(phase==3&&source.description_enabled){
                const std::uint64_t args[]{pointer(status_labels::states[label][language]),pointer(source.peer_description.data())};
                text::format(status,u"%s - %s",args);
            }else copy(status,status_labels::states[label][language]);
            auto* traffic=output.traffic_buffers[language][next].data();
            auto* speed=output.speed_buffers[language][next].data();
            if(phase==3){
                const std::uint64_t counters[]{static_cast<std::uint32_t>(rtt),static_cast<std::uint32_t>(received),static_cast<std::uint32_t>(transmitted)};
                text::format(traffic,status_labels::traffic[language],counters);
                const std::uint64_t rates[]{pointer(received_rate),pointer(transmitted_rate)};
                text::format(speed,status_labels::speed[language],rates);
            }else{copy(traffic,status_labels::traffic_empty[language]);copy(speed,status_labels::speed_empty[language]);}
        }
    }
    const char16_t* previous=nullptr;
    for(std::size_t language=0;language<13;++language){
        exchange(output.status[language],output.status_buffers[language][next].data());
        exchange(output.traffic[language],output.traffic_buffers[language][next].data());
        previous=exchange(output.speed[language],output.speed_buffers[language][next].data());
    }
    output.buffer_index=next;
    return previous;
}
}
