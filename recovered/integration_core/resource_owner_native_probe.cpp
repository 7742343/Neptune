// EB2-only real resource/renderer assembly and terminal-error consumer.
// No fake VMM, target PID, game-ready bit, or production no-op callback.
#include "../application_owner/resources.hpp"
#include "../application_owner/native_services.hpp"
#include "../application_owner/menu_binding.hpp"
#include "../business_owner/frame_producer_binding.hpp"
#include "../business_owner/business_owner.hpp"
#include <cstring>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>

namespace n=neptune;
namespace {
unsigned checks=0;
void require(bool ok,const char* reason){++checks;if(!ok)throw std::runtime_error(reason);}
template<class T>struct Com {T* value=nullptr;~Com(){if(value)value->Release();}};
std::size_t capture(n::graphics::State& s,const std::filesystem::path& path){
    Com<ID3D11Texture2D> buffer,copy;
    require(SUCCEEDED(s.swap_chain->GetBuffer(0,__uuidof(ID3D11Texture2D),reinterpret_cast<void**>(&buffer.value))),"backbuffer");
    D3D11_TEXTURE2D_DESC d{};buffer.value->GetDesc(&d);const auto width=d.Width,height=d.Height;
    d.Usage=D3D11_USAGE_STAGING;d.BindFlags=0;d.MiscFlags=0;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    require(SUCCEEDED(s.device->CreateTexture2D(&d,nullptr,&copy.value)),"staging texture");
    s.context->CopyResource(copy.value,buffer.value);D3D11_MAPPED_SUBRESOURCE map{};
    require(SUCCEEDED(s.context->Map(copy.value,0,D3D11_MAP_READ,0,&map)),"actual GPU readback");
    std::ofstream file(path,std::ios::binary);file<<"P6\n"<<width<<' '<<height<<"\n255\n";
    std::size_t colored=0;
    for(unsigned y=0;y<height;++y)for(unsigned x=0;x<width;++x){
        const auto* p=static_cast<const char*>(map.pData)+y*map.RowPitch+x*4;
        file.write(p,3);colored+=p[0]!=0||p[1]!=0||p[2]!=0;
    }
    s.context->Unmap(copy.value,0);require(bool(file),"readback file");return colored;
}
}
int main(int argc,char** argv){try{
    require(argc==5,"normal|missing|unknown private-output package original-vmm-directory");
    char host[256]{};DWORD length=sizeof(host);
    require(GetComputerNameA(host,&length)&&std::strcmp(host,"PC-20260922EB2")==0,"verified EB2 only");
    const std::string mode=argv[1];const std::filesystem::path output=argv[2];
    require(std::filesystem::is_directory(output),"existing private output");
    SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
    const auto key="Software\\NeptuneRecoveryTests\\Resources-"+std::to_string(GetCurrentProcessId());
    const std::array<std::uint8_t,16> unused_iv{};
    n::application::NativeServices platform(output.string(),"resource_owner_native_probe.exe",unused_iv,
        {HKEY_CURRENT_USER,key,key+"\\Microsoft"});
    const auto native=platform.services();n::render_runtime::Environment env{};
    platform.bind_render_environment(env);
    require(env.draw_failures.user==&platform&&env.draw_failures.fail,"real drawing-error terminal binding");
    if(mode=="missing"||mode=="unknown"){
        n::geometry::drawing_failure(env.draw_failures,mode=="missing"
            ?n::geometry::DrawFailureKind::missing_texture:n::geometry::DrawFailureKind::unknown_command,777);
    }
    require(mode=="normal","known mode");
    require(n::vmm_runtime::load_checked(std::filesystem::path(argv[4]).c_str()).ready,"original designated VMM and LeechCore");
    n::application::Resources resources(argv[3],platform);resources.bind(env.resources);
    require(resources.png_count()==534&&resources.font().size==9268740,"all original PNGs and font");
    require(env.resources.png_archive.size==2129470&&env.resources.themes,"local production resource bindings");
    require(env.resources.shaders.vertex.size&&env.resources.shaders.pixel.size
        &&std::memcmp(env.resources.shaders.vertex.data,"DXBC",4)==0
        &&std::memcmp(env.resources.shaders.pixel.data,"DXBC",4)==0,"real HLSL compiler outputs");
    std::uint8_t target=0,draw=0,timing=0,escape=0,rank=0;
    std::uint32_t blocker=0;float x=0,y=0;std::uint16_t previous=0;
    n::business_owner::Globals globals{target,draw,blocker,x,y,timing,escape,previous,rank};
    auto business=std::make_unique<n::business_owner::Owner>();
    auto app=std::make_unique<n::application::Owner>(native,business->application_bindings(globals),output.string());
    platform.bind(*app);
    require(app->initialize_local(resources.font())==n::startup_local::FontStatus::ready,"local font initialization");
    require(app->font.source==n::startup_local::FontSource::packaged&&!app->settings.fallback_font
        &&app->font.bytes.size()==resources.font().size
        &&std::memcmp(app->font.bytes.data(),resources.font().data,resources.font().size)==0,"original packaged font not substituted by system font");
    app->options.fps_limit=60;
    n::application::MenuBinding menu(*app,business->sharing.ui_source);
    n::business_owner::FrameDispatch dispatch(app->session.pacing.active);dispatch.bind(env.business);menu.bind(env.business);
    require(env.business.user==&dispatch&&env.business.additional_fields.user==&menu,"independent production dispatch/menu contexts");
    bool rejected=false;try{env.business.produce54a28(env.business.user);}catch(const std::logic_error&){rejected=true;}
    require(rejected,"unbound producer fails instead of fabricating a completed frame");
    auto& runtime=app->construct_renderer(env);runtime.rebuild();
    require(app->session.device.device&&app->initialization.status==1
        &&WaitForSingleObject(app->initialization.event,0)==WAIT_OBJECT_0,"real D3D startup and event");
    n::resource_core::TextureIndex index(platform);index.clear();n::resource_core::ReconstructedPngDecoder decoder;
    const auto archive=n::resource_core::AssertsArchive::parse(env.resources.png_archive,platform);
    const auto loaded=n::resource_core::load_png_entries(archive,index,decoder,app->session.atlas,platform);
    require(loaded.png_registered==534&&!loaded.non_png_not_handled,"all original PNGs decoded and uploaded to actual D3D atlas");
    n::messages::post(app->message_view(),native.messages,0,u"Local resource verification: 534 PNG / original font",nullptr);
    for(unsigned frame=0;frame<4;++frame)require(!runtime.frame(),"actual startup message frame, no business producer");
    const auto colored=capture(app->session.device,output/"resources.ppm");
    require(colored>100,"real startup message pixels");
    require(!app->vmm&&!app->initialization.local_ready.load()&&!app->session.pacing.active.load(),"resource loading does not imply device or target readiness");
    n::render_session::release_window(app->session,app->menu,app->initialization,env.render);
    n::render_session::release_retained(app->session);
    while(app->message_head){auto* node=app->message_head;app->message_head=node->next;
        native.memory.release(native.memory.user,node->text);native.memory.release(native.memory.user,node);}
    SetThreadExecutionState(ES_CONTINUOUS);
    const auto result=RegDeleteTreeA(HKEY_CURRENT_USER,key.c_str());require(result==ERROR_SUCCESS||result==ERROR_FILE_NOT_FOUND,"private registry cleanup");
    std::cout<<"{\"status\":\"PASS\",\"checks\":"<<checks<<",\"png_gpu_uploads\":"<<loaded.png_registered
        <<",\"font_bytes\":"<<resources.font().size<<",\"nonblack_pixels\":"<<colored
        <<",\"production_resource_owner\":true,\"fake_device\":false,\"whole_application\":false}\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
