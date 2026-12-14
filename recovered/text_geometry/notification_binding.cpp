#include "notification_binding.hpp"
namespace neptune::geometry {
namespace {
float measure(void* p,float size,const char16_t* value,std::int64_t count,bool lookup){auto& b=*static_cast<NotificationBinding*>(p);return font::measure_text(*b.cache,size,value,static_cast<std::uint64_t>(count),nullptr,lookup);}
void rect(void* p,const Point& lo,const Point& hi,std::uint32_t color,float radius,std::uint16_t flags){auto& b=*static_cast<NotificationBinding*>(p);rectangle(*b.buffers,b.cache->memory,lo,hi,color,radius,flags);}
void draw_text(void* p,const Point& at,std::uint32_t fg,std::uint32_t border,std::uint32_t bg,float size,const char16_t* value,std::uint32_t bytes,std::uint16_t flags){auto& b=*static_cast<NotificationBinding*>(p);text(*b.buffers,*b.cache,*b.scratch,at,fg,border,bg,size,value,static_cast<std::int32_t>(bytes),flags);}
}
notifications::RenderApi notification_renderer(NotificationBinding& b){return {&b,measure,rect,draw_text};}
}
