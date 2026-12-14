// Real D3D11 consumer of all fifteen recovered widget renderers.
// Layout/labels here are TEST INPUT, not the original menu or application.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "../ui_interaction/ui_interaction.hpp"
#include "ui_frame.hpp"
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
void node(UI::Node& n,int kind,G::Point p,G::Point size){n.kind=kind;n.visible=1;n.position=p;n.size=size;}
}
int main(int argc,char** argv){try{
    check(argc==4,"Usage: ui_gpu_probe font.ttf shader_directory output.ppm");const auto font=read(argv[1]);check(font.size()==9268740,"Original font size");
    WNDCLASSEXA cls{};cls.cbSize=sizeof(cls);cls.lpfnWndProc=window_proc;cls.hInstance=GetModuleHandleA(nullptr);cls.lpszClassName="NeptuneFrameComponentProbe";check(RegisterClassExA(&cls)!=0,"Register window");
    const auto hwnd=CreateWindowExA(0,cls.lpszClassName,"Recovered UI interaction - test layout",WS_POPUP,0,0,720,520,nullptr,nullptr,cls.hInstance,nullptr);check(hwnd!=nullptr,"Hidden test window");
    Heap heap;const auto memory=heap.api();Policy policy;R::BitmapAtlasAllocator allocator(policy);D::State device{};D::AtlasView atlas(device,allocator);CountAtlas counted(atlas);
    Com<ID3DBlob> vs,ps;compile(std::string(argv[2])+"\\ui_vertex.hlsl","vs_4_0",&vs.p);compile(std::string(argv[2])+"\\ui_pixel.hlsl","ps_4_0",&ps.p);
    const D::ShaderCode shaders{{static_cast<const std::uint8_t*>(vs.p->GetBufferPointer()),vs.p->GetBufferSize()},{static_cast<const std::uint8_t*>(ps.p->GetBufferPointer()),ps.p->GetBufferSize()}};
    F::RasterContext* raster=nullptr;check(F::create_raster(raster,font.data(),static_cast<std::uint32_t>(font.size()),memory)==0,"Font initialization");F::FontGroup* groups=nullptr;F::create_groups(groups,memory);std::uint32_t staging[1024]{};F::FontCache cache{groups,raster,staging,memory,&counted};
    G::Point path[1440]{};G::Buffers geometry{};geometry.path=path;G::LineTextures lines{};D::ArcTables arcs{};auto api=D::windows_system();api.create_device=create_device;check(D::initialize(device,hwnd,{0,0,720,520},shaders,api,geometry,memory,lines,staging,atlas,arcs),"Device initialization");check(device.used_warp==1 && device_requests==2,"Original WARP fallback");
    G::TextScratch scratch{};scratch.now=10000000;scratch.clock_divisor=10000;UI::GeometryBinding binding{&geometry,&cache,&scratch,&lines};const auto drawing=UI::geometry_drawing(binding);
    UI::Theme theme{{0xffb1d8c2,0xff252220,0xffeeeeee,0xffdbefe2,0xffa1aaa4,0xff67706a},18,16,10000000,10000,25,0,{0,0,720,520}};
    CRITICAL_SECTION critical;InitializeCriticalSection(&critical);const auto sync=UI::windows_synchronization(&critical);UI::WindowStatus status{};constexpr char16_t status_text[]=u"Rendering component test; menu recovery continues";UI::set_status(status,status_text,sizeof(status_text)/sizeof(char16_t)-1);
    UI::Window root{};node(root.node,0,{8,8},{704,504});root.label=u"Neptune renderer / test layout";root.close_position={688,20};root.minimize_position={662,20};root.close_radius=root.minimize_radius=9;
    const auto text_height=F::find_group(cache,16,false)->vertical.ascender;
    UI::Panel panel{};node(panel.node,2,{12,34},{326,406});panel.label=u"Original widget functions";panel.font_size=16;panel.title_height=text_height;panel.title_width=F::measure_text(cache,16,panel.label,0,nullptr,false);
    UI::Help help{};node(help.node,1,{278,67},{35,18});help.label=u"Recovered hint text";help.owner=&root;help.hovered=0;help.hovered_position={270,90};
    UI::Label label{};node(label.node,5,{28,77},{270,18});label.label=u"\u4e2d\u6587 / dynamic text";label.font_size=16;label.text_height=text_height;
    std::uint8_t enabled=1;UI::Checkbox checkbox{};node(checkbox.node,6,{28,114},{270,18});checkbox.label=u"Checkbox";checkbox.value=&enabled;
    UI::Toggle toggle{};node(toggle.node,7,{28,149},{286,18});toggle.label=u"Animated switch";toggle.value=&enabled;toggle.observed=1;toggle.changed_at=8000000;toggle.font_size=16;toggle.text_height=text_height;
    std::int16_t radio_value=1;UI::Radio radio{};node(radio.node,8,{28,184},{270,80});radio.label=u"Radio choices";radio.first=u"First";radio.second=u"Second";radio.third=u"Third";radio.value=&radio_value;radio.first_width=40;radio.second_width=58;radio.third_width=42;radio.font_size=16;radio.text_height=text_height;
    std::int16_t slider_value=72;UI::Slider slider{};node(slider.node,9,{28,303},{286,35});slider.label=u"Range";slider.value=&slider_value;slider.minimum=0;slider.maximum=100;slider.step=1;slider.displayed=72;slider.from=72;slider.suffix=u"%";slider.font_size=16;slider.text_height=text_height;
    static unsigned button_calls=0;UI::Button button{};button.activate=[](){++button_calls;};node(button.node,10,{28,360},{286,56});button.label=u"Two-line\nbutton";button.font_size=16;button.text_height=text_height;
    char16_t input_value[64]=u"Local input";UI::Input input{};node(input.node,11,{360,80},{300,25});input.label=u"Text";input.width=190;input.font_size=16;input.text_height=text_height;input.value=input_value;input.capacity=64;input.focused=0;input.validate=[](const char16_t* p)->std::uint8_t{return p[0]!=0;};
    const char16_t* options[]={u"First item",u"Second item",u"Third item"};std::int16_t option_count=3,selected=1;UI::Dropdown dropdown{};node(dropdown.node,12,{360,124},{300,50});dropdown.label=u"Dropdown";dropdown.options=options;dropdown.count=&option_count;dropdown.value=&selected;dropdown.owner=&root;dropdown.width=180;dropdown.begin={480,124};dropdown.end={660,149};dropdown.caption_offset=0;dropdown.font_size=16;dropdown.text_height=text_height;
    std::int16_t key=0x24;UI::KeyBind keybind{};node(keybind.node,13,{360,180},{300,18});keybind.label=u"Key binding";keybind.value=&key;keybind.font_size=16;keybind.text_height=text_height;
    std::uint16_t color=0x07e0;UI::ColorSelect color_select{};node(color_select.node,14,{360,220},{300,18});color_select.label=u"Color";color_select.value=&color;color_select.owner=&root;color_select.font_size=16;color_select.text_height=text_height;
    std::int16_t amount=42;UI::Stepper stepper{};node(stepper.node,15,{360,260},{300,18});stepper.label=u"Value";stepper.value=&amount;stepper.minimum=0;stepper.maximum=99;stepper.step=3;stepper.hit_bottom=21;stepper.suffix=u"px";stepper.font_size=16;stepper.text_height=text_height;stepper.left0=150;stepper.left1=178;stepper.right0=184;stepper.right1=212;stepper.suffix_x=282;stepper.top=-3;stepper.bottom=21;stepper.radius=9;stepper.gap=3;
    UI::Panel page0{},page1{};page0.label=u"Tab one";page1.label=u"Tab two";UI::Tabs tabs{};node(tabs.node,4,{360,310},{300,106});tabs.count=2;tabs.selected=0;tabs.hovered=tabs.pressed=-1;tabs.header_bottom=30;tabs.pages[0]=&page0;tabs.pages[1]=&page1;tabs.begin[0]={2,2};tabs.begin[1]={150,2};tabs.end[0]={150,30};tabs.end[1]={298,30};tabs.caption[0]={75,6};tabs.caption[1]={224,6};
    UI::Node* list[]={&panel.node,&help.node,&label.node,&checkbox.node,&toggle.node,&radio.node,&slider.node,&button.node,&input.node,&dropdown.node,&keybind.node,&color_select.node,&stepper.node,&tabs.node};root.node.children=list[0];for(unsigned i=0;i+1<sizeof(list)/sizeof(list[0]);++i)list[i]->next=list[i+1];
    const auto metrics=UI::overlays::geometry_metrics(binding);
    I::Keys keys=I::windows_keys();I::Runtime runtime{};runtime.shown=1;runtime.viewport[2]=720;runtime.viewport[3]=520;const auto platform=I::windows_platform(hwnd);
    UI::frame::Settings settings{{-100,-100},{1,1},{0,0},0,0,0,0};const auto system=UI::frame::windows_system(hwnd);
    check(!system.iconic(system.user)&&!system.foreground(system.user),"Hidden window frame gate");UI::frame::PointI actual_cursor{};check(system.cursor(system.user,&actual_cursor),"Real GetCursorPos adapter");
    auto generate=[&](){geometry.vertex_cursor=geometry.vertex_base;geometry.index_cursor=geometry.index_base;UI::frame::update(root,settings,keys,runtime,theme,drawing,status,sync,metrics,platform,system);const auto count=geometry.vertex_cursor-geometry.vertex_base;check(count>0,"Real vertices");for(auto* p=geometry.index_base;p<geometry.index_cursor;++p)check(*p<static_cast<std::uint32_t>(count),"Index range");};

    generate();const std::vector<G::Vertex> vertices(geometry.vertex_base,geometry.vertex_cursor);const std::vector<std::uint32_t> indices(geometry.index_base,geometry.index_cursor);const auto uploads=counted.uploads;generate();check(geometry.vertex_cursor-geometry.vertex_base==static_cast<std::ptrdiff_t>(vertices.size()),"Warm vertex count");check(geometry.index_cursor-geometry.index_base==static_cast<std::ptrdiff_t>(indices.size()),"Warm index count");check(std::memcmp(vertices.data(),geometry.vertex_base,vertices.size()*sizeof(G::Vertex))==0,"Cold/warm vertex identity");check(std::memcmp(indices.data(),geometry.index_base,indices.size()*4)==0,"Cold/warm index identity");check(counted.uploads==uploads,"Warm font cache");check(root.hovered_label==nullptr,"No stale hint after full frame");
    Com<ID3D11Texture2D> target,readback;hr(device.swap_chain->GetBuffer(0,__uuidof(ID3D11Texture2D),reinterpret_cast<void**>(&target.p)),"Backbuffer");D3D11_TEXTURE2D_DESC desc{};target.p->GetDesc(&desc);check(desc.Width==720 && desc.Height==520,"Backbuffer size");desc.BindFlags=0;desc.Usage=D3D11_USAGE_STAGING;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;desc.MiscFlags=0;hr(device.device->CreateTexture2D(&desc,nullptr,&readback.p),"Readback texture");
    auto draw=[&](){D::submit(device,geometry,{true,true,false});device.context->CopyResource(readback.p,target.p);D3D11_MAPPED_SUBRESOURCE mapped{};hr(device.context->Map(readback.p,0,D3D11_MAP_READ,0,&mapped),"Readback pixels");std::vector<std::uint8_t> pixels(720*520*4);for(unsigned y=0;y<520;++y)std::memcpy(pixels.data()+y*720*4,static_cast<const std::uint8_t*>(mapped.pData)+y*mapped.RowPitch,720*4);device.context->Unmap(readback.p,0);return pixels;};
    const auto image=draw();check(image==draw(),"Repeated pixels");
    auto device_key=[&](int key,bool pressed){const auto mask=static_cast<std::uint8_t>(1u<<((key&3)*2));for(auto& sample:keys.samples){if(pressed)sample[key>>2]|=mask;else sample[key>>2]&=static_cast<std::uint8_t>(~mask);}};
    auto event=[&](float x,float y){settings.target_mouse={static_cast<std::int32_t>(x+8),static_cast<std::int32_t>(y+8)};generate();};
    auto click=[&](float x,float y){device_key(1,false);event(x,y);device_key(1,true);event(x,y);device_key(1,false);event(x,y);};
    click(100,120);check(enabled==0,"Original Checkbox input changed storage");
    generate();const auto changed=draw();check(changed!=image,"Changed checkbox/switch reaches actual pixels");std::size_t differences=0;for(std::size_t i=0;i<image.size();++i)if(image[i]!=changed[i])++differences;check(differences>100,"Nontrivial changed pixels");
    click(100,155);check(enabled==1,"Original Toggle input changed storage");
    click(100,380);check(button_calls==1,"Button callback exactly once");
    click(370,215);check(radio_value==1,"Radio miss preserves selection");
    click(30,210);check(radio_value==0,"Radio selection");
    click(220,330);check(slider_value>=60&&slider_value<=70,"Slider floor and clamp");
    click(520,267);check(amount==39,"Stepper left");click(555,267);check(amount==42,"Stepper right");
    click(600,324);check(tabs.selected==1,"Tab selection and old-page reset");
    click(600,188);check(keybind.capturing!=0,"Key capture starts");device_key(0x41,true);event(600,188);device_key(0x41,false);check(key==0x41&&runtime.remote_last_key==0x41,"Key capture consumes target key");
    click(550,90);check(input.editing!=0,"Input editing active");device_key(0x31,true);event(550,90);device_key(0x31,false);check(std::u16string(input_value)==u"Local input1","Input character consumer");
    click(550,135);check(dropdown.opening!=0&&runtime.capture.remote_owner==&dropdown.node,"Dropdown capture");generate();const auto popup_pixels=draw();check(popup_pixels!=changed,"Dropdown popup pixels");click(500,187);check(selected==1,"Dropdown selection from original popup rows");event(-20,-20);check(!runtime.capture.remote_active,"Leaving popup clears input capture");
    click(640,225);check(color_select.opening!=0,"Palette capture");generate();const auto palette_pixels=draw();check(palette_pixels!=popup_pixels,"Color palette pixels");click(280,250);check(color!=0x07e0,"Palette updates RGB565");event(-20,-20);
    const auto old_x=root.node.position.x;device_key(1,false);event(100,10);device_key(1,true);event(100,10);event(110,10);device_key(1,false);event(110,10);check(root.node.position.x==old_x+10,"Window dragging");
    const auto local_keys=I::windows_keys();check(local_keys.async_state!=nullptr,"Win32 key adapter");
    platform.move_window(platform.user,31,47);RECT moved{};check(GetWindowRect(hwnd,&moved)!=0&&moved.left==31&&moved.top==47,"Actual SetWindowPos consumer");
    generate();const auto final_image=draw();check(final_image!=changed,"All input changes reach actual GPU");
    platform.minimize(platform.user);check(IsIconic(hwnd)!=0,"Actual SendMessageA minimize consumer");
    geometry.vertex_cursor=geometry.vertex_base;geometry.index_cursor=geometry.index_base;const auto tick=GetTickCount64();UI::frame::update(root,settings,keys,runtime,theme,drawing,status,sync,metrics,platform,system);check(geometry.vertex_cursor==geometry.vertex_base&&geometry.index_cursor==geometry.index_base,"Iconic frame skips drawing and input");check(GetTickCount64()-tick>=10,"Original Sleep15 consumer");
    std::ofstream ppm(argv[3],std::ios::binary);check(bool(ppm),"Image output");ppm<<"P6\n720 520\n255\n";for(std::size_t i=0;i<image.size();i+=4)ppm.write(reinterpret_cast<const char*>(image.data()+i),3);ppm.close();
    hr(device.swap_chain->Present(0,0),"Present");readback.p->Release();readback.p=nullptr;target.p->Release();target.p=nullptr;F::release_text_scratch(scratch.glyphs,memory);F::release_groups(groups,memory);F::release_raster(raster,memory);memory.release(memory.user,geometry.normals);geometry.normals=nullptr;geometry.normal_capacity=0;D::release(device,geometry,allocator,memory);check(heap.active.empty(),"All CPU allocations released");DeleteCriticalSection(&critical);check(DestroyWindow(hwnd)!=0,"Destroy window");check(UnregisterClassA(cls.lpszClassName,cls.hInstance)!=0,"Unregister window");
    std::cout<<"{\"status\":\"PASS\",\"checks\":"<<checks<<",\"vertices\":"<<vertices.size()<<",\"indices\":"<<indices.size()<<",\"atlas_uploads\":"<<counted.uploads<<",\"readback_bytes\":"<<image.size()<<",\"changed_pixel_bytes\":"<<differences<<",\"heap_allocations\":"<<heap.allocations<<",\"heap_releases\":"<<heap.releases<<",\"widget_kinds\":15,\"original_tree_dispatch\":true,\"original_input_dispatch\":true,\"original_floating_overlays\":true,\"original_full_frame\":true,\"real_iconic_sleep_gate\":true,\"win32_window_consumer\":true,\"real_font_and_geometry\":true,\"cold_warm_equal\":true,\"driver\":\"D3D11_WARP\",\"test_layout\":true,\"physical_gpu\":false,\"whole_application\":false}\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
