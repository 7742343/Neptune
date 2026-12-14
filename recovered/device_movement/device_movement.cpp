#include "device_movement.hpp"
#include "device_labels.hpp"
#include "../graphics_math/trig.hpp"
#include "../text_format/text_format.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <immintrin.h>

namespace neptune::devices {
namespace {
float value(std::uint32_t bits){float f;std::memcpy(&f,&bits,4);return f;}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float div(float a,float b){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a),_mm_set_ss(b)));}
std::int32_t rounded(float v){return _mm_cvttss_si32(_mm_round_ps(_mm_set_ss(v),8));}
float from_i64(std::int64_t v){return _mm_cvtss_f32(_mm_cvtsi64_ss(_mm_setzero_ps(),v));}
std::int64_t signed_bits(std::uint64_t v){std::int64_t r;std::memcpy(&r,&v,8);return r;}
std::int32_t default_check(void*,std::uint8_t){return 1;}
std::int32_t default_move(void*,std::uint16_t,std::uint16_t){return 0;}
std::int32_t default_byte(void*,std::uint8_t){return 0;}
std::int32_t default_word(void*,std::uint16_t){return 0;}
std::int32_t default_reconnect(void*){return 0;}
void toast(Runtime& r,const Environment& e,const char16_t* const* labels){e.toast(e.user,labels[r.current_language()],nullptr,0);}
void toast(Runtime& r,const Environment& e,const char16_t* const* labels,std::uint32_t arg){const std::uint64_t slots[]{arg};e.toast(e.user,labels[r.current_language()],slots,1);}
}
Path movement_path(){
    Path result;const auto c=graphics_math::cosine(value(0x3c4d1131)),s=graphics_math::sine(value(0x3c4d1131));
    float x=1.0f,y=0.0f;std::int32_t sum_x=0,sum_y=0;
    for(std::uint32_t i=0;i<502;++i){
        const auto next_y=add(mul(x,s),mul(y,c));
        x=sub(mul(x,c),mul(y,s));y=next_y;
        const auto error_x=sub(mul(sub(x,1.0f),80.0f),static_cast<float>(sum_x));
        const auto error_y=sub(mul(y,80.0f),static_cast<float>(sum_y));
        auto dx=std::clamp(rounded(error_x),-2,2),dy=std::clamp(rounded(error_y),-2,2);
        if(dx==0 && dy==0){
            if(std::fabs(error_x)>=std::fabs(error_y))dx=error_x>=0.0f?1:-1;
            else dy=error_y>=0.0f?1:-1;
        }
        sum_x+=dx;sum_y+=dy;result.steps[result.count++]={static_cast<std::int8_t>(dx),static_cast<std::int8_t>(dy)};
    }
    while((sum_x!=0 || sum_y!=0) && result.count<512){
        const auto dx=std::clamp(-sum_x,-2,2),dy=std::clamp(-sum_y,-2,2);
        sum_x+=dx;sum_y+=dy;result.steps[result.count++]={static_cast<std::int8_t>(dx),static_cast<std::int8_t>(dy)};
    }
    return result;
}
void reset_dispatch(Driver& d){
    d.check=default_check;d.move=default_move;d.operation_c8=default_byte;d.operation_d0=default_byte;
    d.right_button=default_byte;d.operation_e0=default_word;d.reconnect=default_reconnect;
}
bool is_reset_dispatch(const Driver& d){return d.check==default_check && d.move==default_move && d.operation_c8==default_byte && d.operation_d0==default_byte && d.right_button==default_byte && d.operation_e0==default_word && d.reconnect==default_reconnect;}
const char16_t* publish_status(Status& state,std::uint16_t value,std::int32_t rate){
    const auto type=static_cast<std::uint8_t>(value),status=static_cast<std::uint8_t>(value>>8);
    state.connected=status<=2;state.value=value;state.buffer_index^=1;
    const char16_t* previous=nullptr;
    for(std::uint32_t language=0;language<13;++language){
        const std::uint64_t args[]{reinterpret_cast<std::uintptr_t>(labels::device_names[type]),reinterpret_cast<std::uintptr_t>(labels::status_names[language*8+status]),static_cast<std::uint32_t>(rate)};
        auto* output=state.buffers[language][state.buffer_index];
        text::format(output,(status==2?labels::rate_format:labels::status_format)[language],args);
        previous=state.displayed[language].exchange(output);
    }
    return previous;
}
void close_transport(Transport& t,const Environment& e){
    if(t.socket!=INVALID_SOCKET){e.close_socket(t.socket);t.socket=INVALID_SOCKET;}
    if(t.serial!=INVALID_HANDLE_VALUE){
        if(t.pending){e.cancel_io(t.serial,&t.overlapped);DWORD count=0;e.overlapped_result(t.serial,&t.overlapped,&count,TRUE);t.pending=0;}
        e.close_handle(t.serial);t.serial=INVALID_HANDLE_VALUE;
    }
    if(t.overlapped.hEvent){e.close_handle(t.overlapped.hEvent);t.overlapped.hEvent=nullptr;}
}
void disconnect(Runtime& r,const Environment& e){close_transport(r.transport,e);reset_dispatch(r.driver);publish_status(r.status,0x600,0);}
std::int32_t reconnect_now(Runtime& r,const Environment& e){
    if(r.reconnecting.load()!=0)return -1;
    const auto result=r.driver.reconnect(r.driver.user);
    if(result<0){
        toast(r,e,labels::reconnect_failed);
        if((r.reconnecting.fetch_or(1)&1)==0){
            const auto callback=r.driver.reconnect;auto* user=r.driver.user;
            disconnect(r,e);
            const auto handle=e.launch(e.user,ThreadKind::reconnect,callback,user);
            e.close_handle(reinterpret_cast<HANDLE>(handle));
        }
    }else{
        toast(r,e,labels::reconnect_success);toast(r,e,labels::reconnect_advice);
    }
    return result;
}
std::uint32_t reconnect_worker(Runtime& r,const Environment& e,Reconnect reconnect,void* user){
    for(std::uint32_t attempt=1;attempt<=3;++attempt){
        const std::uint64_t args[]{static_cast<std::uint32_t>(labels::retry_seconds[attempt-1]),attempt};
        e.toast(e.user,labels::retry_wait[r.current_language()],args,2);
        e.sleep(labels::retry_seconds[attempt-1]*1000u);
        if(reconnect(user)>=0){
            toast(r,e,labels::retry_success,attempt);toast(r,e,labels::reconnect_advice);r.reconnecting.store(0);return 0;
        }
        toast(r,e,labels::retry_failed,attempt);toast(r,e,labels::reconnect_advice);
    }
    disconnect(r,e);toast(r,e,labels::retry_exhausted);r.reconnecting.store(0);return 0;
}
std::int32_t check(Runtime& r,const Environment& e,std::uint8_t wait){
    auto result=r.driver.check(r.driver.user,wait);
    if(result<0 && wait==0){result=reconnect_now(r,e);if(result>=0)result=1;}
    return result;
}
std::int32_t operation_c8(Runtime& r,const Environment& e,std::uint8_t value){
    auto result=r.driver.operation_c8(r.driver.user,value);
    if(result<0){result=reconnect_now(r,e);if(result>=0)result=r.driver.operation_c8(r.driver.user,value);}
    return result;
}
std::int32_t operation_d0(Runtime& r,const Environment& e,std::uint8_t value){
    auto result=r.driver.operation_d0(r.driver.user,value);
    if(result<0){result=reconnect_now(r,e);if(result>=0)result=r.driver.operation_d0(r.driver.user,value);}
    return result;
}
std::int32_t move(Runtime& r,const Environment& e,std::uint16_t x,std::uint16_t y){
    auto result=r.driver.move(r.driver.user,x,y);
    if(result<0){result=reconnect_now(r,e);if(result>=0)result=r.driver.move(r.driver.user,x,y);}
    return result;
}
std::int32_t operation_e0(Runtime& r,const Environment& e,std::uint16_t value){
    auto result=r.driver.operation_e0(r.driver.user,value);
    if(result<0){result=reconnect_now(r,e);if(result>=0)result=r.driver.operation_e0(r.driver.user,value);}
    return result;
}
void request_movement_test(Runtime& r,const Environment& e){
    if(r.testing_lock.fetch_or(1)&1)return;
    if(!r.status.connected){r.testing_lock.store(0);return;}
    r.status.testing=1;publish_status(r.status,(r.status.value&255)|0x100,0);
    const auto handle=e.launch(e.user,ThreadKind::movement_test,nullptr,nullptr);
    e.close_handle(reinterpret_cast<HANDLE>(handle));
}
std::uint32_t movement_worker(Runtime& r,const Environment& e){
    const auto path=movement_path();bool failed=r.driver.check(r.driver.user,1)!=1;
    std::uint64_t count=0;LARGE_INTEGER start{},end{};std::int64_t elapsed=0;
    if(!failed){
        e.counter(&start);
        do{
            for(std::uint32_t i=0;i<path.count;++i){
                const auto step=path.steps[i];
                if(move(r,e,static_cast<std::uint16_t>(step.x),static_cast<std::uint16_t>(step.y))<0 || r.driver.check(r.driver.user,1)!=1){failed=true;break;}
            }
            if(failed)break;
            count+=path.count;e.counter(&end);
            elapsed=signed_bits(static_cast<std::uint64_t>(end.QuadPart)-static_cast<std::uint64_t>(start.QuadPart));
        }while(elapsed/r.ticks_per_ms<3000);
    }
    if(failed){
        publish_status(r.status,(r.status.value&255)|0x300,0);
        if(static_cast<std::uint8_t>((r.status.value&255)-15)<=1)toast(r,e,labels::test_error);
    }else{
        const auto numerator=from_i64(signed_bits(count*static_cast<std::uint64_t>(r.ticks_per_ms)));
        const auto denominator=div(from_i64(elapsed),1000.0f);
        publish_status(r.status,(r.status.value&255)|0x200,rounded(div(numerator,denominator)));
    }
    r.testing_lock.store(0);r.status.testing=0;return 0;
}
}
