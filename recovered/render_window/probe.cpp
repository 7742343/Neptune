#include "render_window.hpp"
#include <cstring>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
namespace W=neptune::render_window;namespace O=neptune::render_options;
namespace {
struct Blob {std::uint8_t options[104],monitor[32],optimization[16];};static_assert(sizeof(Blob)==152);
template<class T>T get(const void* base,std::size_t offset){T v;std::memcpy(&v,static_cast<const char*>(base)+offset,sizeof(v));return v;}
std::string hex(const void* p,std::size_t n){std::ostringstream s;s<<std::hex<<std::setfill('0');for(std::size_t i=0;i<n;++i)s<<std::setw(2)<<unsigned(static_cast<const unsigned char*>(p)[i]);return s.str();}
void transfer(Blob& b,O::State& s,bool read){auto field=[&](void* base,std::size_t offset,auto& value){if(read)std::memcpy(&value,static_cast<char*>(base)+offset,sizeof(value));else std::memcpy(static_cast<char*>(base)+offset,&value,sizeof(value));};
 field(b.options,6,s.edit_custom_resolution);field(b.options,7,s.custom_resolution);field(b.options,8,s.edit_resolution);field(b.options,30,s.resolution);field(b.options,52,s.custom_width);field(b.options,54,s.custom_height);field(b.options,56,s.aspect_scale);
 field(b.options,60,s.topmost);field(b.options,61,s.edit_topmost);field(b.options,62,s.transparent);field(b.options,63,s.edit_transparent);field(b.options,64,s.draw_fps);field(b.options,65,s.edit_draw_fps);field(b.options,66,s.fps_limit);field(b.options,68,s.edit_fps_limit);field(b.options,70,s.multi_processor);field(b.options,71,s.edit_multi_processor);
 field(b.monitor,8,s.monitor);field(b.monitor,10,s.edit_monitor);field(b.monitor,28,s.maximum_frequency);field(b.optimization,0,s.super_optimization);field(b.optimization,8,s.edit_super_optimization);
}
struct Fault{std::uint8_t code;};
struct Context {
 bool create_ok=true,destroy_ok=true;unsigned atom=1,error=0,messages=0,next=0;std::vector<std::string> events;static Context* active;
 static void fail(void*,std::uint8_t code,std::uint32_t detail){active->events.push_back("fail:"+std::to_string(code)+":"+std::to_string(detail));throw Fault{code};}
 static BOOL WINAPI destroy(HWND h){if(h!=reinterpret_cast<HWND>(0x5566))throw std::runtime_error("destroy handle");active->events.push_back("destroy");return active->destroy_ok;}
 static BOOL WINAPI peek(LPMSG m,HWND h,UINT a,UINT b,UINT flags){if(h||a||b||flags!=PM_REMOVE)throw std::runtime_error("peek signature");if(active->next==active->messages){active->events.push_back("peek:none");return FALSE;}constexpr UINT values[]{0x100,0x12,0x201};*m={};m->message=values[active->next++%3];active->events.push_back("peek:"+std::to_string(m->message));return TRUE;}
 static BOOL WINAPI translate(const MSG* m){active->events.push_back("translate:"+std::to_string(m->message));return TRUE;}
 static LRESULT WINAPI dispatch(const MSG* m){active->events.push_back("dispatch:"+std::to_string(m->message));return 0;}
 static HICON WINAPI icon(HINSTANCE i,LPCSTR name){if(i!=reinterpret_cast<HINSTANCE>(0x3344)||reinterpret_cast<std::uintptr_t>(name)!=101)throw std::runtime_error("icon signature");active->events.push_back("icon:101");return reinterpret_cast<HICON>(0x8899);}
 static ATOM WINAPI register_class(const WNDCLASSEXA* c){
  if(c->cbSize!=80||c->style!=3||c->lpfnWndProc!=reinterpret_cast<WNDPROC>(0x7777)||c->cbClsExtra||c->cbWndExtra||c->hInstance!=reinterpret_cast<HINSTANCE>(0x3344)||c->hIcon!=reinterpret_cast<HICON>(0x8899)||c->hCursor||c->hbrBackground||c->lpszMenuName||c->hIconSm||std::strcmp(c->lpszClassName,"Neptune"))throw std::runtime_error("class fields");
  active->events.push_back("register:80:3:Neptune");return static_cast<ATOM>(active->atom);
 }
 static DWORD WINAPI error_code(){active->events.push_back("error:"+std::to_string(active->error));return active->error;}
 static HWND WINAPI create(DWORD ex,LPCSTR name,LPCSTR title,DWORD style,int x,int y,int width,int height,HWND parent,HMENU menu,HINSTANCE instance,LPVOID parameter){
  if(std::strcmp(name,"Neptune")||std::strcmp(title,"Neptune")||style!=0x90000000u||parent||menu||instance!=reinterpret_cast<HINSTANCE>(0x3344)||parameter)throw std::runtime_error("create signature");
  active->events.push_back("create:"+std::to_string(ex)+":"+std::to_string(x)+":"+std::to_string(y)+":"+std::to_string(width)+":"+std::to_string(height));return active->create_ok?reinterpret_cast<HWND>(0x5566):nullptr;
 }
 static BOOL WINAPI layered(HWND h,COLORREF color,BYTE alpha,DWORD flags){if(h!=reinterpret_cast<HWND>(0x5566))throw std::runtime_error("layered handle");active->events.push_back("layered:"+std::to_string(color)+":"+std::to_string(alpha)+":"+std::to_string(flags));return FALSE;}
 static HRESULT WINAPI extend(HWND h,const MARGINS* m){if(h!=reinterpret_cast<HWND>(0x5566))throw std::runtime_error("dwm handle");active->events.push_back("extend:"+std::to_string(m->cxLeftWidth)+":"+std::to_string(m->cxRightWidth)+":"+std::to_string(m->cyTopHeight)+":"+std::to_string(m->cyBottomHeight));return E_FAIL;}
 static W::System api(){return {destroy,peek,translate,dispatch,icon,register_class,error_code,create,layered,extend};}
};
Context* Context::active=nullptr;
int output(Context& c,W::Window& w,unsigned error,const Blob* blob,char* out,std::size_t capacity){std::ostringstream s;s<<"{\"handle\":"<<reinterpret_cast<std::uintptr_t>(w.handle)<<",\"error\":"<<error;if(blob)s<<",\"bytes\":\""<<hex(blob,sizeof(*blob))<<'"';s<<",\"events\":[";for(std::size_t i=0;i<c.events.size();++i){if(i)s<<',';s<<'"'<<c.events[i]<<'"';}s<<"]}";const auto v=s.str();if(v.size()+1>capacity)return 2;std::memcpy(out,v.c_str(),v.size()+1);return 0;}
}
extern "C" __declspec(dllexport) int window_create_probe(const void* input,std::size_t n,char* out,std::size_t capacity){try{
 if(n!=172)return 1;Blob b;std::memcpy(&b,input,152);O::State s;transfer(b,s,true);Context c;Context::active=&c;c.create_ok=get<std::uint32_t>(input,168)!=0;
 const auto width=get<std::int32_t>(input,152),height=get<std::int32_t>(input,156),x=get<std::int32_t>(input,160),y=get<std::int32_t>(input,164);
 const RECT rectangle{x,y,static_cast<LONG>(static_cast<std::uint32_t>(x)+static_cast<std::uint32_t>(width)),static_cast<LONG>(static_cast<std::uint32_t>(y)+static_cast<std::uint32_t>(height))};
 W::Window w{reinterpret_cast<HWND>(0x5566),reinterpret_cast<HINSTANCE>(0x3344),reinterpret_cast<WNDPROC>(0x7777)};unsigned error=0;
 try{W::create(w,rectangle,s,Context::api(),{nullptr,Context::fail});}catch(const Fault& e){error=e.code;}
 transfer(b,s,false);return output(c,w,error,&b,out,capacity);
}catch(...){return 3;}}
extern "C" __declspec(dllexport) int window_management_probe(std::uint32_t mode,std::uint32_t a,std::uint32_t b,std::uint32_t count,char* out,std::size_t capacity){try{
 Context c;Context::active=&c;W::Window w{reinterpret_cast<HWND>(0x5566),reinterpret_cast<HINSTANCE>(0x3344),reinterpret_cast<WNDPROC>(0x7777)};unsigned error=0;
 try{if(mode==0){c.atom=a;c.error=b;W::register_class(w,Context::api(),{nullptr,Context::fail});}else{w.handle=a?w.handle:nullptr;c.destroy_ok=b!=0;c.messages=count;W::close(w,Context::api(),{nullptr,Context::fail});}}catch(const Fault& e){error=e.code;}
 return output(c,w,error,nullptr,out,capacity);
}catch(...){return 3;}}
