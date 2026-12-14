#include "render_tail.hpp"
#include <algorithm>
#include <cstring>
namespace neptune::render_tail {
namespace {
std::int64_t elapsed(std::int64_t a,std::int64_t b){const auto bits=static_cast<std::uint64_t>(a)-static_cast<std::uint64_t>(b);std::int64_t result;std::memcpy(&result,&bits,8);return result;}
std::int32_t extent(LONG a,LONG b){const auto bits=static_cast<std::uint32_t>(a)-static_cast<std::uint32_t>(b);std::int32_t result;std::memcpy(&result,&bits,4);return result;}
}
Result present_and_pace(State& s,const System& api){
    Result result;RECT client{};api.client_rectangle(api.user,client);
    if(!api.iconic(api.user)&&extent(client.right,client.left)>0&&extent(client.bottom,client.top)>0){
        const auto sync=((s.fps_limit>static_cast<std::int16_t>(s.maximum_frequency)&&s.timing_enabled)||s.fast_flag)?0u:1u;
        result.presented=true;result.status=api.present(api.user,sync,0);
        if(((static_cast<std::uint32_t>(result.status)+0x7785fffbu)&0xfffffffdu)==0){result.device_lost=true;return result;}
    }
    if(s.fps_limit>static_cast<std::int16_t>(s.maximum_frequency)&&s.timing_enabled){
        auto now=s.completed;auto active=s.active.load(std::memory_order_relaxed);
        const auto rate=s.fast_flag?10000:active?s.fps_limit:std::min<std::int16_t>(1000,s.fps_limit);
        const std::int64_t interval=10000000/static_cast<std::int64_t>(rate);
        if(elapsed(now,s.last_paced)<interval){
            for(;;){
                api.idle(api.user,active!=0);now=api.ticks(api.user);
                if(elapsed(now,s.last_paced)>=interval)break;
                active=s.active.load(std::memory_order_relaxed);
            }
        }
        s.last_paced=now;
    }
    return result;
}
void recover(std::int32_t status,const RecoverySystem& api){
    const auto reason=api.removed_reason(api.user);
    for(unsigned attempt=0;attempt<30;++attempt){
        if(api.available(api.user))break;
        api.wait_messages(api.user,200,0x1cff,4);MSG message;
        bool quit=false;
        while(api.peek(api.user,message)){
            if(message.message==WM_QUIT){api.post_quit(api.user,static_cast<std::int32_t>(message.wParam));quit=true;break;}
            api.translate(api.user,message);api.dispatch(api.user,message);
        }
        if(quit)break;
    }
    api.notify(api.user,status,reason);
}
bool available(std::uint8_t used_warp,decltype(&D3D11CreateDevice) create){
    if(used_warp)return true;
    ID3D11Device* device=nullptr;
    const auto status=create(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&device,nullptr,nullptr);
    if(device)device->Release();
    return SUCCEEDED(status);
}
}
