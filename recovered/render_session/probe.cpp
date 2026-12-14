#include "render_session.hpp"
#include "../draw_reader/draw_reader.hpp"
#include <memory>
// Real D3D11/font/input/configuration consumer of the 855-node original menu.
// Device and sharing state remain explicitly isolated test boundaries.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "../ui_interaction/ui_interaction.hpp"
#include "../ui_frame/ui_frame.hpp"
#include "../graphics_device/graphics_device.hpp"
#include "../font_lifetime/font_lifetime.hpp"
#include <windows.h>
#include <d3dcompiler.h>
#include <algorithm>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <stdexcept>
#include <vector>
namespace I=neptune::ui::interaction;namespace UI=neptune::ui;namespace D=neptune::graphics;namespace G=neptune::geometry;namespace F=neptune::font;namespace R=neptune::resource_core;
namespace {
unsigned checks=0;
void check(bool ok,const char* reason){++checks;if(!ok)throw std::runtime_error(reason);}
void hr(HRESULT value,const char* reason){check(SUCCEEDED(value),reason);}
template<class T>struct Com{T* p=nullptr;~Com(){if(p)p->Release();}};
struct Heap{
    std::map<void*,std::size_t> active;std::size_t allocations=0,releases=0;
    static void* allocate(void* context,std::size_t n){auto& h=*static_cast<Heap*>(context);auto* p=HeapAlloc(GetProcessHeap(),0,n);if(!p)throw std::bad_alloc();std::memset(p,0xa5,n);h.active.emplace(p,n);++h.allocations;return p;}
    static void release(void* context,void* p){if(!p)return;auto& h=*static_cast<Heap*>(context);check(h.active.erase(p)==1,"Foreign/duplicate free");check(HeapFree(GetProcessHeap(),0,p)!=0,"HeapFree");++h.releases;}
    static void fail(void*,const char* reason){throw std::runtime_error(reason);}
    F::RasterMemory api(){return {this,allocate,release,fail};}
    ~Heap(){for(const auto& entry:active)HeapFree(GetProcessHeap(),0,entry.first);}
};
struct Policy final:R::FailurePolicy{void fail(const R::Failure&) override{throw std::runtime_error("Atlas failure");}};
struct CountAtlas final:R::AtlasBackend{D::AtlasView& real;unsigned uploads=0;explicit CountAtlas(D::AtlasView& v):real(v){}R::AtlasPosition reserve(std::uint16_t w,std::uint16_t h) override{return real.reserve(w,h);}void upload(const R::RgbaUpload& r) override{real.upload(r);++uploads;}};
std::vector<std::uint8_t> read(const char* path){std::ifstream f(path,std::ios::binary);check(bool(f),"Input file");return {(std::istreambuf_iterator<char>(f)),{}};}
void compile(const std::string& path,const char* profile,ID3DBlob** result){const auto source=read(path.c_str());Com<ID3DBlob> error;auto code=D3DCompile(source.data(),source.size(),path.c_str(),nullptr,nullptr,"main",profile,0,0,result,&error.p);if(FAILED(code)&&error.p)std::cerr<<static_cast<const char*>(error.p->GetBufferPointer());hr(code,"Recovered HLSL");}
unsigned device_requests=0;
HRESULT WINAPI create_device(IDXGIAdapter* adapter,D3D_DRIVER_TYPE type,HMODULE software,UINT flags,const D3D_FEATURE_LEVEL* levels,UINT count,UINT sdk,const DXGI_SWAP_CHAIN_DESC* swap,IDXGISwapChain** chain,ID3D11Device** device,D3D_FEATURE_LEVEL* selected,ID3D11DeviceContext** context){++device_requests;if(type!=D3D_DRIVER_TYPE_WARP)return E_INVALIDARG;return D3D11CreateDeviceAndSwapChain(adapter,type,software,flags,levels,count,sdk,swap,chain,device,selected,context);}
LRESULT CALLBACK window_proc(HWND w,UINT m,WPARAM p,LPARAM q){static neptune::frame::WindowState state;return neptune::frame::window_message(state,neptune::frame::windows_messages(),reinterpret_cast<std::uintptr_t>(w),m,p,q);}
}

#include "../ui_menu/ui_menu.hpp"
#include "../ui_menu/config_binding.hpp"
#include "../config_defaults/win32_storage.hpp"
#include "../local_validation/local_validation.hpp"
#include "../ui_interaction/palette.hpp"
#include "../display_runtime/display_runtime.hpp"
#include "../text_geometry/notification_binding.hpp"
#include "../preset_runtime/preset_runtime.hpp"
#include "../menu_settings/menu_settings.hpp"
#include "../render_options/render_options.hpp"
#include "../render_selection/original_data.hpp"
#include "../ui_menu_consumer/test_inputs.hpp"
#include <set>
namespace M=UI::menu; namespace C=neptune::config; namespace V=neptune::local_validation;
namespace N=neptune::notifications; namespace P=neptune::preset;
namespace S=neptune::settings;
namespace O=neptune::render_options;
namespace RS=neptune::render_selection;

namespace {
struct Context {
    C::Controller config{};
    C::Inputs inputs{};
    C::ControllerEnvironment environment{};
    S::State settings{};
    O::State options{};
    RS::State selection{};
    neptune::render_metrics::State dimensions{};
    neptune::display::State* displays=nullptr;
    std::array<const char16_t*,13> language_names=RS::original_languages;
    N::ConfigBinding* notices=nullptr;
    M::consumer_test::Auxiliary auxiliary;
    std::set<std::uint32_t> bound;
    unsigned language=0,calls[7]{};
    static Context* active;
    static void* resolve(void* user,std::uint32_t rva,std::size_t size){
        auto& c=*static_cast<Context*>(user);c.bound.insert(rva);
        if(auto* p=M::configuration_field(c.config,rva,size))return p;
        if(auto* p=S::menu_field(c.settings,rva,size))return p;
        if(auto* p=O::menu_field(c.options,rva,size))return p;
        if(rva==0x2e8208&&size<=sizeof(c.language_names))return c.language_names.data();
        if(rva==0x2e82c0&&size<=sizeof(c.selection.theme_names))return c.selection.theme_names.data();
        if(rva==0x2e8768&&size<=sizeof(c.selection.monitor_names))return c.selection.monitor_names.data();
        if(rva==0x2e8788&&size<=sizeof(c.displays->count))return &c.displays->count;
        if(rva==0x2e8e88&&size<=4)return &c.dimensions.font_sizes[2];
        if(rva==0x2e8e8c&&size<=4)return &c.dimensions.font_sizes[3];
        return c.auxiliary.resolve(rva,size);
    }
    static void esp(){++active->calls[0];C::reset_esp(active->config.storage,active->inputs);}
    static void ar(){++active->calls[1];C::reset_ar(active->config.storage,active->inputs);}
    static void items(){++active->calls[2];C::reset_items(active->config.storage,active->inputs);}
    static void advanced(){++active->calls[3];C::reset_advanced(active->config.storage,active->inputs);}
    static void load(){++active->calls[4];C::load_presets(active->config,active->language,active->environment);}
    static void import(){++active->calls[5];C::import_presets(active->config,active->language,active->environment);}
    static void export_config(){++active->calls[6];C::export_presets(active->config,active->language,active->environment);}
    static void unresolved(){throw std::runtime_error("Device/sharing action not covered by this consumer test");}
    static bool write_setting(void* user,const char* name,const void* value,std::uint32_t size){auto& c=*static_cast<Context*>(user);return c.environment.tables.write_registry(c.environment.tables.context,name,value,size);}
    static void setting_toast(void* user,const char16_t* format,const std::uint64_t* args){auto& n=*static_cast<Context*>(user)->notices;N::push(*n.state,n.memory,format,args);}
    static void setting_popup(void*,std::uint32_t,const char16_t*,const std::uint64_t*){throw std::runtime_error("Fallback popup mode is outside this full-font menu test");}
    static M::Actions actions(){return {esp,ar,items,advanced,load,import,export_config,unresolved,unresolved,unresolved};}
};
Context* Context::active=nullptr;
[[noreturn]] void oom(std::size_t){throw std::bad_alloc();}
template<class Predicate>UI::Node* find(UI::Node* n,Predicate predicate){
    for(;n;n=n->next){if(!n->visible)continue;if(predicate(n))return n;if(auto* p=find(n->children,predicate))return p;}
    return nullptr;
}
template<std::size_t Count>void text(std::array<char16_t,Count>& out,const char16_t* value){
    const auto n=std::char_traits<char16_t>::length(value);check(n<Count,"Test buffer capacity");std::copy_n(value,n+1,out.data());
}
}

namespace RSN=neptune::render_session;
namespace {
struct Fatal {std::uint8_t code;std::uint32_t detail;};
void fatal(void*,std::uint8_t code,std::uint32_t detail){throw Fatal{code,detail};}
struct LiveContext:Context {
    RSN::State* session=nullptr;
    static void* resolve(void* user,std::uint32_t rva,std::size_t width){
        auto& c=*static_cast<LiveContext*>(user);c.bound.insert(rva);
        if(auto* p=RSN::menu_field(*c.session,rva,width))return p;
        return Context::resolve(user,rva,width);
    }
    static void reset_esp(){
        auto& c=*static_cast<LiveContext*>(active);
        c.dimensions=c.session->metrics;c.displays=&c.session->displays;
        c.language=c.settings.language_id;
        c.inputs={c.dimensions.height_scale,c.dimensions.font_sizes[1],c.dimensions.font_sizes[3],
            nullptr,[](void*,std::int32_t index){return I::palette[index];}};
        Context::esp();
    }
};
unsigned rectangle_reads=0;
// Private callback-boundary test: only this process's explicitly supplied
// pointer chain is read using real ReadProcessMemory. Not a VMM/LC backend.
BOOL WINAPI read_owned(void* handle,DWORD pid,ULONG64 address,PBYTE out,DWORD size,PDWORD actual,ULONG64 flags){
    check(handle==GetCurrentProcess()&&pid==GetCurrentProcessId()&&flags==0x101,"Declared current-process rectangle boundary");
    ++rectangle_reads;SIZE_T count=0;const auto ok=ReadProcessMemory(handle,reinterpret_cast<const void*>(address),out,size,&count);
    if(actual)*actual=static_cast<DWORD>(count);
    return ok;
}
std::vector<std::uint8_t> pixels(D::State& state){
    Com<ID3D11Texture2D> target,copy;hr(state.swap_chain->GetBuffer(0,__uuidof(ID3D11Texture2D),reinterpret_cast<void**>(&target.p)),"Session backbuffer");
    D3D11_TEXTURE2D_DESC d{};target.p->GetDesc(&d);const auto width=d.Width,height=d.Height;
    d.Usage=D3D11_USAGE_STAGING;d.BindFlags=0;d.MiscFlags=0;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    hr(state.device->CreateTexture2D(&d,nullptr,&copy.p),"Session pixel staging");state.context->CopyResource(copy.p,target.p);
    D3D11_MAPPED_SUBRESOURCE mapped{};hr(state.context->Map(copy.p,0,D3D11_MAP_READ,0,&mapped),"Session pixel map");
    std::vector<std::uint8_t> result(width*height*4);for(unsigned y=0;y<height;++y)std::memcpy(result.data()+y*width*4,static_cast<const std::uint8_t*>(mapped.pData)+y*mapped.RowPitch,width*4);
    state.context->Unmap(copy.p,0);return result;
}
void ppm(const std::string& path,const std::vector<std::uint8_t>& bytes,unsigned w,unsigned h){
    std::ofstream out(path,std::ios::binary);check(bool(out),"Session image output");out<<"P6\n"<<w<<' '<<h<<"\n255\n";
    for(std::size_t n=0;n<bytes.size();n+=4)out.write(reinterpret_cast<const char*>(bytes.data()+n),3);
}
}
int main(int argc,char** argv){try {
    check(argc==5,"font.ttf shader_directory Asserts.local.dat new_output_directory");
    char host[256]{};DWORD n=sizeof(host);check(GetComputerNameA(host,&n)&&std::strcmp(host,"PC-20260922EB2")==0,"Verified EB2 only");
    const std::string output=argv[4];check(output.rfind("D:\\Cases\\neptune1111d-source-eb2-20261113\\",0)==0,"Owned output");
    check(CreateDirectoryA(output.c_str(),nullptr)!=0,"New session output");
    const auto font=read(argv[1]),assets=read(argv[3]);Com<ID3DBlob> vs,ps;
    compile(std::string(argv[2])+"\\ui_vertex.hlsl","vs_4_0",&vs.p);compile(std::string(argv[2])+"\\ui_pixel.hlsl","ps_4_0",&ps.p);
    Heap heap;Policy policy;const auto memory=heap.api();auto owner=std::make_unique<RSN::State>(memory,policy);auto& s=*owner;
    s.window={nullptr,GetModuleHandleA(nullptr),window_proc};LARGE_INTEGER frequency;check(QueryPerformanceFrequency(&frequency)!=0,"Actual QPC frequency");s.clock.divisor=frequency.QuadPart/1000;
    neptune::frame::initialize_fps(s.fps);
    CRITICAL_SECTION critical;InitializeCriticalSection(&critical);const auto sync=UI::windows_synchronization(&critical);
    N::State notices;N::MemoryApi notice_memory{&heap,[](void* p,std::size_t n){return static_cast<char16_t*>(Heap::allocate(p,n));},[](void* p,char16_t* v){Heap::release(p,v);},[](void*,std::uint32_t ms){Sleep(ms);}};
    N::ConfigBinding notice_binding{&notices,notice_memory};
    LiveContext c;Context::active=&c;c.session=&s;c.displays=&s.displays;c.notices=&notice_binding;
    c.settings.language={13,0,0};c.settings.style={20,0,0};c.settings.language_map=RS::original_language_map;
    c.settings.menu_key={0x24,0x24};c.settings.exit_key={0x23,0x23};c.auxiliary.f_28eff1=1;
    text(c.options.resolution,u"0000x0000");c.options.fps_limit=c.options.edit_fps_limit=60;
    const auto key_path="SOFTWARE\\NeptuneRecoveryTests\\Session-"+std::to_string(GetCurrentProcessId());HKEY key;DWORD disposition;
    check(RegCreateKeyExA(HKEY_CURRENT_USER,key_path.c_str(),0,nullptr,0,KEY_ALL_ACCESS,nullptr,&key,&disposition)==ERROR_SUCCESS&&disposition==REG_CREATED_NEW_KEY,"New isolated session registry");RegCloseKey(key);
    C::Win32StorageContext storage{GetProcessHeap(),HKEY_CURRENT_USER,key_path.c_str(),oom};
    C::LocalStore store{C::make_win32_file_api(storage),C::make_win32_config_registry(storage),output,&notice_binding,N::notify_config};c.environment=C::make_local_environment(store);
    C::register_tables(c.config.tables,c.config.storage,c.environment.tables);C::initialize_selection(c.config.ar,c.config.items,c.config.ar_keys,c.config.item_keys,c.config.ar_key_count,c.config.item_key_count);
    auto actions=Context::actions();actions.reset_esp=LiveContext::reset_esp;
    M::Menu menu{};menu.bindings={&c,LiveContext::resolve};menu.actions=actions;menu.validators={V::resolution,V::ipv4,V::port,V::uuid,V::endpoint};
    auto system=RSN::windows_system();system.graphics.create_device=create_device;
    auto event=CreateEventW(nullptr,TRUE,FALSE,nullptr);check(event!=nullptr,"Real initialization event");RSN::Initialization init{0,event,nullptr,fatal};
    struct RectChain {std::uint64_t first,second;RECT rectangle;} chain{};chain.first=reinterpret_cast<std::uint64_t>(&chain.second);chain.second=reinterpret_cast<std::uint64_t>(&chain.rectangle);chain.rectangle={0,0,1920,1080};
    RSN::Inputs input{{font.data(),font.size()},{assets.data(),assets.size()},
        {{static_cast<const std::uint8_t*>(vs.p->GetBufferPointer()),vs.p->GetBufferSize()},{static_cast<const std::uint8_t*>(ps.p->GetBufferPointer()),ps.p->GetBufferSize()}},
        {GetCurrentProcess(),GetCurrentProcessId(),0,reinterpret_cast<std::uint64_t>(&chain.first),0,0,0},read_owned,RS::original_themes.data(),sync};
    neptune::display::Producer producer{};neptune::object_names::Cache mode1{},mode2{};std::uint8_t menu_key_changed=0,exit_key_changed=0;
    const S::Environment settings_environment{&c,Context::write_setting,Context::setting_toast,Context::setting_popup,neptune::display::windows_threads()};
    const auto counter=neptune::frame::windows_counter();unsigned builds=0,readbacks=0,presents=0,rebuild_requests=0;
    auto frames=std::make_unique<neptune::draw::Frames>();std::array<std::vector<std::uint8_t>,4> baseline,topmost_baseline,english_baseline;
    std::array<std::vector<G::Vertex>,4> baseline_geometry;std::vector<std::uint8_t> baseline_config;
    std::size_t changed_offset=0;std::uint8_t changed_value=0;
    for(unsigned cycle=0;cycle<6;++cycle){
        // Deterministic visual input only. The session's actual QPC clock,
        // FPS/pacing and Present remain real; production animation is unchanged.
        menu.theme.now=10000*s.clock.divisor;
        auto* old_scratch=s.scratch.glyphs;const auto old_capacity=s.scratch.capacity;
        const auto loaded=RSN::rebuild(s,menu,c.settings,c.options,producer,init,input,system);++builds;
        check(loaded.png_registered==534&&loaded.non_png_not_handled==0,"Original PNGs only, no credential branch");
        check(init.status==1,"Original initialization status byte");
        check(WaitForSingleObject(event,0)==(cycle?WAIT_TIMEOUT:WAIT_OBJECT_0),"Original first-result event is not repeatedly signalled");ResetEvent(event);
        check(rectangle_reads==3*builds,"Original rectangle pointer chain actually consumed");
        check(s.device.used_warp==1&&s.window.handle&&s.fonts.groups==s.groups&&s.fonts.font==s.raster,"Same live owners across modules");
        if(cycle>0&&cycle<4)check(s.scratch.glyphs==old_scratch&&s.scratch.capacity==old_capacity,"Text scratch retained over same-language rebuild");
        unsigned nodes=0;for(auto* node=menu.root;node;node=node->allocation_next)++nodes;check(nodes==855&&c.bound.size()==547,"Complete original menu bindings rebuilt");
        R::TextureIndex table(policy,*s.textures);check(table.raw_bytes().data==reinterpret_cast<const std::uint8_t*>(s.textures),"Asset loader and draw reader share one table");
        const auto* first=table.lookup(4109236438u);check(first&&first->width==48&&first->height==48,"Original PNG lookup survives rebuild");
        if(cycle==0){
            UI::Toggle* toggle=nullptr;for(auto* node=menu.root;node;node=node->allocation_next)if(node->kind==7){auto* p=&M::as<UI::Toggle>(node);const auto address=reinterpret_cast<std::uintptr_t>(p->value),base=reinterpret_cast<std::uintptr_t>(c.config.storage.values.data());if(address>=base&&address<base+c.config.storage.values.size()){toggle=p;break;}}
            check(toggle!=nullptr,"Real configuration control");changed_offset=static_cast<std::size_t>(toggle->value-c.config.storage.values.data());*toggle->value=!*toggle->value;changed_value=*toggle->value;C::flush_changes(c.config,c.environment);
        }else check(c.config.storage.values[changed_offset]==changed_value,"Original persisted config restored, not reset by rebuild");
        ShowWindow(s.window.handle,SW_HIDE); // isolate test input, not a production change.
        UI::WindowStatus status{};I::Keys keys=I::windows_keys();I::Runtime interaction{};interaction.shown=1;
        interaction.viewport[2]=static_cast<LONG>(s.metrics.width);interaction.viewport[3]=static_cast<LONG>(s.metrics.height);
        UI::frame::Settings ui_settings{{-100,-100},{s.scale.x,s.scale.y},{0,0},0,0,0,0};
        const auto drawing=UI::geometry_drawing(s.drawing);const auto metrics=UI::overlays::geometry_metrics(s.drawing);
        const auto platform=I::windows_platform(s.window.handle);const auto ui_system=UI::frame::windows_system(s.window.handle);
        check(!ui_system.foreground(ui_system.user),"Owned hidden test window isolates local cursor");
        UI::Tabs* tabs=nullptr;for(auto* node=menu.root;node;node=node->allocation_next)if(node->kind==4){tabs=&M::as<UI::Tabs>(node);break;}check(tabs!=nullptr,"Original four pages");
        std::int64_t visual_ms=10000;
        auto generate=[&](){
            RSN::begin_frame(s,menu,counter);
            menu.theme.now=s.scratch.now=visual_ms*s.clock.divisor;
            UI::frame::update(M::as<UI::Window>(menu.root),ui_settings,keys,interaction,menu.theme,drawing,status,sync,metrics,platform,ui_system);
        };
        auto event=[&](float x,float y,bool down){
            for(auto& sample:keys.samples){if(down)sample[0]|=4;else sample[0]&=static_cast<std::uint8_t>(~4u);}
            ui_settings.target_mouse={static_cast<std::int32_t>(x/s.scale.x),static_cast<std::int32_t>(y/s.scale.y)};
            generate();
        };
        generate();std::vector<std::uint8_t> previous_page;
        for(unsigned page=0;page<4;++page){
            visual_ms=10000+1000*page;
            const float x=tabs->node.origin.x+tabs->node.position.x+(tabs->begin[page].x+tabs->end[page].x)*0.5f;
            const float y=tabs->node.origin.y+tabs->node.position.y+(tabs->begin[page].y+tabs->end[page].y)*0.5f;
            // Exercise the actual press edge: setting selected alone does not
            // change page visibility or reset the old page's input capture.
            event(x,y,false);event(x,y,true);event(x,y,false);event(-100,-100,false);
            check(tabs->selected==static_cast<std::int16_t>(page),"Original input switches requested page");
            for(unsigned i=0;i<4;++i)check(bool(tabs->pages[i]->node.visible)==(i==page),"Only actual selected page is visible");
            // Rendering precedes dispatch; sliders draw the previous displayed
            // value before advancing it. Render again after the 200 ms interval.
            visual_ms+=300;generate();generate();
            const auto menu_vertices=s.geometry.vertex_cursor-s.geometry.vertex_base;check(menu_vertices>100,"Original menu produces geometry");
            neptune::draw::set_enabled(*frames,1);neptune::draw::acquire(*frames);
            neptune::draw::op0e(frames->writer,4109236438u,{16,16},{0,0},{48,48},0xffffffff,0,0.0f);neptune::draw::submit(*frames);
            const G::DrawFailures errors{nullptr,[](void*,G::DrawFailureKind,std::uint32_t){throw std::runtime_error("Original draw reader failure");}};
            neptune::draw::RenderContext reader{s.geometry,s.fonts,s.scratch,s.lines,table,errors,1.0f};neptune::draw::render_latest(frames->frames,reader);
            check(s.geometry.vertex_cursor-s.geometry.vertex_base>menu_vertices,"Recovered command reader consumes same live texture table");
            D::submit(s.device,s.geometry,{bool(c.options.transparent),true,false});auto image=pixels(s.device);++readbacks;
            if(!previous_page.empty())check(image!=previous_page,"Four genuinely different page images");
            previous_page=image;
            if(cycle==0){baseline[page]=image;if(page==0||page==3)ppm(output+"\\initial-page-"+std::to_string(page)+".ppm",image,static_cast<unsigned>(s.metrics.width),static_cast<unsigned>(s.metrics.height));}
            if(cycle==1){
                check(image!=baseline[page],"Changed topmost control is visible in the common panel on every page");
                topmost_baseline[page]=image;baseline_geometry[page].assign(s.geometry.vertex_base,s.geometry.vertex_cursor);baseline_config.assign(c.config.storage.values.begin(),c.config.storage.values.end());
            }
            if(cycle==3){
                if(image!=topmost_baseline[page]){
                    ppm(output+"\\mismatch-page-"+std::to_string(page)+".ppm",image,static_cast<unsigned>(s.metrics.width),static_cast<unsigned>(s.metrics.height));
                    const auto count=s.geometry.vertex_cursor-s.geometry.vertex_base;std::size_t first=0;while(first<baseline_geometry[page].size()&&first<static_cast<std::size_t>(count)&&std::memcmp(&baseline_geometry[page][first],s.geometry.vertex_base+first,sizeof(G::Vertex))==0)++first;
                    std::cerr<<"pixel mismatch cycle="<<cycle<<" page="<<page<<" vertices="<<baseline_geometry[page].size()<<"/"<<count<<" first="<<first<<'\n';
                    if(first<baseline_geometry[page].size()&&first<static_cast<std::size_t>(count)){const auto& a=baseline_geometry[page][first];const auto& b=s.geometry.vertex_base[first];std::cerr<<"vertex before="<<a.position.x<<","<<a.position.y<<","<<a.uv.x<<","<<a.uv.y<<","<<a.color<<" after="<<b.position.x<<","<<b.position.y<<","<<b.uv.x<<","<<b.uv.y<<","<<b.color<<'\n';}
                    unsigned differences=0;for(std::size_t k=0;k<baseline_config.size();++k)if(baseline_config[k]!=c.config.storage.values[k]){if(differences<16)std::cerr<<"config difference "<<k<<" "<<unsigned(baseline_config[k])<<"/"<<unsigned(c.config.storage.values[k])<<'\n';++differences;}std::cerr<<"config differences="<<differences<<'\n';
                }
                check(image==topmost_baseline[page],"Every whole page is pixel-identical after restoring the same options");
            }
            if(cycle==4){check(image!=topmost_baseline[page],"Language alone changes real text pixels");english_baseline[page]=image;if(page==3)ppm(output+"\\english-menu.ppm",image,static_cast<unsigned>(s.metrics.width),static_cast<unsigned>(s.metrics.height));}
            if(cycle==5)check(image!=english_baseline[page],"Theme alone changes real page pixels");
            neptune::render_tail::WindowsContext native{s.window.handle,s.device.swap_chain,s.device.device,s.device.used_warp,s.clock.divisor,nullptr,nullptr,c.settings.language_id};
            const auto result=RSN::end_frame(s,c.options,true,counter,neptune::render_tail::windows_system(native));check(result.presented&&!result.device_lost,"Real recovered frame end and Present");++presents;
        }
        if(cycle==0)c.options.edit_topmost=1;
        if(cycle==1)c.options.edit_transparent=1;
        if(cycle==2)c.options.edit_transparent=0;
        if(cycle<3){check(O::commit(c.options,static_cast<int>(s.metrics.width),static_cast<int>(s.metrics.height),{&c,Context::write_setting}),"Original option requests rebuild");++rebuild_requests;}
        if(cycle==3||cycle==4){if(cycle==3)c.settings.language.requested=1;else c.settings.style.requested=1;check(S::update(c.settings,{menu_key_changed,exit_key_changed},producer,mode1,mode2,memory,settings_environment),"Original language/theme requests rebuild");++rebuild_requests;}
        std::cerr<<"session build "<<builds<<" passed\n";
    }
    notices.now=0x7fffffffffffffffLL;G::NotificationBinding binding{&s.geometry,&s.fonts,&s.scratch};const auto notice_renderer=G::notification_renderer(binding);
    N::render(notices,notice_memory,{s.metrics.width,s.metrics.font_sizes[1],s.metrics.line_heights[1],0xffffffff,0xff000000},notice_renderer);check(notices.allocated==0,"Original notification release consumer");
    auto bad=input;bad.rectangle.root_address=1;bool failed=false;try{RSN::rebuild(s,menu,c.settings,c.options,producer,init,bad,system);}catch(const Fatal& f){failed=f.code==6;}
    check(failed&&!s.window.handle&&!s.device.device&&!s.raster&&!s.groups,"Failed rectangle read stops before window/font/device creation");
    check(init.status==1&&WaitForSingleObject(event,0)==WAIT_TIMEOUT,"Failure preserves already-published initialization state");
    RSN::release_window(s,menu,init,system);RSN::release_retained(s);check(heap.active.empty(),"All session and retained CPU owners released");
    system.execution_state(ES_CONTINUOUS);CloseHandle(event);DeleteCriticalSection(&critical);check(UnregisterClassA("Neptune",s.window.instance)!=0,"Owned window class released");
    check(RegDeleteTreeA(HKEY_CURRENT_USER,key_path.c_str())==ERROR_SUCCESS,"Only own test registry removed");Context::active=nullptr;
    std::cout<<"{\"status\":\"PASS\",\"checks\":"<<checks<<",\"session_builds\":"<<builds<<",\"rebuild_requests\":"<<rebuild_requests<<",\"menu_nodes_per_build\":855,\"bound_fields\":547,\"pngs_per_build\":534,\"gpu_readbacks\":"<<readbacks<<",\"present_calls\":"<<presents<<",\"rectangle_reads\":"<<rectangle_reads<<",\"heap_allocations\":"<<heap.allocations<<",\"heap_releases\":"<<heap.releases<<",\"same_texture_owner\":true,\"original_config_persistence\":true,\"original_initialization_event\":true,\"negative_read_path\":true,\"visual_clock_pinned\":true,\"real_tab_input\":true,\"driver\":\"D3D11_WARP\",\"target_memory_callback_boundary\":true,\"device_and_sharing_test_inputs\":true,\"physical_dma\":false,\"whole_application\":false}\n";
    return 0;
}catch(const Fatal& f){std::cerr<<"Fatal render code="<<unsigned(f.code)<<" detail="<<f.detail<<'\n';return 2;}
catch(const std::exception& e){std::cerr<<"Failed after "<<checks<<" checks: "<<e.what()<<"; Win32="<<GetLastError()<<'\n';return 1;}}
