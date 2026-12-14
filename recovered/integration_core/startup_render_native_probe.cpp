// EB2-only integration test. Real application/render owners, D3D and the
// designated original VMM/LeechCore. Business callbacks fail if reached.
// Retry/cancel click-latches are explicitly injected into the real message
// dispatcher; this does not claim physical input or DMA/game acceptance.
#include "../application_owner/application_owner.hpp"
#include "../application_owner/native_services.hpp"
#include "../business_owner/business_owner.hpp"
#include "../config_defaults/win32_storage.hpp"
#include "../render_selection/original_data.hpp"
#include <d3dcompiler.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <vector>

namespace n=neptune;
namespace {
void require(bool condition,const char* message){if(!condition)throw std::runtime_error(message);}
struct Context {n::messages::Api messages;};
std::int64_t clock(void* p){auto& a=static_cast<Context*>(p)->messages;return a.clock(a.user);}
void enter(void* p){auto& a=static_cast<Context*>(p)->messages;a.enter(a.user);}
void leave(void* p){auto& a=static_cast<Context*>(p)->messages;a.leave(a.user);}
std::vector<std::uint8_t> read(const std::filesystem::path& path){std::ifstream f(path,std::ios::binary);require(bool(f),"input file");return {(std::istreambuf_iterator<char>(f)),{}};}
template<class T>struct Com {T* p=nullptr;~Com(){if(p)p->Release();}};
void compile(const std::filesystem::path& file,const char* profile,ID3DBlob** out){
    const auto source=read(file);Com<ID3DBlob> errors;
    const auto status=D3DCompile(source.data(),source.size(),file.string().c_str(),nullptr,nullptr,"main",profile,0,0,out,&errors.p);
    if(FAILED(status)&&errors.p)std::cerr<<static_cast<const char*>(errors.p->GetBufferPointer());
    require(SUCCEEDED(status),"recovered shader compilation");
}
void forbidden_producer(void*){throw std::runtime_error("business producer reached during pre-device startup");}
void* forbidden_field(void*,std::uint32_t,std::size_t){throw std::runtime_error("business menu reached during pre-device startup");}
void forbidden_action(void*){throw std::runtime_error("sharing reached during pre-device startup");}
struct Worker {n::application::Owner* owner;std::atomic<unsigned> result{0};};
DWORD WINAPI initialize_device(void* context){
    auto& w=*static_cast<Worker*>(context);
    try{w.owner->device_startup().initialize_device(".");w.result=1;}catch(...){w.result=2;}
    return 0;
}
std::size_t capture(n::graphics::State& s,const std::filesystem::path& path){
    Com<ID3D11Texture2D> buffer,copy;
    require(SUCCEEDED(s.swap_chain->GetBuffer(0,__uuidof(ID3D11Texture2D),reinterpret_cast<void**>(&buffer.p))),"readback buffer");
    D3D11_TEXTURE2D_DESC d{};buffer.p->GetDesc(&d);const auto width=d.Width,height=d.Height;
    d.Usage=D3D11_USAGE_STAGING;d.BindFlags=0;d.MiscFlags=0;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    require(SUCCEEDED(s.device->CreateTexture2D(&d,nullptr,&copy.p)),"readback texture");s.context->CopyResource(copy.p,buffer.p);
    D3D11_MAPPED_SUBRESOURCE map{};require(SUCCEEDED(s.context->Map(copy.p,0,D3D11_MAP_READ,0,&map)),"readback map");
    std::ofstream file(path,std::ios::binary);file<<"P6\n"<<width<<' '<<height<<"\n255\n";
    std::size_t nonblack=0;
    for(unsigned y=0;y<height;++y)for(unsigned x=0;x<width;++x){
        const auto* p=static_cast<const char*>(map.pData)+y*map.RowPitch+x*4;
        file.write(p,3);nonblack+=p[0]!=0||p[1]!=0||p[2]!=0;
    }
    s.context->Unmap(copy.p,0);return nonblack;
}
[[noreturn]] void threaded(n::application::Owner& owner,Context& context,const std::filesystem::path& output){
    require(owner.start_renderer_and_wait()==WAIT_OBJECT_0,"actual render-thread ready event");
    require(owner.vmm==0&&owner.initialization.status==1,"threaded renderer precedes DMA");
    const auto render_id=GetWindowThreadProcessId(owner.session.window.handle,nullptr);
    require(render_id&&render_id!=GetCurrentThreadId(),"window belongs to original render worker");
    Worker worker{&owner};const auto dma=CreateThread(nullptr,0,initialize_device,&worker,0,nullptr);
    require(dma!=nullptr,"device initialization thread");
    const auto start=GetTickCount64();bool retry=false;
    for(;;){
        require(GetTickCount64()-start<20000,"bounded threaded retry timeout");
        require(worker.result.load()==0,"unexpected hardware success or device worker exception");
        bool cancel=false;enter(&context);
        if(auto* message=owner.message_head){
            require(message->confirmation&&message->seconds==5&&message->choice==1,"threaded original device error");
            if(!retry&&clock(&context)-message->started>=52000000){message->interaction[11]=1;retry=true;}
            else if(retry&&message->interaction[11]==0){
                // Write before the real consumer terminates this process. The
                // guest parent must independently verify exit code zero.
                std::ofstream report(output/"threaded.json");
                report<<"{\"status\":\"CANCEL_QUEUED\",\"runtime_run\":true,\"render_thread\":"<<render_id
                    <<",\"caller_thread\":"<<GetCurrentThreadId()<<",\"window_ready_before_device\":true,"
                    "\"initialization_failures\":2,\"native_services\":true,\"retry_cancel_click_latches_injected\":true,\"whole_application\":false}\n";
                report.close();message->interaction[17]=1;cancel=true;
            }
        }
        leave(&context);
        if(cancel){
            std::cout<<"Runtime::run on its actual worker consumed retry; cancel queued for original shutdown\n"<<std::flush;
            Sleep(5000);throw std::runtime_error("threaded original shutdown did not terminate process");
        }
        Sleep(10);
    }
}
}
int main(int argc,char** argv){try{
    require(argc==3||(argc==4&&std::string(argv[3])=="threaded"),"startup-inputs-directory new-output-directory [threaded]");
    char host[256]{};DWORD size=sizeof(host);
    require(GetComputerNameA(host,&size)&&std::string(host)=="PC-20260922EB2","EB2 only");
    const std::filesystem::path inputs=argv[1],output=argv[2];
    require(output.string().rfind("D:\\Cases\\neptune1111d-source-eb2-20261113\\",0)==0,"owned output");
    require(std::filesystem::create_directory(output),"fresh output");
    const auto dlls=inputs/"original";
    const auto loaded=n::vmm_runtime::load_checked(dlls.c_str());
    require(loaded.ready,"designated original VMM/LeechCore load");
    Com<ID3DBlob> vertex,pixel;compile(inputs/"shaders/ui_vertex.hlsl","vs_4_0",&vertex.p);compile(inputs/"shaders/ui_pixel.hlsl","ps_4_0",&pixel.p);
    const auto key_path="Software\\NeptuneRecoveryTests\\StartupRender-"+std::to_string(GetCurrentProcessId());
    std::array<std::uint8_t,16> unused_device_iv{};
    n::application::NativeServices platform(output.string(),"startup_render_native_probe.exe",unused_device_iv,
        {HKEY_CURRENT_USER,key_path,key_path+"\\Microsoft"});
    const auto services=platform.services();Context context{services.messages};
    std::uint8_t mode=0,draw=0,timing=0,escape=0,rank=0;
    std::uint32_t blocker=0;float x=0,y=0;std::uint16_t keys=0;
    auto business=std::make_unique<n::business_owner::Owner>();
    n::business_owner::Globals globals{mode,draw,blocker,x,y,timing,escape,keys,rank};
    auto owner=std::make_unique<n::application::Owner>(services,business->application_bindings(globals),output.string());
    platform.bind(*owner);
    n::startup_local::initialize_choices(owner->settings,owner->language_names,0);
    owner->font.bytes=read(inputs/"font.ttf");owner->create_startup_event();
    owner->options.fps_limit=60;
    owner->peripheral.pointer_result[0]=0x12345678;
    n::render_runtime::Environment environment{};
    environment.resources.shaders={{static_cast<const std::uint8_t*>(vertex.p->GetBufferPointer()),vertex.p->GetBufferSize()},
        {static_cast<const std::uint8_t*>(pixel.p->GetBufferPointer()),pixel.p->GetBufferSize()}};
    environment.resources.themes=n::render_selection::original_themes.data();
    platform.bind_render_environment(environment);
    environment.business={nullptr,forbidden_producer,{nullptr,forbidden_field},forbidden_action};
    // Business-mode guard is still mandatory before the same owner can render
    // a discovered target; this check never calls a fake memory API.
    owner->settings.popup_notifications=0;bool rejected=false;
    try{owner->construct_renderer(environment);}catch(const std::logic_error&){rejected=true;}
    require(rejected,"business construction must reject a null VMM handle");owner->settings.popup_notifications=1;
    auto& runtime=owner->construct_renderer(environment);
    if(argc==4)threaded(*owner,context,output);
    runtime.rebuild();
    require(owner->vmm==0&&owner->initialization.status==1&&WaitForSingleObject(owner->initialization.event,0)==WAIT_OBJECT_0,"window ready precedes InitializeEx");
    require(owner->interaction.native_window==1&&owner->peripheral.pointer_result[0]==0,"startup input binding");
    require(!owner->session.textures&&!owner->menu.root,"startup does not load business assets/menu");
    require(GetWindowLongPtrA(owner->session.window.handle,GWL_EXSTYLE)==8,"original startup extended style");
    require(std::memcmp(owner->menu.theme.viewport,&owner->session.client_rectangle,16)==0,"live viewport");
    Worker worker{owner.get()};HANDLE thread=CreateThread(nullptr,0,initialize_device,&worker,0,nullptr);require(thread!=nullptr,"real startup worker");
    const auto start=GetTickCount64();unsigned frames=0,attempts=0;bool retry_sent=false,captured=false;std::size_t visible=0;
    for(;;){
        require(GetTickCount64()-start<20000,"bounded DMA failure/retry path timeout");
        require(worker.result.load()==0,"hardware unexpectedly initialized or worker failed");
        require(!runtime.frame(),"pre-device startup cannot announce business readiness");++frames;
        bool cancel=false;
        enter(&context);
        if(auto* message=owner->message_head){
            require(message->confirmation&&message->seconds==5&&message->choice==1,"real device failure message contract");
            attempts=retry_sent?2:1;
            // A worker may enqueue after this frame's message pass. Do not
            // mistake that earlier blank backbuffer for a rendering failure.
            if(!captured){visible=capture(owner->session.device,output/"startup-dma-error.ppm");captured=visible>100;}
            if(!retry_sent&&clock(&context)-message->started>=52000000){message->interaction[11]=1;retry_sent=true;}
            else if(retry_sent&&message->interaction[11]==0){message->interaction[17]=1;cancel=true;}
        }
        leave(&context);
        if(cancel){
            require(visible>100,"actual D3D pixels, not merely window creation");
            require(!runtime.frame(),"cancel message dispatch");
            require(owner->interaction.close_requested==1,"original cancel requests shutdown");
            std::ofstream report(output/"result.json");
            report<<"{\"status\":\"PASS\",\"frames\":"<<frames<<",\"initialization_failures\":"<<attempts
                <<",\"nonblack_pixels\":"<<visible<<",\"window_ready_before_device\":true,\"real_original_vmm\":true,"
                "\"retry_cancel_click_latches_injected\":true,\"business_callbacks_reached\":false,\"whole_application\":false}\n";
            report.close();std::cout<<"Startup failure -> retry -> failure -> cancel reached real shutdown\n"<<std::flush;
            runtime.frame(); // CAA4/CB08: actual owner shutdown, terminates this test process.
            throw std::runtime_error("shutdown returned");
        }
    }
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
