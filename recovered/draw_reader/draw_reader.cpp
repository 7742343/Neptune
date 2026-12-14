#include "draw_reader.hpp"
#include "../graphics_math/trig.hpp"
#include <cstring>
#include <xmmintrin.h>
namespace neptune::draw {
namespace {
template<class T>T read(const std::uint8_t* p,std::size_t at){T value;std::memcpy(&value,p+at,sizeof(value));return value;}
float minss(float a,float b){return _mm_cvtss_f32(_mm_min_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float maxss(float a,float b){return _mm_cvtss_f32(_mm_max_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sqrtss(float a){return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(a)));}
}
void render_latest(std::array<Frame,3>& frames,RenderContext& context) {
    namespace G=geometry;namespace M=graphics_math;
    std::uint64_t newest=0;Frame* selected=nullptr;unsigned which=0;
    for(unsigned i=0;i<3;++i){
        auto& f=frames[i];
        if((f.lock.fetch_or(1,std::memory_order_seq_cst)&1)==0){
            if(newest<f.sequence){
                if(selected)selected->lock.fetch_and(0,std::memory_order_seq_cst);
                newest=f.sequence;selected=&f;which=i;
            }else f.lock.fetch_and(0,std::memory_order_seq_cst);
        }
    }
    // The original still reads slot 0 when no candidate wins. Do not silently
    // substitute an early-return path for this producer scheduling contract.
    const auto* p=frames[which].data.data();auto& b=context.buffers;
    const auto& memory=context.font.memory;const auto& lines=context.line_textures;
    const auto f=[&](std::size_t at){return read<float>(p,at);};
    const auto u=[&](std::size_t at){return read<std::uint32_t>(p,at);};
    const auto i=[&](std::size_t at){return read<std::int32_t>(p,at);};
    const auto point=[&](std::size_t at){return read<Point>(p,at);};
    const auto flags=[&](){return read<std::uint16_t>(p,2);};
    const auto texture=[&](std::size_t at)->const resource_core::TextureSlot& {return G::require_texture(context.textures,context.failures,u(at));};
    constexpr float uv_scale=1.0f/2048.0f;
    for(;;){
        switch(p[0]){
        case 0:frames[which].lock.fetch_and(0,std::memory_order_seq_cst);return;
        case 1:G::text(b,context.font,context.text_scratch,point(4),u(12),u(16),u(20),f(24),reinterpret_cast<const char16_t*>(p+32),i(28),flags());p+=32+static_cast<std::int64_t>(i(28));break;
        case 2:G::line(b,memory,lines,point(4),point(12),u(20),f(24));p+=28;break;
        case 3:{const Point points[]={point(4),point(12),point(20)};G::triangle_stroke(b,memory,lines,points,u(28),f(32));p+=36;break;}
        case 4:{const Point points[]={point(4),point(12),point(20)};G::triangle_fill(b,memory,points,u(28));p+=32;break;}
        case 5:{const Point points[]={point(4),point(12),point(20),point(28)};G::quad_stroke(b,memory,lines,points,u(36),f(40));p+=44;break;}
        case 6:{const Point points[]={point(4),point(12),point(20),point(28)};G::quad_fill(b,memory,points,u(36));p+=40;break;}
        case 7:G::rectangle_stroke(b,memory,lines,point(4),point(12),u(20),f(24),flags(),f(28));p+=32;break;
        case 8:G::rectangle(b,memory,point(4),point(12),u(20),f(24),flags());p+=28;break;
        case 9:G::circle_stroke(b,memory,lines,point(4),f(12),u(16),i(20),f(24));p+=28;break;
        case 10:G::circle_fill(b,memory,point(4),f(12),u(16),i(20));p+=24;break;
        case 11:G::regular_polygon_stroke(b,memory,lines,point(4),f(12),u(16),i(20),f(24));p+=28;break;
        case 12:G::regular_polygon_fill(b,memory,point(4),f(12),u(16),i(20));p+=24;break;
        case 13:{
            const auto& t=texture(40);const auto color=u(36);
            G::quad(b,memory,point(4),point(12),{f(20)*uv_scale+t.u0,f(24)*uv_scale+t.v0},{f(28)*uv_scale+t.u0,f(32)*uv_scale+t.v0},color,color,color,color);
            p+=44;break;
        }
        case 14:{
            const auto& t=texture(36);float w=static_cast<float>(t.width),h=static_cast<float>(t.height);
            float scale=maxss(f(16),minss(w,f(24)))/w;
            if(scale==1.0f)scale=maxss(f(20),minss(h,f(28)))/h;
            w*=scale;h*=scale;const float rotation=f(4);const auto center=point(8);const auto color=u(32);
            if(rotation==0.0f){
                auto lo=center;if(p[1]==0){lo.x-=w*0.5f;lo.y-=h*0.5f;}
                G::quad(b,memory,lo,{lo.x+w,lo.y+h},{t.u0,t.v0},{t.u1,t.v1},color,color,color,color);
            }else{
                const float hw=w*0.5f,hh=h*0.5f,radius=sqrtss(hh*hh+hw*hw);
                const float diagonal=G::arc_acos(hw/radius),plus=diagonal+rotation,minus=rotation-diagonal;
                const float cx=M::cosine(plus)*radius,cy=M::sine(plus)*radius;
                const float dx=M::cosine(minus)*radius,dy=M::sine(minus)*radius;
                const Point positions[]={{center.x-cx,center.y-cy},{center.x+dx,center.y+dy},{center.x+cx,center.y+cy},{center.x-dx,center.y-dy}};
                const Point uv[]={{t.u0,t.v0},{t.u1,t.v0},{t.u1,t.v1},{t.u0,t.v1}};
                G::arbitrary_quad(b,memory,positions,uv,color);
            }
            p+=40;break;
        }
        case 15:{
            const auto& t=texture(4);const auto color=u(8);const auto lo=point(12);
            G::quad(b,memory,lo,{static_cast<float>(t.width)+lo.x,static_cast<float>(t.height)+lo.y},{t.u0,t.v0},{t.u1,t.v1},color,color,color,color);
            p+=20;break;
        }
        case 16:{
            const auto& t=texture(72);Point positions[4],uv[4];
            for(unsigned k=0;k<4;++k){positions[k]=point(4+k*8);uv[k]={f(36+k*8)*uv_scale+t.u0,f(40+k*8)*uv_scale+t.v0};}
            G::arbitrary_quad(b,memory,positions,uv,u(68));p+=76;break;
        }
        case 17:{
            const auto& t=texture(4);
            G::image_rectangle(b,memory,point(8),point(16),{f(24)*uv_scale+t.u0,f(28)*uv_scale+t.v0},{f(32)*uv_scale+t.u0,f(36)*uv_scale+t.v0},u(40),f(44),flags());
            p+=48;break;
        }
        case 18:{
            const auto points=u(4),indices=u(8);
            G::triangle_edges(b,memory,reinterpret_cast<const Point*>(p+20),reinterpret_cast<const std::uint32_t*>(p+20+static_cast<std::uint64_t>(points)*8),indices,u(12),f(16));
            p+=20+(static_cast<std::uint64_t>(indices)+static_cast<std::uint64_t>(points)*2)*4;break;
        }
        case 19:G::numeric_badge(b,memory,context.textures,context.failures,context.display_scale,point(4),f(12),u(20),u(24),f(16));p+=28;break;
        default:G::drawing_failure(context.failures,G::DrawFailureKind::unknown_command,p[0]);
        }
    }
}
}
