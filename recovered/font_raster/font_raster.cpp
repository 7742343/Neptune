#include "font_raster.hpp"
#include <cstring>
#include <cstdlib>
#include <limits>
#include <smmintrin.h>
namespace neptune::font {
namespace {
double from_bits(std::uint64_t u){double d;std::memcpy(&d,&u,8);return d;}
std::uint64_t bits(double d){std::uint64_t u;std::memcpy(&u,&d,8);return u;}
std::int32_t signed32(std::uint32_t u){std::int32_t s;std::memcpy(&s,&u,4);return s;}
std::int16_t signed16(std::uint16_t u){std::int16_t s;std::memcpy(&s,&u,2);return s;}
std::uint16_t be16(const Header& h,std::uint32_t o){return static_cast<std::uint16_t>((std::uint32_t(h.data[o])<<8)|h.data[std::uint64_t(o)+1]);}
double absolute(double d){return from_bits(bits(d)&0x7fffffffffffffffULL);}
double floor64(double d){return _mm_cvtsd_f64(_mm_round_pd(_mm_set_sd(d),9));}
double ceil64(double d){return _mm_cvtsd_f64(_mm_round_pd(_mm_set_sd(d),10));}
double min64(double a,double b){return _mm_cvtsd_f64(_mm_min_sd(_mm_set_sd(a),_mm_set_sd(b)));}
std::int32_t cvtt(double d){return _mm_cvttsd_si32(_mm_set_sd(d));}
[[noreturn]] void fail(const RasterMemory& m,const char* text){m.fail_fast(m.user,text);std::abort();}
Point midpoint(const Point& a,const Point& b){return {(a.x+b.x)*0.5,(a.y+b.y)*0.5};}
std::uint16_t append_point(Outline& o,const Point& p,const RasterMemory& m){
    const auto n=o.point_count;if(n>=o.point_capacity)grow_points(o,m);o.points[n]=p;++o.point_count;return n;
}
void append_edge(Outline& o,std::uint16_t first,std::uint16_t last,const RasterMemory& m){
    if(o.edge_count>=o.edge_capacity)grow_edges(o,m);
    o.edges[o.edge_count++]={first,last};
}
void append_curve(Outline& o,std::uint16_t first,std::uint16_t last,std::uint16_t control,const RasterMemory& m){
    if(o.curve_count>=o.curve_capacity)grow_curves(o,m);
    o.curves[o.curve_count++]={first,last,control};
}
}
double adjacent_value(double a,double b){
    auto u=bits(a);const auto v=bits(b);constexpr std::uint64_t exp=0x7ff0000000000000ULL,mant=0xfffffffffffffULL;
    if(u==v)return b;
    if(((u&exp)==exp && (u&mant)) || ((v&exp)==exp && (v&mant)))return a;
    if(a<b){
        if(a>=0.0){++u;if(a==std::numeric_limits<double>::max())return a;}
        else if((u&0x7ffffffffffffffeULL)==0)u=((0ULL-(u&1))&0x7fffffffffffffffULL)+1;
        else --u;
    }else{
        if(a<0.0){++u;if(a==-std::numeric_limits<double>::max())return a;}
        else if(a==0.0)u=0x8000000000000001ULL;
        else --u;
    }
    // The original helper deliberately returns its input for a subnormal result.
    if(!(u&exp) && (u&mant))return a;
    return from_bits(u);
}
void transform_points(std::uint32_t n,Point* p,const Affine& a){
    for(std::uint32_t i=0;i<n;++i){const double x=p[i].x,y=p[i].y;p[i].y=(x*a.xy+y*a.yy)+a.ty;p[i].x=(y*a.yx+x*a.xx)+a.tx;}
}
void clamp_points(std::uint32_t n,Point* p,std::int32_t width,std::int32_t height){
    for(std::uint32_t i=0;i<n;++i){const double x=p[i].x,y=p[i].y;
        if(x<0.0)p[i].x=0.0;
        if(double(width)<=x)p[i].x=adjacent_value(double(width),0.0);
        if(y<0.0)p[i].y=0.0;
        if(double(height)<=y)p[i].y=adjacent_value(double(height),0.0);
    }
}
void coverage_to_alpha(const Surface& s,std::uint8_t* out){
    const auto n=signed32(std::uint32_t(s.width)*std::uint32_t(s.height));double sum=0.0;
    for(std::int32_t i=0;i<n;++i){const auto area=sum+s.data[i].area;sum=sum+s.data[i].step;
        const auto byte=static_cast<std::uint8_t>(cvtt(min64(ceil64(absolute(area)*255.0),255.0)));out[i]=byte>1?byte:0;
    }
}
void rasterize_edge(const Surface& s,const Point& p,const Point& q){
    const double dx=q.x-p.x,dy=q.y-p.y;const int sx=dx<0.0?-1:(dx>0.0?1:0),sy=dy<0.0?-1:(dy>0.0?1:0);
    if(!sy)return;
    const double tx=sx?absolute(1.0/dx):1.0,ty=absolute(1.0/dy);
    std::int32_t x,y,nx=0;double nextx,nexty,rows;
    if(!sx){x=cvtt(floor64(p.x));nextx=100.0;}
    else if(sx>0){const auto f=floor64(p.x);x=cvtt(f);nextx=tx-(p.x-double(x))*tx;nx=cvtt(((ceil64(q.x)-f)-1.0)+0.0);}
    else{const auto c=ceil64(p.x);x=cvtt(c-1.0);nextx=(p.x-double(x))*tx;nx=cvtt(((c-floor64(q.x))-1.0)+0.0);}
    if(sy>0){const auto f=floor64(p.y);y=cvtt(f);rows=ceil64(q.y)-f;nexty=ty-(p.y-double(y))*ty;}
    else{const auto c=ceil64(p.y);y=cvtt(c-1.0);rows=c-floor64(q.y);nexty=(p.y-double(y))*ty;}
    const auto count=cvtt(double(nx)+(rows-1.0));const double halfdx=dx*0.5;double prev=0.0,next=min64(nextx,nexty);
    for(std::int32_t i=0;i<count;++i){
        auto& c=s.data[signed32(std::uint32_t(y)*std::uint32_t(s.width)+std::uint32_t(x))];
        const double delta=(next-prev)*dy;const bool cross_x=nextx<nexty;
        c.area=(1.0-(((next+prev)*halfdx+p.x)-double(x)))*delta+c.area;c.step=delta+c.step;prev=next;
        if(cross_x)x=signed32(std::uint32_t(x)+std::uint32_t(sx));else y=signed32(std::uint32_t(y)+std::uint32_t(sy));
        nextx=nextx+(cross_x?tx:0.0);nexty=nexty+(cross_x?0.0:ty);next=min64(nextx,nexty);
    }
    auto& c=s.data[signed32(std::uint32_t(y)*std::uint32_t(s.width)+std::uint32_t(x))];const double delta=(1.0-prev)*dy;
    c.area=(1.0-(((prev+1.0)*halfdx+p.x)-double(x)))*delta+c.area;c.step=delta+c.step;
}
void rasterize_edges(const Outline& o,const Surface& s){for(std::uint32_t i=0;i<o.edge_count;++i){const auto e=o.edges[i];rasterize_edge(s,o.points[e.first],o.points[e.last]);}}
bool curve_is_flat(const Outline& o,const Curve& c){const auto a=o.points[c.first],b=o.points[c.last],p=o.points[c.control];return absolute((b.y-a.y)*(p.x-a.x)-(p.y-a.y)*(b.x-a.x))<=2.0;}
int initialize_outline(RasterContext& c,Outline& o){std::memset(&o,0,sizeof(o));o.owner=&c;o.points=c.points;o.curves=c.curves;o.edges=c.edges;o.point_capacity=c.point_capacity;o.curve_capacity=c.curve_capacity;o.edge_capacity=c.edge_capacity;return 0;}
void grow_points(Outline& o,const RasterMemory& m){auto& c=*o.owner;c.point_capacity=static_cast<std::uint16_t>(c.point_capacity+0x200);c.points=static_cast<Point*>(m.allocate(m.user,std::size_t(c.point_capacity)*16));if(o.point_count)std::memcpy(c.points,o.points,std::size_t(o.point_count)*16);m.release(m.user,o.points);o.points=c.points;o.point_capacity=c.point_capacity;}
void grow_curves(Outline& o,const RasterMemory& m){auto& c=*o.owner;c.curve_capacity=static_cast<std::uint16_t>(c.curve_capacity+0x2aa);c.curves=static_cast<Curve*>(m.allocate(m.user,std::size_t(c.curve_capacity)*6));if(o.curve_count)std::memcpy(c.curves,o.curves,std::size_t(o.curve_count)*6);m.release(m.user,o.curves);o.curves=c.curves;o.curve_capacity=c.curve_capacity;}
void grow_edges(Outline& o,const RasterMemory& m){auto& c=*o.owner;c.edge_capacity=static_cast<std::uint16_t>(c.edge_capacity+0x400);c.edges=static_cast<Edge*>(m.allocate(m.user,std::size_t(c.edge_capacity)*4));if(o.edge_count)std::memcpy(c.edges,o.edges,std::size_t(o.edge_count)*4);m.release(m.user,o.edges);o.edges=c.edges;o.edge_capacity=c.edge_capacity;}
int read_flags(const Header& h,std::uint32_t& offset,std::uint16_t n,std::uint8_t* flags){
    auto pos=offset;std::uint8_t f=0,repeat=0;
    for(std::uint32_t i=0;i<n;++i){if(!repeat){if(pos+1u>h.byte_size)return -1;f=h.data[pos++];if(f&8){if(pos+1u>h.byte_size)return -1;repeat=h.data[pos++];}}else --repeat;flags[i]=f;}
    offset=pos;return 0;
}
int read_coordinates(const Header& h,std::uint32_t pos,std::uint16_t n,const std::uint8_t* flags,Point* p){
    for(unsigned axis=0;axis<2;++axis){std::uint32_t coordinate=0;const auto shortmask=2u<<axis,samemask=16u<<axis;
        for(std::uint32_t i=0;i<n;++i){const auto f=flags[i];if(f&shortmask){if(pos+1u>h.byte_size)return -1;const auto value=std::uint32_t(h.data[pos++]);coordinate+=(f&samemask)?value:0u-value;}
            else if(!(f&samemask)){if(pos+2u>h.byte_size)return -1;coordinate+=std::uint32_t(std::int32_t(signed16(be16(h,pos))));pos+=2;}
            if(axis)p[i].y=double(signed32(coordinate));else p[i].x=double(signed32(coordinate));
        }
    }
    return 0;
}
int append_contour(const std::uint8_t* flags,std::uint16_t first,std::uint16_t n,Outline& o,const RasterMemory& m){
    if(n<2)return 0;
    if(std::uint32_t(first)>65535u-n)fail(m,"Too many points in a single contour.");
    std::uint16_t index=first,start,remaining=n;
    if(flags[0]&1){start=first;++flags;++index;--remaining;}
    else if(flags[n-1]&1){start=static_cast<std::uint16_t>(first+n-1);--remaining;}
    else{start=append_point(o,midpoint(o.points[first+n-1],o.points[first]),m);}
    std::uint16_t previous=start,control=0;bool pending=false;
    for(std::uint32_t i=0;i<remaining;++i,++index,++flags){
        if(*flags&1){if(pending)append_curve(o,previous,index,control,m);else append_edge(o,previous,index,m);pending=false;previous=index;}
        else{if(pending){const auto mid=append_point(o,midpoint(o.points[index],o.points[control]),m);append_curve(o,previous,mid,control,m);previous=mid;}pending=true;control=index;}
    }
    if(pending)append_curve(o,previous,start,control,m);else append_edge(o,previous,start,m);return 0;
}
int read_simple(RasterContext& c,std::uint32_t pos,std::uint32_t contours,Outline& o,const RasterMemory& m){
    if(!contours)fail(m,"Glyphs with zero or negative contour count are not supported.");
    const auto& h=c.header;const auto first=o.point_count;
    if(pos+(contours+1u)*2u>h.byte_size)return -1;
    const auto last=be16(h,pos+(contours-1u)*2u);if(last==65535)return -1;
    const auto n=static_cast<std::uint16_t>(last+1);if(std::uint32_t(first)>65535u-n)return -1;
    while(std::uint32_t(o.point_capacity)<std::uint32_t(first)+n)grow_points(o,m);
    auto* ends=c.scratch;auto* flags=ends+std::uint64_t(contours)*2;const auto size=std::uint64_t(contours)*2+n;c.scratch+=size;
    for(std::uint32_t i=0;i<contours;++i){const auto end=be16(h,pos);std::memcpy(ends+i*2,&end,2);pos+=2;}
    auto end_at=[&](std::uint32_t i){std::uint16_t value;std::memcpy(&value,ends+i*2,2);return value;};
    for(std::uint32_t i=1;i<contours;++i){if(std::uint32_t(end_at(i))<std::uint32_t(end_at(i-1))+1){c.scratch-=size;return -1;}}
    pos+=std::uint32_t(be16(h,pos))+2u;int status=read_flags(h,pos,n,flags);
    if(status>=0)status=read_coordinates(h,pos,n,flags,o.points+first);
    if(status>=0){o.point_count=static_cast<std::uint16_t>(o.point_count+n);std::uint16_t begin=0;
        for(std::uint32_t i=0;i<contours;++i){const auto end=end_at(i);status=append_contour(flags+begin,static_cast<std::uint16_t>(first+begin),static_cast<std::uint16_t>(end-begin+1),o,m);if(status<0)break;begin=static_cast<std::uint16_t>(end+1);}
    }
    c.scratch-=size;return status<0?-1:0;
}
int read_composite(RasterContext& c,std::uint32_t pos,std::int32_t depth,Outline& o,const RasterMemory& m){
    if(depth>=4)return -1;
    const auto& h=c.header;std::uint8_t flags;
    do{Affine a{};if(pos+4u>h.byte_size)return -1;flags=h.data[pos+1u];const auto glyphpos=pos+2u;pos+=4u;
        if(!(flags&2))return -1;
        if(flags&1){if(pos+4u>h.byte_size)return -1;a.tx=double(signed16(be16(h,pos)));a.ty=double(signed16(be16(h,pos+2u)));pos+=4u;}
        else{if(pos+2u>h.byte_size)return -1;a.tx=double(static_cast<std::int8_t>(h.data[pos]));a.ty=double(static_cast<std::int8_t>(h.data[pos+1u]));pos+=2u;}
        auto f2dot14=[&](std::uint32_t at){return double(float(signed16(be16(h,at)))*0x1p-14f);};
        if(flags&8){if(pos+2u>h.byte_size)return -1;a.xx=a.yy=f2dot14(pos);pos+=2u;}
        else if(flags&0x40){if(pos+4u>h.byte_size)return -1;a.xx=f2dot14(pos);a.yy=f2dot14(pos+2u);pos+=4u;}
        else if(flags&0x80){if(pos+8u>h.byte_size)return -1;a.xx=f2dot14(pos);a.xy=f2dot14(pos+2u);a.yx=f2dot14(pos+4u);a.yy=f2dot14(pos+6u);pos+=8u;}
        else a.xx=a.yy=1.0;
        std::uint32_t offset;if(glyph_offset(h,be16(h,glyphpos),offset)<0)return -1;
        if(offset){const auto before=o.point_count;if(read_glyph(c,offset,depth+1,o,m)<0)return -1;transform_points(std::uint32_t(o.point_count)-before,o.points+before,a);}
    }while(flags&0x20);return 0;
}
int read_glyph(RasterContext& c,std::uint32_t pos,std::int32_t depth,Outline& o,const RasterMemory& m){
    if(pos+10u>c.header.byte_size)return -1;
    const auto n=signed16(be16(c.header,pos));
    if(n>0)return read_simple(c,pos+10u,std::uint32_t(n),o,m);
    if(n<0)return read_composite(c,pos+10u,depth,o,m);
    return 0;
}
int flatten_curve(Curve& curve,Outline& o,const RasterMemory& m){
    Curve stack[24];unsigned depth=0;auto first=curve.first;
    for(;;){while(!curve_is_flat(o,curve) && depth<=19){
            const auto ac=append_point(o,midpoint(o.points[curve.control],o.points[curve.first]),m);
            const auto bc=append_point(o,midpoint(o.points[curve.control],o.points[curve.last]),m);
            const auto mid=append_point(o,midpoint(o.points[ac],o.points[bc]),m);
            stack[depth++]={curve.first,mid,ac};curve={mid,curve.last,bc};first=mid;
        }
        append_edge(o,first,curve.last,m);if(!depth)break;curve=stack[--depth];first=curve.first;
    }return 0;
}
int flatten_curves(Outline& o,const RasterMemory& m){for(std::uint32_t i=0;i<o.curve_count;++i){auto c=o.curves[i];if(flatten_curve(c,o,m)<0)return -1;}return 0;}
int rasterize(RasterContext& c,Outline& o,const Affine& a,const Bitmap& b,const RasterMemory& m){
    const auto n=std::uint32_t(b.width)*std::uint32_t(b.height);
    if(c.coverage_capacity<n){c.coverage_capacity=(n/0x3000u+1u)*0x3000u;m.release(m.user,c.coverage);c.coverage=static_cast<Coverage*>(m.allocate(m.user,std::size_t(c.coverage_capacity)*16));}
    if(n)std::memset(c.coverage,0,std::size_t(n)*16);
    transform_points(o.point_count,o.points,a);clamp_points(o.point_count,o.points,b.width,b.height);
    if(flatten_curves(o,m)<0)return -1;
    Surface s{c.coverage,b.width,b.height};rasterize_edges(o,s);coverage_to_alpha(s,b.data);return 0;
}
int glyph_bitmap(RasterContext& c,const Transform& t,std::uint16_t glyph,const Bitmap& b,const RasterMemory& m){
    std::uint32_t offset;if(glyph_offset(c.header,glyph,offset)<0)return -1;if(!offset)return 0;
    GlyphBox box;if(glyph_box(t,offset,box)<0)return -1;const auto units=double(c.header.units_per_em);
    Affine a{t.width/units,0.0,0.0,t.height, t.translate_x-double(box.left),0.0};
    if(t.flags&1){a.yy=from_bits(bits(a.yy)^0x8000000000000000ULL);a.ty=double(box.bottom)-t.translate_y;}
    else a.ty=t.translate_y-double(box.top);
    a.yy=a.yy/units;
    Outline o;initialize_outline(c,o);if(read_glyph(c,offset,0,o,m)<0)return -1;return rasterize(c,o,a,b,m)<0?-1:0;
}
}
