#include "draw_commands.hpp"
#include <cstring>
namespace neptune::draw {
namespace {
bool room(const Writer& w,std::uint64_t n) noexcept {
    return reinterpret_cast<std::uintptr_t>(w.cursor)+n<=reinterpret_cast<std::uintptr_t>(w.end);
}
template<class T> void put(Writer& w,std::size_t offset,const T& value){std::memcpy(w.cursor+offset,&value,sizeof(value));}
void advance(Writer& w,std::uint64_t n){*w.advance+=n;}
void point(Writer& w,std::size_t offset,const Point& p){put(w,offset,p);}
}
void op09(Writer& w,const Point& p,float a,std::uint32_t b,std::uint32_t c,float d) {
    if(!room(w,28))return;
    w.cursor[0]=9;point(w,4,p);put(w,12,a);put(w,16,b);put(w,20,c);put(w,24,d);advance(w,28);
}
void op0a(Writer& w,const Point& p,float a,std::uint32_t b,std::uint32_t c) {
    if(!room(w,24))return;
    w.cursor[0]=10;point(w,4,p);put(w,12,a);put(w,16,b);put(w,20,c);advance(w,24);
}
void op0e(Writer& w,std::uint32_t a,const Point& p,const Point& q,const Point& r,std::uint32_t b,std::uint8_t flag,float c) {
    if(!room(w,40))return;
    w.cursor[0]=14;put(w,36,a);put(w,4,c);point(w,8,p);point(w,16,q);point(w,24,r);put(w,32,b);w.cursor[1]=flag;advance(w,40);
}
void op02(Writer& w,const Point& p,const Point& q,std::uint32_t a,float b) {
    if(a==0 || !room(w,28))return;
    w.cursor[0]=2;point(w,4,p);point(w,12,q);put(w,20,a);put(w,24,b);advance(w,28);
}
void op12(Writer& w,const Point* points,const std::uint32_t* indices,std::uint32_t count,std::uint32_t index_count,std::uint32_t a,float b) {
    const std::uint32_t point_bytes=count*8u,index_bytes=index_count*4u;
    const std::uint64_t total=std::uint64_t(point_bytes)+index_bytes+20u;
    if(!room(w,total))return;
    w.cursor[0]=18;put(w,4,count);put(w,8,index_count);put(w,12,a);put(w,16,b);
    if(point_bytes)std::memcpy(w.cursor+20,points,point_bytes);
    if(index_bytes)std::memcpy(w.cursor+20+point_bytes,indices,index_bytes);
    advance(w,total);
}
void op06(Writer& w,const Point& p,const Point& q,const Point& r,const Point& s,std::uint32_t a) {
    if(!room(w,40))return;
    w.cursor[0]=6;point(w,4,p);point(w,12,q);point(w,20,r);point(w,28,s);put(w,36,a);advance(w,40);
}
void op07(Writer& w,const Point& p,const Point& q,std::uint32_t a,float b,std::uint16_t c,float d) {
    if(!room(w,32))return;
    w.cursor[0]=7;point(w,4,p);point(w,12,q);put(w,20,a);put(w,24,b);put(w,2,c);put(w,28,d);advance(w,32);
}
void op08(Writer& w,const Point& p,const Point& q,std::uint32_t a,float b,std::uint16_t c) {
    if(!room(w,28))return;
    w.cursor[0]=8;point(w,4,p);point(w,12,q);put(w,20,a);put(w,24,b);put(w,2,c);advance(w,28);
}
void op13(Writer& w,const Point& p,float a,std::uint32_t b,std::uint32_t c,float d) {
    if(!room(w,28))return;
    w.cursor[0]=19;point(w,4,p);put(w,12,a);put(w,16,d);put(w,20,b);put(w,24,c);advance(w,28);
}
void text(Writer& w,const Point& p,std::uint32_t a,std::uint32_t b,std::uint32_t c,float d,std::uint16_t flags,const char16_t* text) {
    // Original reserves space for 128 code units even when input is shorter.
    if(!room(w,0x120))return;
    w.cursor[0]=1;point(w,4,p);put(w,12,a);put(w,16,b);put(w,20,c);put(w,24,d);put(w,2,flags);
    std::size_t length=0;while(text[length])++length;
    if(length>127)length=127;
    if(length)std::memcpy(w.cursor+32,text,length*2);
    const char16_t zero=0;put(w,32+length*2,zero);
    const auto bytes=static_cast<std::uint32_t>(length*2+2);put(w,28,bytes);advance(w,32+bytes);
}
void op04(Writer& w,const Point& p,const Point& q,const Point& r,std::uint32_t a) {
    if(!room(w,32))return;
    w.cursor[0]=4;point(w,4,p);point(w,12,q);point(w,20,r);put(w,28,a);advance(w,32);
}
void acquire(Frames& state) noexcept {
    std::uint64_t oldest=UINT64_MAX;Frame* selected=nullptr;unsigned index=0;
    for(unsigned i=0;i<3;++i) {
        auto& f=state.frames[i];
        if((f.lock.fetch_or(1,std::memory_order_seq_cst)&1)==0) {
            if(f.sequence<oldest) {
                if(selected)selected->lock.store(0,std::memory_order_seq_cst);
                oldest=f.sequence;selected=&f;index=i;
            } else f.lock.store(0,std::memory_order_seq_cst);
        }
    }
    state.active=&state.frames[index];
    state.writer.cursor=state.active->data.data();
    state.writer.end=state.writer.cursor+state.active->data.size();
    state.writer.advance=&state.writer.cursor;
}
void set_enabled(Frames& s,std::uint8_t v) noexcept {s.enabled=v;}
void submit(Frames& s) noexcept {
    if(s.enabled)s.writer.cursor[0]=0;else s.active->data[0]=0;
    ++s.sequence;s.active->sequence=s.sequence;
    s.active->lock.store(0,std::memory_order_seq_cst);
}
} // namespace neptune::draw
