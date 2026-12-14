#include "circles.hpp"
#include "../graphics_math/trig.hpp"
namespace neptune::geometry {
namespace {float end_angle(std::int32_t count){const auto n=static_cast<float>(count);return ((n-1.0f)*6.2831854820251465f)/n;}}
void path_arc_angles(Buffers& b,const Point& center,float radius,float start,float end,std::int32_t segments){
    // Original COMISS(0,radius)/JB: unordered radius also takes the arc branch.
    if(radius<=0.0f){path_append(b,center);return;}
    if(b.path_count+static_cast<std::uint32_t>(segments)+1>1440 || segments<0)return;
    const auto steps=static_cast<float>(segments);const float span=end-start;
    for(std::int32_t n=0;n<=segments;++n){
        const float angle=(static_cast<float>(n)/steps)*span+start;
        const float x=graphics_math::cosine(angle),y=graphics_math::sine(angle);
        b.path[b.path_count]={x*radius+center.x,y*radius+center.y};++b.path_count;
    }
}
void circle_stroke(Buffers& b,const font::RasterMemory& m,const LineTextures& t,const Point& center,float radius,std::uint32_t color,std::int32_t segments,float thickness){
    if(!(radius>0.0f)||radius>32768.0f)return;
    if(segments<1){path_arc(b,center,radius-0.5f,0,1440,0);--b.path_count;}
    else{const auto count=segments>512?512:segments<3?3:segments;path_arc_angles(b,center,radius-0.5f,0.0f,end_angle(count),count-1);}
    path_stroke(b,m,t,color,1,thickness);
}
void circle_fill(Buffers& b,const font::RasterMemory& m,const Point& center,float radius,std::uint32_t color,std::int32_t segments){
    if(!(radius>0.0f)||radius>32768.0f)return;
    if(segments<1){path_arc(b,center,radius-0.5f,0,1440,0);--b.path_count;}
    else{const auto count=segments>1440?1440:segments<3?3:segments;path_arc_angles(b,center,radius,0.0f,end_angle(count),count-1);}
    path_fill(b,m,color);
}
void regular_polygon_stroke(Buffers& b,const font::RasterMemory& m,const LineTextures& t,const Point& center,float radius,std::uint32_t color,std::int32_t sides,float thickness){
    if(sides>2){path_arc_angles(b,center,radius-0.5f,0.0f,end_angle(sides),sides-1);path_stroke(b,m,t,color,1,thickness);}
}
void regular_polygon_fill(Buffers& b,const font::RasterMemory& m,const Point& center,float radius,std::uint32_t color,std::int32_t sides){
    if(sides>2){path_arc_angles(b,center,radius,0.0f,end_angle(sides),sides-1);path_fill(b,m,color);}
}
}
