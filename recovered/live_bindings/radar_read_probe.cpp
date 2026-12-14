#include "radar_read_binding.hpp"
#include "../business_read_cycle/business_read_cycle.hpp"
#include <cstdlib>
#include <cstring>
#include <iostream>
namespace F=neptune::frame_reads;
namespace B=neptune::business_read_cycle;
template<class T>void field(B::Actor& a,std::size_t at,T value){std::memcpy(reinterpret_cast<std::uint8_t*>(&a)+at,&value,sizeof(value));}
void require(bool value){if(!value)std::abort();}
int main(){
    wchar_t host[256]{};DWORD length=256;
    if(!GetComputerNameW(host,&length)||_wcsicmp(host,L"PC-20260922EB2"))return 90;
    neptune::web_radar::State radar;F::State frame{};
    neptune::live_bindings::RadarReads binding(radar,frame);require(binding.same_owner());
    neptune::memory::Batch batch{};neptune::memory::System memory{};F::Reader reader{batch,memory};
    neptune::object_task_reset::State identities{};B::ActorState state{};state.selected_identity=42;
    unsigned checks=0;
    for(unsigned i=0;i<64;++i){
        const std::uint8_t connected=i&1;radar.connected=connected;
        // Opposite test-only storage proves no copying/fallback is consumed.
        frame.chains.available=std::uint8_t(!connected);frame.time.milliseconds=1000;
        frame.chains.active=0;frame.chains.extra_root=0;frame.chains.extra_count=0;
        F::chains(frame,reader);require(frame.chains.mode==connected);++checks;
        B::Actor actor{};field<std::uint64_t>(actor,8,0x20000);field<std::uint32_t>(actor,0x58,42);
        field<std::uint8_t>(actor,0x98,1);field<std::int64_t>(actor,0x90,960);
        B::actor_prepare_first(actor,frame,identities,state,reader);
        require(neptune::business::field<std::uint8_t>(actor,0x8c)==connected);++checks;
        require(frame.chains.available==!connected&&binding.same_owner());++checks;
    }
    require(batch.count==0);
    std::cout<<"{\"status\":\"PASS\",\"checks\":"<<checks
        <<",\"connection_transitions\":64,\"real_shared_byte\":true,\"chain_consumer\":true,\"actor_interval_consumer\":true,\"copied_flag\":false,\"hardware\":false,\"whole_application\":false}\n";
}
