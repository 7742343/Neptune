#include "peripheral_results.hpp"
#include <array>
#include <cstdlib>
#include <cstring>
namespace neptune::peripheral_results {
namespace {
#include "messages.inc"
std::int64_t elapsed(std::int64_t a,std::int64_t b){
    auto bits=std::uint64_t(a)-std::uint64_t(b);std::int64_t result;std::memcpy(&result,&bits,8);return result;
}
// E9840 passes the current query_status to 10334, not a constant zero.
// Native CMP/SBB/AND/ADD at 10385 selects +1 below unsigned 3, else +4.
bool query_progress(std::uint8_t notification_pending,std::uint32_t query_status,State& s){
    if(notification_pending)return true;
    if(!s.progress_pending){s.progress_pending=1;s.progress_snapshot=s.progress_reference;return true;}
    s.progress_count+=query_status<3u?1u:4u;
    if(s.progress_count<1200u)return true;
    s.progress_count=0;
    if(s.progress_reference>s.progress_snapshot){s.progress_snapshot=s.progress_reference;return true;}
    return false;
}
}
const char16_t* message(Message m,std::int32_t language){return texts[static_cast<unsigned>(m)][static_cast<std::size_t>(language)];}
void consume(peripheral_reads::State& r,State& s,peripheral_reads::Buffers buffers,std::int64_t now,const Api& api){
    if(!r.due)return;
    bool failed=false;
    if(r.buffer_scheduled){
        auto* slot=buffers.samples+(r.buffer_counter%3u)*64u;
        if(r.buffer_bytes!=64){std::memset(slot,0,64);failed=true;}
        else if(r.phase)std::memcpy(slot,buffers.temporary,64);
        ++r.buffer_counter;
    }
    if(r.pointer_scheduled){
        if(r.pointer_bytes!=8){r.pointer_result[0]=0;failed=true;}
        else if(r.phase)r.pointer_result[0]=r.pointer_result[1];
    }
    if(r.query_scheduled){
        constexpr std::uint32_t mask=0x04040001;
        if(r.query_bytes!=4||(r.query_result&mask)!=mask){r.query_result=mask;failed=true;}
        if(s.require_remote_progress&&!query_progress(r.read_flagf0_value(),r.query_status,s)){
            std::memset(buffers.samples,0xff,0xc0);r.query_result=0x0200002c;
        }
        if(r.query_result==s.previous_query){if(++r.query_status==3u)s.publish_stable_query(r.query_result);}
        else {r.query_status=0;s.previous_query=r.query_result;}
    }
    if(!failed){
        s.last_communication=now;
        if(s.retries){s.retries=0;api.notice(api.user,message(Message::Restored,s.language),0);}
        return;
    }
    if(!s.last_communication){s.last_communication=now;return;}
    if(elapsed(now,s.last_communication)<=10000000)return;
    api.notice(api.user,message(Message::Error,s.language),0);
    api.notice(api.user,message(Message::Countdown,s.language),10u-s.retries);
    memory::refresh(api.refresh,0x2001001000000000ull);
    const auto old=s.retries;s.last_communication=now;s.retries=std::uint8_t(old+1u);
    if(old==10){api.terminate(api.user);std::abort();}
}
void consume(peripheral_reads::State& r,State& s,std::int64_t now,const Api& api){consume(r,s,peripheral_reads::buffers(r),now,api);}
}
