#include "render_window.hpp"
#include "../local_validation/local_validation.hpp"
#include "../text_format/text_format.hpp"
#include <cstring>
#include <immintrin.h>
#include <string>
namespace neptune::render_window {
namespace {
std::int32_t difference(LONG a,LONG b){const auto bits=static_cast<std::uint32_t>(a)-static_cast<std::uint32_t>(b);std::int32_t value;std::memcpy(&value,&bits,4);return value;}
float ratio(std::int32_t width,std::int32_t height,std::uint16_t custom_width,std::uint16_t custom_height){
 const auto x=_mm_cvtsi32_ss(_mm_setzero_ps(),width),y=_mm_cvtsi32_ss(_mm_setzero_ps(),height);
 const auto w=_mm_cvtsi32_ss(_mm_setzero_ps(),static_cast<std::int16_t>(custom_width)),h=_mm_cvtsi32_ss(_mm_setzero_ps(),static_cast<std::int16_t>(custom_height));
 return _mm_cvtss_f32(_mm_mul_ss(_mm_div_ss(y,h),_mm_div_ss(w,x)));
}
}
System windows_system()noexcept{return {DestroyWindow,PeekMessageA,TranslateMessage,DispatchMessageA,LoadIconA,RegisterClassExA,GetLastError,CreateWindowExA,SetLayeredWindowAttributes,DwmExtendFrameIntoClientArea};}
void close(Window& s,const System& api,const Failure& failure){
 if(s.handle){
  if(!api.destroy(s.handle))failure.fail(failure.user,2,0);
  MSG message;while(api.peek(&message,nullptr,0,0,PM_REMOVE)){api.translate(&message);api.dispatch(&message);}
  s.handle=nullptr;
 }
}
void register_class(const Window& s,const System& api,const Failure& failure){
 WNDCLASSEXA info{};info.cbSize=sizeof(info);info.style=3;info.lpfnWndProc=s.procedure;info.hInstance=s.instance;info.hIcon=api.load_icon(s.instance,MAKEINTRESOURCEA(101));info.lpszClassName="Neptune";
 if(!api.register_class(&info)&&api.last_error()!=ERROR_CLASS_ALREADY_EXISTS)failure.fail(failure.user,3,0);
}
void create(Window& w,const RECT& rectangle,render_options::State& s,const System& api,const Failure& failure,bool startup){
 const auto width=difference(rectangle.right,rectangle.left),height=difference(rectangle.bottom,rectangle.top);
 const DWORD extended=startup?8u:s.transparent?0x800a8u:s.topmost?0x88u:0;
 w.handle=api.create(extended,"Neptune","Neptune",0x90000000u,rectangle.left,rectangle.top,width,height,nullptr,nullptr,w.instance,nullptr);
 if(!w.handle)failure.fail(failure.user,7,0);
 if(!startup){
 s.edit_custom_resolution=s.custom_resolution;
 if(!std::memcmp(s.resolution.data(),u"0000x0000",20)||!local_validation::parse_resolution(s.resolution.data(),&s.custom_width,&s.custom_height)){
  const std::uint64_t values[]{static_cast<std::uint32_t>(width),static_cast<std::uint32_t>(height)};text::format(s.resolution.data(),u"%dx%d",values);
 }
 if(s.custom_resolution){local_validation::parse_resolution(s.resolution.data(),&s.custom_width,&s.custom_height);s.aspect_scale=ratio(width,height,s.custom_width,s.custom_height);}else s.aspect_scale=1.0f;
 std::memcpy(s.edit_resolution.data(),s.resolution.data(),(std::char_traits<char16_t>::length(s.resolution.data())+1)*2);
 if(s.transparent){api.layered(w.handle,0,255,2);const MARGINS margins{-1,-1,-1,-1};api.extend(w.handle,&margins);}
 s.edit_transparent=s.transparent;s.edit_topmost=s.topmost;
 }
 s.edit_draw_fps=s.draw_fps;
 if(s.fps_limit<static_cast<std::int16_t>(s.maximum_frequency))s.fps_limit=static_cast<std::int16_t>(s.maximum_frequency);
 s.edit_fps_limit=s.fps_limit;s.edit_super_optimization=s.super_optimization!=0;s.edit_multi_processor=s.multi_processor;
}
}
