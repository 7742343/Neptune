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
LRESULT CALLBACK window_proc(HWND w,UINT m,WPARAM p,LPARAM q){return DefWindowProcA(w,m,p,q);}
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
#include "test_inputs.hpp"
#include <set>
namespace M=UI::menu; namespace C=neptune::config; namespace V=neptune::local_validation;
namespace N=neptune::notifications; namespace P=neptune::preset;
namespace S=neptune::settings;
namespace O=neptune::render_options;
namespace RS=neptune::render_selection;

namespace {
constexpr unsigned width=1480,height=850;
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
void save_image(const std::string& path,const std::vector<std::uint8_t>& pixels){
    std::ofstream f(path,std::ios::binary);check(bool(f),"Image output");f<<"P6\n"<<width<<' '<<height<<"\n255\n";
    for(std::size_t i=0;i<pixels.size();i+=4)f.write(reinterpret_cast<const char*>(pixels.data()+i),3);
}
}
int main(int argc,char** argv){try{
    check(argc==4,"Usage: menu_gpu_probe font.ttf shader_directory new_output_directory");
    char host[256]{};DWORD host_length=sizeof(host);check(GetComputerNameA(host,&host_length)&&std::strcmp(host,"PC-20260922EB2")==0,"Verified EB2 only");
    const std::string output=argv[3];check(output.rfind("D:\\Cases\\neptune1111d-source-eb2-20261113\\",0)==0,"Owned guest output");
    check(CreateDirectoryA(output.c_str(),nullptr)!=0,"New output directory");
    const auto font=read(argv[1]);check(font.size()==9268740,"Original font size");
    WNDCLASSEXA cls{};cls.cbSize=sizeof(cls);cls.lpfnWndProc=window_proc;cls.hInstance=GetModuleHandleA(nullptr);cls.lpszClassName="NeptuneOriginalMenuConsumerProbe";
    check(RegisterClassExA(&cls)!=0,"Register window");
    const auto hwnd=CreateWindowExA(0,cls.lpszClassName,"Recovered original menu consumer test",WS_POPUP,0,0,width,height,nullptr,nullptr,cls.hInstance,nullptr);
    check(hwnd!=nullptr,"Hidden owned test window");
    Heap heap;const auto memory=heap.api();Policy policy;R::BitmapAtlasAllocator allocator(policy);D::State device{};D::AtlasView atlas(device,allocator);CountAtlas counted(atlas);
    Com<ID3DBlob> vs,ps;compile(std::string(argv[2])+"\\ui_vertex.hlsl","vs_4_0",&vs.p);compile(std::string(argv[2])+"\\ui_pixel.hlsl","ps_4_0",&ps.p);
    const D::ShaderCode shaders{{static_cast<const std::uint8_t*>(vs.p->GetBufferPointer()),vs.p->GetBufferSize()},{static_cast<const std::uint8_t*>(ps.p->GetBufferPointer()),ps.p->GetBufferSize()}};
    F::RasterContext* raster=nullptr;check(F::create_raster(raster,font.data(),static_cast<std::uint32_t>(font.size()),memory)==0,"Font initialization");
    F::FontGroup* groups=nullptr;F::create_groups(groups,memory);std::uint32_t staging[1024]{};F::FontCache cache{groups,raster,staging,memory,&counted};
    G::Point path[1440]{};G::Buffers geometry{};geometry.path=path;G::LineTextures lines{};D::ArcTables arcs{};auto api=D::windows_system();api.create_device=create_device;
    check(D::initialize(device,hwnd,{0,0,width,height},shaders,api,geometry,memory,lines,staging,atlas,arcs),"Device initialization");
    check(device.used_warp==1&&device_requests==2,"Original WARP fallback");
    G::TextScratch scratch{};scratch.now=10000000;scratch.clock_divisor=10000;UI::GeometryBinding binding{&geometry,&cache,&scratch,&lines};const auto drawing=UI::geometry_drawing(binding);
    neptune::render_metrics::State dimensions{};neptune::render_metrics::dimensions(dimensions,{0,0,width,height});neptune::render_metrics::font_heights(dimensions,cache);
    UI::Theme theme{};theme.now=10000000;theme.clock_divisor=10000;
    CRITICAL_SECTION critical;InitializeCriticalSection(&critical);const auto sync=UI::windows_synchronization(&critical);UI::WindowStatus status{};
    const auto metrics=UI::overlays::geometry_metrics(binding);const auto platform=I::windows_platform(hwnd);const auto system=UI::frame::windows_system(hwnd);
    check(!system.iconic(system.user)&&!system.foreground(system.user),"Hidden frame gate isolates local cursor");
    neptune::display::State displays{};check(neptune::display::enumerate(displays,neptune::display::windows_system(),memory)==0,"Original real display enumeration");
    N::State notifications;notifications.now=10000000;
    N::MemoryApi notification_memory{&heap,[](void* p,std::size_t n){return static_cast<char16_t*>(Heap::allocate(p,n));},[](void* p,char16_t* q){Heap::release(p,q);},[](void*,std::uint32_t ms){Sleep(ms);}};
    N::ConfigBinding notification_binding{&notifications,notification_memory};G::NotificationBinding notification_geometry{&geometry,&cache,&scratch};const auto notification_renderer=G::notification_renderer(notification_geometry);
    N::Style notification_style{width,dimensions.font_sizes[1],dimensions.line_heights[1],0,0};
    Com<ID3D11Texture2D> target,readback;hr(device.swap_chain->GetBuffer(0,__uuidof(ID3D11Texture2D),reinterpret_cast<void**>(&target.p)),"Backbuffer");
    D3D11_TEXTURE2D_DESC desc{};target.p->GetDesc(&desc);check(desc.Width==width&&desc.Height==height,"Backbuffer size");desc.BindFlags=0;desc.Usage=D3D11_USAGE_STAGING;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;desc.MiscFlags=0;hr(device.device->CreateTexture2D(&desc,nullptr,&readback.p),"Readback texture");
    unsigned frames=0,page_compares=0,builds=0,config_actions=0,validation_checks=0,preset_switches=0,hotkey_changes=0,option_changes=0;std::size_t changed_bytes=0;
    auto draw=[&](){D::submit(device,geometry,{true,true,false});device.context->CopyResource(readback.p,target.p);D3D11_MAPPED_SUBRESOURCE mapped{};hr(device.context->Map(readback.p,0,D3D11_MAP_READ,0,&mapped),"Readback pixels");std::vector<std::uint8_t> pixels(width*height*4);for(unsigned y=0;y<height;++y)std::memcpy(pixels.data()+y*width*4,static_cast<const std::uint8_t*>(mapped.pData)+y*mapped.RowPitch,width*4);device.context->Unmap(readback.p,0);++frames;return pixels;};
    for(unsigned language=0;language<13;++language){
        std::cerr<<"language "<<language<<" constructing\n";
        Context context;Context::active=&context;context.language=language;auto& a=context.auxiliary;
        context.notices=&notification_binding;context.settings.language={13,static_cast<std::uint16_t>(language),static_cast<std::uint16_t>(language)};context.settings.style={20,0,0};context.settings.language_id=language;
        context.dimensions=dimensions;context.displays=&displays;context.settings.language_map=RS::original_language_map;
        RS::apply_visual_settings(context.selection,context.settings,RS::original_themes.data(),sync);
        check(context.selection.language_revision==1&&context.settings.language_id==language,"Original synchronized language update");
        RS::bind_theme(theme,context.selection,context.settings,dimensions,{0,0,width,height});
        notification_style.foreground=theme.colors[1];notification_style.background=theme.colors[0];
        text(context.options.resolution,u"1920x1080");text(context.options.edit_resolution,u"1920x1080");context.options.custom_width=1920;context.options.custom_height=1080;
        context.options.fps_limit=context.options.edit_fps_limit=60;context.options.maximum_frequency=displays.maximum_frequency;
        context.inputs={dimensions.height_scale,dimensions.font_sizes[1],dimensions.font_sizes[3],nullptr,[](void*,std::int32_t index){return I::palette[index];}};
        a.f_28eff1=1;
        neptune::display::ScaleState selected_monitor{};RS::select_monitor(context.selection,context.options,displays,selected_monitor);
        check(context.selection.monitor_names[0]==reinterpret_cast<const char16_t*>(displays.monitors[0].name),"Original monitor names bound to real enumeration");
        text(a.f_28e230,u"127.0.0.1");text(a.f_28e250,u"12345");text(a.f_28e25c,u"00000000");text(a.f_2a7410,u"127.0.0.1");text(a.f_2a744e,u"12345");text(a.f_2e8688,u"1920x1080");
        const std::string directory=output+"\\config-"+std::to_string(language);check(CreateDirectoryA(directory.c_str(),nullptr)!=0,"New isolated configuration directory");
        const std::string key_path="SOFTWARE\\NeptuneRecoveryTests\\Menu-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(language);
        HKEY key=nullptr;DWORD disposition=0;check(RegCreateKeyExA(HKEY_CURRENT_USER,key_path.c_str(),0,nullptr,0,KEY_ALL_ACCESS,nullptr,&key,&disposition)==ERROR_SUCCESS&&disposition==REG_CREATED_NEW_KEY,"New isolated configuration key");RegCloseKey(key);
        C::Win32StorageContext storage_context{GetProcessHeap(),HKEY_CURRENT_USER,key_path.c_str(),oom};
        C::LocalStore store{C::make_win32_file_api(storage_context),C::make_win32_config_registry(storage_context),directory,&notification_binding,N::notify_config};
        context.environment=C::make_local_environment(store);
        C::register_tables(context.config.tables,context.config.storage,context.environment.tables);
        C::initialize_selection(context.config.ar,context.config.items,context.config.ar_keys,context.config.item_keys,context.config.ar_key_count,context.config.item_key_count);
        M::Menu menu{nullptr,nullptr,theme,{width*0.5f,height*0.5f},drawing,memory,{&context,Context::resolve},Context::actions(),{V::resolution,V::ipv4,V::port,V::uuid,V::endpoint}};
        M::build(menu);++builds;
        for(unsigned i=0;i<5;++i)check(context.calls[i]==1,"Original initialization callback order completed");
        unsigned nodes=0;for(auto* n=menu.root;n;n=n->allocation_next)++nodes;check(nodes==855,"Exact original node count");check(context.bound.size()==547,"Every original menu binding resolved");
        auto& root=M::as<UI::Window>(menu.root);auto* tab_node=find(menu.root,[](auto* n){return n->kind==4;});check(tab_node!=nullptr,"Original four-page tabs exist");auto& tabs=M::as<UI::Tabs>(tab_node);check(tabs.count==4&&tabs.selected==3,"Original initial page");
        I::Keys keys=I::windows_keys();I::Runtime runtime{};runtime.shown=1;runtime.viewport[2]=width;runtime.viewport[3]=height;
        P::Latches preset_latches{};
        const P::Notice preset_notice{&notification_binding,[](void* p,const char16_t* fmt,const std::uint64_t* args){auto& n=*static_cast<N::ConfigBinding*>(p);N::push(*n.state,n.memory,fmt,args);}};
        std::uint8_t menu_key_changed=0,exit_key_changed=0;
        neptune::display::Producer producer{};neptune::object_names::Cache mode1{},mode2{};
        const S::Environment settings_environment{&context,Context::write_setting,Context::setting_toast,Context::setting_popup,neptune::display::windows_threads()};
        UI::frame::Settings settings{{-100,-100},{1,1},{0,0},0,0,0,0};
        auto generate=[&](){geometry.vertex_cursor=geometry.vertex_base;geometry.index_cursor=geometry.index_base;scratch.now=theme.now;UI::frame::update(root,settings,keys,runtime,theme,drawing,status,sync,metrics,platform,system);check(!S::update(context.settings,{menu_key_changed,exit_key_changed},producer,mode1,mode2,memory,settings_environment),"Full lifecycle rebuild is outside this component test");check(!O::commit(context.options,width,height,{&context,Context::write_setting}),"Display rebuild is outside this isolated menu test");C::flush_changes(context.config,context.environment);P::update(context.config,preset_latches,keys,runtime.local_last_key,runtime.remote_last_key,language,context.environment,preset_notice);N::render(notifications,notification_memory,notification_style,notification_renderer);const auto n=geometry.vertex_cursor-geometry.vertex_base;check(n>100,"Real original menu geometry");for(auto* p=geometry.index_base;p<geometry.index_cursor;++p)check(*p<static_cast<std::uint32_t>(n),"Index range");};
        auto device_key=[&](int k,bool pressed){const auto mask=static_cast<std::uint8_t>(1u<<((k&3)*2));for(auto& sample:keys.samples){if(pressed)sample[k>>2]|=mask;else sample[k>>2]&=static_cast<std::uint8_t>(~mask);}};
        auto event=[&](float x,float y){settings.target_mouse={static_cast<std::int32_t>(x),static_cast<std::int32_t>(y)};generate();};
        auto click=[&](float x,float y){device_key(1,false);event(x,y);device_key(1,true);event(x,y);device_key(1,false);event(x,y);};
        auto click_node=[&](UI::Node& n){click(n.origin.x+n.position.x+n.size.x*0.5f,n.origin.y+n.position.y+n.size.y*0.5f);};
        auto button=[&](void(*fn)()){auto* n=find(menu.root,[&](auto* p){return p->kind==10&&M::as<UI::Button>(p).activate==fn;});check(n!=nullptr,"Original action button exists");click_node(*n);generate();};
        generate();const std::vector<G::Vertex> cold(geometry.vertex_base,geometry.vertex_cursor);const auto cold_pixels=draw();const auto upload_count=counted.uploads;
        generate();check(cold.size()==static_cast<std::size_t>(geometry.vertex_cursor-geometry.vertex_base)&&std::memcmp(cold.data(),geometry.vertex_base,cold.size()*sizeof(G::Vertex))==0,"Original menu cold/warm geometry identical");check(cold_pixels==draw()&&counted.uploads==upload_count,"Original menu warm pixels and font cache");
        std::vector<std::uint8_t> last_page;
        void(*resetters[])()={Context::esp,Context::ar,Context::items,Context::advanced};
        for(unsigned page=0;page<4;++page){
            click(tab_node->origin.x+tab_node->position.x+(tabs.begin[page].x+tabs.end[page].x)*0.5f,tab_node->origin.y+tab_node->position.y+(tabs.begin[page].y+tabs.end[page].y)*0.5f);
            check(tabs.selected==static_cast<int>(page),"Actual input switched original tab");generate();const auto pixels=draw();
            if(!last_page.empty()){check(pixels!=last_page,"Distinct original page pixels");++page_compares;}last_page=pixels;
            if(language<2)save_image(output+"\\lang-"+std::to_string(language)+"-page-"+std::to_string(page)+".ppm",pixels);
            auto* toggle_node=find(&tabs.pages[page]->node,[&](auto* n){if(n->kind!=7)return false;const auto ptr=reinterpret_cast<std::uintptr_t>(M::as<UI::Toggle>(n).value);const auto lo=reinterpret_cast<std::uintptr_t>(context.config.storage.values.data());return ptr>=lo&&ptr<lo+context.config.storage.values.size();});
            check(toggle_node!=nullptr,"Page has real configuration toggle");auto& toggle=M::as<UI::Toggle>(toggle_node);const auto before=*toggle.value;click_node(*toggle_node);check(*toggle.value==!before,"Input writes actual configuration");theme.now+=3000000;generate();const auto changed=draw();check(changed!=pixels,"Configuration edit changes actual GPU pixels");for(std::size_t i=0;i<pixels.size();++i)changed_bytes+=pixels[i]!=changed[i];
            const auto calls=context.calls[page];button(resetters[page]);check(context.calls[page]==calls+1&&*toggle.value==before,"Original reset consumer restores page setting");++config_actions;
        }
        // Distinct real preset data, original key edge processing, and a genuine
        // dropdown selection must all reach the active configuration consumer.
        auto select_page=[&](unsigned page){click(tab_node->origin.x+tab_node->position.x+(tabs.begin[page].x+tabs.end[page].x)*0.5f,tab_node->origin.y+tab_node->position.y+(tabs.begin[page].y+tabs.end[page].y)*0.5f);generate();check(tabs.selected==static_cast<int>(page),"Preset test page selection");};
        select_page(1);
        auto* preset_toggle=find(&tabs.pages[1]->node,[&](auto* n){if(n->kind!=7)return false;const auto p=reinterpret_cast<std::uintptr_t>(M::as<UI::Toggle>(n).value);const auto lo=reinterpret_cast<std::uintptr_t>(context.config.storage.values.data());return p>=lo&&p<lo+context.config.storage.values.size();});check(preset_toggle!=nullptr,"AR preset editable control");
        auto& live=M::as<UI::Toggle>(preset_toggle);const auto initial=*live.value;click_node(*preset_toggle);check(*live.value==!initial,"Preset zero distinct data edit");
        const auto cycle=context.config.ar.cycle_key;
        device_key(cycle,true);generate();check(context.config.ar.selected==1&&*live.value==initial,"Cycle applies preset one data");generate();check(context.config.ar.selected==1,"Held key does not repeat preset change");
        device_key(cycle,false);generate();device_key(cycle,true);generate();check(context.config.ar.selected==2,"Second key edge selects preset two");device_key(cycle,false);generate();device_key(cycle,true);generate();check(context.config.ar.selected==0&&*live.value==!initial,"Cycle wraps and restores edited preset zero");device_key(cycle,false);generate();preset_switches+=3;
        auto* selector_node=find(&tabs.pages[1]->node,[&](auto* n){return n->kind==12&&M::as<UI::Dropdown>(n).value==reinterpret_cast<std::int16_t*>(&context.config.ar.previous);});check(selector_node!=nullptr,"Original pending-preset dropdown");auto& selector=M::as<UI::Dropdown>(selector_node);
        auto select_preset=[&](unsigned index){click(selector.node.origin.x+(selector.begin.x+selector.end.x)*0.5f,selector.node.origin.y+(selector.begin.y+selector.end.y)*0.5f);generate();check(selector.opening!=0&&root.hovered_popup.options==selector.options,"Original preset popup opened");const auto at=root.hovered_popup.position;click(at.x+selector.width*0.5f,at.y+theme.row_height*(index+0.5f));event(-100,-100);generate();check(context.config.ar.selected==index,"Dropdown selection reaches active preset");++preset_switches;};
        select_preset(1);check(*live.value==initial,"Dropdown applies unmodified preset");select_preset(0);check(*live.value==!initial,"Dropdown restores modified preset");button(Context::ar);++config_actions;select_page(3);
        C::flush_changes(context.config,context.environment);const auto saved=context.config.storage.values;
        button(Context::export_config);check(context.calls[6]==1,"Original export action");check(GetFileAttributesA((directory+"\\Neptune.conf").c_str())!=INVALID_FILE_ATTRIBUTES,"Original file consumer created Neptune.conf");++config_actions;
        auto* toggle_node=find(&tabs.pages[3]->node,[&](auto* n){if(n->kind!=7)return false;const auto p=reinterpret_cast<std::uintptr_t>(M::as<UI::Toggle>(n).value);const auto lo=reinterpret_cast<std::uintptr_t>(context.config.storage.values.data());return p>=lo&&p<lo+context.config.storage.values.size();});check(toggle_node!=nullptr,"Import mutation control");auto& toggle=M::as<UI::Toggle>(toggle_node);const auto before=*toggle.value;click_node(*toggle_node);check(*toggle.value!=before,"Actual edit before import");button(Context::import);check(context.calls[5]==1&&*toggle.value==before,"Original import restores actual control");check(context.config.storage.values==saved,"All configuration storage restored");++config_actions;
        auto* input_node=find(menu.root,[](auto* n){return n->kind==11&&M::as<UI::Input>(n).validate==V::resolution;});check(input_node!=nullptr,"Original resolution input found");auto& input=M::as<UI::Input>(input_node);
        check(input.validate(input.value)==1,"Original valid resolution");click(input.node.origin.x+input.node.position.x+input.node.size.x-4,input.node.origin.y+input.node.position.y+input.node.size.y*0.5f);check(input.editing!=0,"Resolution editing through real input dispatcher");
        // The full 10-unit valid resolution fills the original capacity. Backspace
        // and an invalid character exercise the actual key consumer and validator.
        device_key(8,true);generate();device_key(8,false);generate();device_key(0x41,true);generate();device_key(0x41,false);generate();check(input.validate(input.value)==0,"Original validator rejects user-entered malformed resolution");
        device_key(8,true);generate();device_key(8,false);generate();device_key(0x30,true);generate();device_key(0x30,false);generate();check(input.validate(input.value)==1,"Original validator accepts repaired input");validation_checks+=3;
        event(-100,-100);
        auto set_hotkey=[&](S::KeyChoice& value,std::uint8_t& changed,const char* registry_name,int requested){
            auto* n=find(menu.root,[&](auto* node){return node->kind==13&&M::as<UI::KeyBind>(node).value==reinterpret_cast<std::int16_t*>(&value.requested);});check(n!=nullptr,"Original menu/exit hotkey control");
            auto& control=M::as<UI::KeyBind>(n);const auto before=value.current;changed=0;
            const float px=n->origin.x+n->position.x+n->size.x-theme.line_height*2.4f,py=n->origin.y+n->position.y+n->size.y-4;
            auto trace_key=[&](const char* stage){if(language==0)std::cerr<<registry_name<<" "<<stage<<" origin="<<n->origin.x<<","<<n->origin.y<<" pos="<<n->position.x<<","<<n->position.y<<" size="<<n->size.x<<","<<n->size.y<<" click="<<px<<","<<py<<" hit="<<I::key_hit(control,{px-n->origin.x,py-n->origin.y},theme)<<" capture="<<unsigned(control.capturing)<<" held="<<unsigned(control.remote_down)<<" hover="<<unsigned(control.pressed)<<" block="<<unsigned(runtime.capture.block_controls)<<" owner="<<runtime.capture.remote_owner<<" node="<<n<<" global_capture="<<unsigned(runtime.capture.remote_active)<<"\n";};
            device_key(1,false);event(px,py);trace_key("hover");device_key(1,true);event(px,py);trace_key("press");device_key(1,false);event(px,py);trace_key("release");check(control.capturing!=0,"Original hotkey capture started");
            device_key(requested,true);generate();check(control.capturing==0&&runtime.remote_last_key==requested,"Original key capture consumed the requested physical key");device_key(requested,false);generate();event(-100,-100);
            const auto result=static_cast<std::uint16_t>(requested==8?0:requested);
            if(S::invalid_hotkey(result)){check(value.current==before&&value.requested==before&&changed==0,"Invalid hotkey rejected without changing current value");}
            else{check(value.current==result&&value.requested==result&&changed==1,"Captured hotkey reaches settings consumer and latch");std::uint16_t stored=0xffff;DWORD bytes=2;check(RegGetValueA(HKEY_CURRENT_USER,key_path.c_str(),registry_name,RRF_RT_REG_BINARY,nullptr,&stored,&bytes)==ERROR_SUCCESS&&bytes==2&&stored==result,"Original two-byte hotkey persisted to real isolated HKCU");}
            ++hotkey_changes;
        };
        set_hotkey(context.settings.menu_key,menu_key_changed,"menu_hotkey",0x75);set_hotkey(context.settings.menu_key,menu_key_changed,"menu_hotkey",0x20);set_hotkey(context.settings.menu_key,menu_key_changed,"menu_hotkey",8);
        set_hotkey(context.settings.exit_key,exit_key_changed,"exit_hotkey",0x76);set_hotkey(context.settings.exit_key,exit_key_changed,"exit_hotkey",0x0d);set_hotkey(context.settings.exit_key,exit_key_changed,"exit_hotkey",8);
        // Real original toggles now bind the recovered display state, not the
        // auxiliary test image. Window-rebuild options remain a separate test.
        auto option_toggle=[&](std::uint8_t& edited,const char* name,const void* current,DWORD bytes){
            auto* node=find(menu.root,[&](auto* n){return n->kind==7&&M::as<UI::Toggle>(n).value==&edited;});check(node!=nullptr,"Original render-option toggle");
            for(unsigned pass=0;pass<2;++pass){const auto before=edited;click_node(*node);check(edited==!before,"Original input edits render option");std::uint32_t stored=0;DWORD n=bytes;check(RegGetValueA(HKEY_CURRENT_USER,key_path.c_str(),name,RRF_RT_REG_BINARY,nullptr,&stored,&n)==ERROR_SUCCESS&&n==bytes&&std::memcmp(&stored,current,bytes)==0,"Recovered render option persisted through real HKCU");++option_changes;}
        };
        option_toggle(context.options.edit_custom_resolution,"custom_resolution_enable",&context.options.custom_resolution,1);
        check(context.options.aspect_scale==1.0f,"Disabled custom resolution restores original aspect scale");
        option_toggle(context.options.edit_draw_fps,"draw_fps",&context.options.draw_fps,1);
        option_toggle(context.options.edit_multi_processor,"muti_processor",&context.options.multi_processor,1);
        option_toggle(context.options.edit_super_optimization,"super_optim_0515",&context.options.super_optimization,4);
        check(notifications.allocated>=2,"Original config notification producer consumed");notifications.now+=0x5f60810;generate();check(notifications.allocated==0,"Original notification expiry consumer releases messages");
        UI::release_nodes(menu.root,memory);check(menu.root==nullptr,"Original menu allocation-chain teardown");check(RegDeleteTreeA(HKEY_CURRENT_USER,key_path.c_str())==ERROR_SUCCESS,"Only owned temporary key removed");Context::active=nullptr;
        std::cerr<<"language "<<language<<" passed\n";
    }
    hr(device.swap_chain->Present(0,0),"Present");
    readback.p->Release();readback.p=nullptr;target.p->Release();target.p=nullptr;
    for(auto& monitor:displays.monitors)if(monitor.name)memory.release(memory.user,monitor.name);
    F::release_text_scratch(scratch.glyphs,memory);F::release_groups(groups,memory);F::release_raster(raster,memory);memory.release(memory.user,geometry.normals);geometry.normals=nullptr;geometry.normal_capacity=0;
    D::release(device,geometry,allocator,memory);check(heap.active.empty(),"All UI/font/display/notification CPU allocations released");DeleteCriticalSection(&critical);check(DestroyWindow(hwnd)!=0,"Destroy owned window");check(UnregisterClassA(cls.lpszClassName,cls.hInstance)!=0,"Unregister owned class");
    std::cout<<"{\"status\":\"PASS\",\"checks\":"<<checks<<",\"menu_builds\":"<<builds<<",\"nodes_per_build\":855,\"bound_fields\":547,\"languages\":13,\"page_compares\":"<<page_compares<<",\"gpu_readbacks\":"<<frames<<",\"config_button_actions\":"<<config_actions<<",\"preset_switches\":"<<preset_switches<<",\"resolution_checks\":"<<validation_checks<<",\"settings_hotkey_actions\":"<<hotkey_changes<<",\"render_option_actions\":"<<option_changes<<",\"changed_pixel_bytes\":"<<changed_bytes<<",\"atlas_uploads\":"<<counted.uploads<<",\"heap_allocations\":"<<heap.allocations<<",\"heap_releases\":"<<heap.releases<<",\"original_layout\":true,\"real_font_and_geometry\":true,\"original_input_dispatch\":true,\"original_config_consumers\":true,\"original_preset_keyboard_and_dropdown_consumers\":true,\"real_win32_file_and_registry\":true,\"original_config_notifications\":true,\"real_display_enumeration\":true,\"driver\":\"D3D11_WARP\",\"device_and_sharing_test_boundaries\":true,\"physical_gpu\":false,\"physical_dma\":false,\"whole_application\":false}\n";
    return 0;
}catch(const std::exception& e){std::cerr<<"Failed after "<<checks<<" checks: "<<e.what()<<"; Win32="<<GetLastError()<<'\n';return 1;}}
