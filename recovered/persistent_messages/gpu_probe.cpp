// Real D3D11 consumer of the recovered original modal renderer.
// Messages/input here are component-test data, not a replacement application.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "message_ui.hpp"
#include "message_labels.hpp"
#include "../text_format/text_format.hpp"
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
namespace M=neptune::messages;namespace UI=neptune::ui;namespace D=neptune::graphics;namespace G=neptune::geometry;namespace F=neptune::font;namespace R=neptune::resource_core;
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

struct MessageEnvironment {
    Heap* heap;CRITICAL_SECTION critical;unsigned depth=0;LARGE_INTEGER frequency;
    explicit MessageEnvironment(Heap& h):heap(&h){InitializeCriticalSection(&critical);check(QueryPerformanceFrequency(&frequency)!=0,"QPC frequency");}
    ~MessageEnvironment(){DeleteCriticalSection(&critical);}
    static void* allocate(void* p,std::size_t n){return Heap::allocate(static_cast<MessageEnvironment*>(p)->heap,n);}
    static void release(void* p,void* q){Heap::release(static_cast<MessageEnvironment*>(p)->heap,q);}
    static std::int64_t clock(void* p){auto& e=*static_cast<MessageEnvironment*>(p);LARGE_INTEGER now;check(QueryPerformanceCounter(&now)!=0,"QPC");return now.QuadPart*10000/(e.frequency.QuadPart/1000);}
    static void enter(void* p){auto& e=*static_cast<MessageEnvironment*>(p);EnterCriticalSection(&e.critical);++e.depth;}
    static void leave(void* p){auto& e=*static_cast<MessageEnvironment*>(p);--e.depth;LeaveCriticalSection(&e.critical);}
    M::Api api(){return {this,allocate,release,clock,enter,leave};}
};
MessageEnvironment* callback_environment=nullptr;unsigned accepted=0,cancelled=0;
void accept(){check(callback_environment->depth==0,"Accept outside lock");++accepted;}
void cancel(){check(callback_environment->depth==0,"Cancel outside lock");++cancelled;}
UI::Drawing actual_drawing;std::vector<std::pair<G::Point,G::Point>> buttons;
void trace_rectangle(void* user,const G::Point* lo,const G::Point* hi,std::uint32_t color,float radius,std::uint16_t flags){if(flags==0xf0)buttons.emplace_back(*lo,*hi);actual_drawing.rectangle(user,lo,hi,color,radius,flags);}

}
int main(int argc,char** argv){try{
    check(argc==4,"Usage: message_gpu_probe font.ttf shader_directory output.ppm");const auto font=read(argv[1]);check(font.size()==9268740,"Original font size");
    WNDCLASSEXA cls{};cls.cbSize=sizeof(cls);cls.lpfnWndProc=window_proc;cls.hInstance=GetModuleHandleA(nullptr);cls.lpszClassName="NeptuneMessageComponentProbe";check(RegisterClassExA(&cls)!=0,"Register window");
    const auto hwnd=CreateWindowExA(0,cls.lpszClassName,"Original modal renderer - component test",WS_POPUP,0,0,720,520,nullptr,nullptr,cls.hInstance,nullptr);check(hwnd!=nullptr,"Hidden test window");
    Heap heap;const auto memory=heap.api();Policy policy;R::BitmapAtlasAllocator allocator(policy);D::State device{};D::AtlasView atlas(device,allocator);CountAtlas counted(atlas);
    Com<ID3DBlob> vs,ps;compile(std::string(argv[2])+"\\ui_vertex.hlsl","vs_4_0",&vs.p);compile(std::string(argv[2])+"\\ui_pixel.hlsl","ps_4_0",&ps.p);
    const D::ShaderCode shaders{{static_cast<const std::uint8_t*>(vs.p->GetBufferPointer()),vs.p->GetBufferSize()},{static_cast<const std::uint8_t*>(ps.p->GetBufferPointer()),ps.p->GetBufferSize()}};
    F::RasterContext* raster=nullptr;check(F::create_raster(raster,font.data(),static_cast<std::uint32_t>(font.size()),memory)==0,"Font initialization");F::FontGroup* groups=nullptr;F::create_groups(groups,memory);std::uint32_t staging[1024]{};F::FontCache cache{groups,raster,staging,memory,&counted};
    G::Point path[1440]{};G::Buffers geometry{};geometry.path=path;G::LineTextures lines{};D::ArcTables arcs{};auto api=D::windows_system();api.create_device=create_device;check(D::initialize(device,hwnd,{0,0,720,520},shaders,api,geometry,memory,lines,staging,atlas,arcs),"Device initialization");check(device.used_warp==1 && device_requests==2,"Original WARP fallback");
    G::TextScratch scratch{};scratch.now=10000000;scratch.clock_divisor=10000;UI::GeometryBinding binding{&geometry,&cache,&scratch,&lines};auto drawing=UI::geometry_drawing(binding);actual_drawing=drawing;drawing.rectangle=trace_rectangle;
    UI::Theme theme{{0xffb1d8c2,0xff252220,0xffeeeeee,0xffdbefe2,0xffa1aaa4,0xff67706a},18,16,10000000,10000,25,0,{0,0,720,520}};

    MessageEnvironment message_environment(heap);callback_environment=&message_environment;const auto message_api=message_environment.api();M::State state;
    UI::frame::Settings settings{};settings.target_mouse={-500,-500};settings.scale={1,1};
    const auto system=UI::frame::windows_system(hwnd);UI::interaction::Keys keys{};keys.async_state=[](void*,std::int32_t)->std::int16_t{return 0;};
    M::Binding message_binding{&state,message_api};M::post_device(&message_binding,0,u"\u4e32\u53e3\u8bbe\u5907\u63d0\u793a\nOriginal local message consumer");
    auto* previous=state.head;M::confirm(state,message_api,2,accept,cancel,0,u"\u672c\u5730\u786e\u8ba4\u5012\u8ba1\u65f6\nNo login or server request",nullptr);
    check(state.head&&state.head->next==previous&&state.active,"Original LIFO enqueue");
    auto generate=[&](){geometry.vertex_cursor=geometry.vertex_base;geometry.index_cursor=geometry.index_base;buttons.clear();M::render(state,message_api,settings,system,keys,theme,drawing,0,1);const auto count=geometry.vertex_cursor-geometry.vertex_base;if(state.head)check(count>0,"Real message vertices");for(auto* p=geometry.index_base;p<geometry.index_cursor;++p)check(*p<static_cast<std::uint32_t>(count),"Index range");};
    Com<ID3D11Texture2D> target,readback;hr(device.swap_chain->GetBuffer(0,__uuidof(ID3D11Texture2D),reinterpret_cast<void**>(&target.p)),"Backbuffer");D3D11_TEXTURE2D_DESC desc{};target.p->GetDesc(&desc);desc.BindFlags=0;desc.Usage=D3D11_USAGE_STAGING;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;desc.MiscFlags=0;hr(device.device->CreateTexture2D(&desc,nullptr,&readback.p),"Readback texture");
    auto draw=[&](){D::submit(device,geometry,{true,true,false});device.context->CopyResource(readback.p,target.p);D3D11_MAPPED_SUBRESOURCE mapped{};hr(device.context->Map(readback.p,0,D3D11_MAP_READ,0,&mapped),"Readback pixels");std::vector<std::uint8_t> pixels(720*520*4);for(unsigned y=0;y<520;++y)std::memcpy(pixels.data()+y*720*4,static_cast<const std::uint8_t*>(mapped.pData)+y*mapped.RowPitch,720*4);device.context->Unmap(readback.p,0);return pixels;};
    generate();check(buttons.size()==2,"Two original confirmation controls");const auto waiting=draw();const auto vertex_count=geometry.vertex_cursor-geometry.vertex_base;Sleep(2100);generate();const auto ready=draw();check(waiting!=ready,"Real countdown changes pixels");
    auto click=[&](std::size_t index){check(index<buttons.size(),"Button geometry");const auto box=buttons[index];settings.target_mouse={static_cast<std::int32_t>((box.first.x+box.second.x)*0.5f),static_cast<std::int32_t>((box.first.y+box.second.y)*0.5f)};for(auto& sample:keys.samples)sample[0]=0;generate();for(auto& sample:keys.samples)sample[0]=4;generate();for(auto& sample:keys.samples)sample[0]=0;};
    click(0);check(accepted==1&&cancelled==0&&state.head==previous,"Confirm callback and underlying message retained");generate();const auto notice=draw();check(notice!=ready,"Next message reaches pixels");check(buttons.size()==1,"Ordinary message confirmation");click(0);check(!state.head&&state.active,"Active flag clears on next original frame only");generate();check(!state.active,"Empty frame releases input block");
    M::confirm(state,message_api,2,accept,cancel,1,u"Retry or cancel test",nullptr);settings.target_mouse={-500,-500};generate();click(1);check(cancelled==1&&accepted==1&&!state.head,"Cancel path callback outside lock");generate();check(!state.active,"Cancelled queue clears on next frame");
    std::size_t differences=0;for(std::size_t i=0;i<waiting.size();++i)if(waiting[i]!=ready[i])++differences;check(differences>10,"Nontrivial countdown pixels");
    std::ofstream ppm(argv[3],std::ios::binary);check(bool(ppm),"Image output");ppm<<"P6\n720 520\n255\n";for(std::size_t i=0;i<ready.size();i+=4)ppm.write(reinterpret_cast<const char*>(ready.data()+i),3);ppm.close();
    hr(device.swap_chain->Present(0,0),"Present");readback.p->Release();readback.p=nullptr;target.p->Release();target.p=nullptr;F::release_text_scratch(scratch.glyphs,memory);F::release_groups(groups,memory);F::release_raster(raster,memory);memory.release(memory.user,geometry.normals);geometry.normals=nullptr;geometry.normal_capacity=0;D::release(device,geometry,allocator,memory);check(heap.active.empty(),"All CPU allocations released");check(DestroyWindow(hwnd)!=0,"Destroy window");check(UnregisterClassA(cls.lpszClassName,cls.hInstance)!=0,"Unregister window");
    std::cout<<"{\"status\":\"PASS\",\"checks\":"<<checks<<",\"vertices\":"<<vertex_count<<",\"atlas_uploads\":"<<counted.uploads<<",\"readback_bytes\":"<<ready.size()<<",\"changed_pixel_bytes\":"<<differences<<",\"heap_allocations\":"<<heap.allocations<<",\"heap_releases\":"<<heap.releases<<",\"accepted\":"<<accepted<<",\"cancelled\":"<<cancelled<<",\"lifo_and_active_state\":true,\"callbacks_outside_lock\":true,\"real_font_and_geometry\":true,\"driver\":\"D3D11_WARP\",\"test_message_inputs\":true,\"physical_gpu\":false,\"whole_application\":false}\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
