#include "notifications.hpp"
#include "../draw_commands/formatted_text.hpp"
#include <algorithm>
#include <array>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
using neptune::draw::Point;
namespace N=neptune::notifications;
template<class T,class U> T bitcast(U v){static_assert(sizeof(T)==sizeof(U));T r;std::memcpy(&r,&v,sizeof(r));return r;}
static std::string hex(const void* p,std::size_t n) {
    std::ostringstream s;const auto* b=static_cast<const unsigned char*>(p);
    for(std::size_t i=0;i<n;++i)s<<std::hex<<std::setfill('0')<<std::setw(2)<<static_cast<unsigned>(b[i]);
    return s.str();
}
struct Test {
    N::State* state;std::vector<std::string> events;std::vector<char16_t*> memory;float measured;unsigned sleeps=0;
    ~Test(){for(auto p:memory)delete[] p;}
    unsigned slot(const char16_t* p)const{for(unsigned i=0;i<20;++i)if(state->entries[i].text==p)return i;return 99;}
    char16_t* alloc(){auto* p=new char16_t[1024];std::memset(p,0xa5,2048);memory.push_back(p);return p;}
};
static char16_t* allocate(void* v,std::size_t n){auto& t=*static_cast<Test*>(v);t.events.push_back("a:"+std::to_string(n));return t.alloc();}
static void release(void* v,char16_t* p){auto& t=*static_cast<Test*>(v);t.events.push_back("f:"+std::to_string(t.slot(p)));auto i=std::find(t.memory.begin(),t.memory.end(),p);if(i!=t.memory.end())t.memory.erase(i);delete[] p;}
static void sleep(void* v,std::uint32_t n){auto& t=*static_cast<Test*>(v);t.events.push_back("s:"+std::to_string(n));if(++t.sleeps==2)t.state->lock.store(0);}
static float measure(void* v,float size,const char16_t* p,std::int64_t n,bool flag){auto& t=*static_cast<Test*>(v);t.events.push_back("m:"+std::to_string(bitcast<std::uint32_t>(size))+","+std::to_string(t.slot(p))+","+std::to_string(n)+","+std::to_string(flag));return t.measured;}
static void rect(void* v,const Point& a,const Point& b,std::uint32_t color,float radius,std::uint16_t flags){auto& t=*static_cast<Test*>(v);t.events.push_back("r:"+hex(&a,8)+","+hex(&b,8)+","+std::to_string(color)+","+std::to_string(bitcast<std::uint32_t>(radius))+","+std::to_string(flags));}
static void drawtext(void* v,const Point& p,std::uint32_t a,std::uint32_t b,std::uint32_t c,float size,const char16_t* text,std::uint32_t bytes,std::uint16_t flags){auto& t=*static_cast<Test*>(v);t.events.push_back("t:"+hex(&p,8)+","+std::to_string(a)+","+std::to_string(b)+","+std::to_string(c)+","+std::to_string(bitcast<std::uint32_t>(size))+","+std::to_string(t.slot(text))+","+std::to_string(bytes)+","+std::to_string(flags));}
int main(){
    std::string line;
    while(std::getline(std::cin,line)) {
        std::istringstream in(line);std::string id;unsigned mode,next,pending,mask,pmask,count,row,index,seed;std::uint64_t lock,now;std::uint32_t right,font,spacing,fg,bg,width;
        in>>id>>mode>>next>>lock>>now>>pending>>mask>>pmask>>count>>row>>index>>seed>>right>>font>>spacing>>fg>>bg>>width;
        N::State s;s.next=next;s.lock.store(lock);s.now=now;s.pending=static_cast<std::uint8_t>(pending);
        Test t{&s,{}, {},bitcast<float>(width),0};
        const N::MemoryApi api{&t,allocate,release,sleep};
        const N::RenderApi renderer{&t,measure,rect,drawtext};
        const N::Style style{bitcast<float>(right),bitcast<float>(font),bitcast<float>(spacing),fg,bg};
        const std::int64_t ages[]={-10000,0,9999,10000,50000000,99999999,0x5f6080f,0x5f60810,0x5f60811,100000001};
        for(unsigned i=0;i<20;++i){auto& e=s.entries[i];e.bytes=0x12340000+i;e.pending=static_cast<std::uint8_t>((pmask>>i)&1);e.padding[0]=0x91;e.padding[1]=0x92;e.padding[2]=0x93;e.time=now-static_cast<std::uint64_t>(ages[(i+seed)%10]);
            if(mask&(1u<<i)){e.text=t.alloc();e.text[0]=u'm';e.text[1]=static_cast<char16_t>(u'0'+i/10);e.text[2]=static_cast<char16_t>(u'0'+i%10);e.text[3]=0;e.bytes=8;++s.allocated;}}
        if(mode==0 || mode==3){
            for(unsigned j=0;j<count;++j){s.now=now+j*10000u;s.pending=static_cast<std::uint8_t>((pending+j)%3);
                const std::uint64_t args[]={static_cast<std::uint64_t>(j+seed),reinterpret_cast<std::uintptr_t>(u"\u4e2dA"),bitcast<std::uint64_t>(static_cast<double>(j)*0.125)};
                N::push(s,api,u"N:%04u %s %.2f",args);}
        }
        if(mode==1 || mode==3)N::render(s,api,style,renderer);
        if(mode==2)N::render_entry(s,index,row,api,style,renderer);
        std::cout<<"{\"id\":\""<<id<<"\",\"next\":"<<s.next<<",\"allocated\":"<<s.allocated<<",\"lock\":"<<s.lock.load()<<",\"row\":"<<row<<",\"entries\":[";
        for(unsigned i=0;i<20;++i){if(i)std::cout<<',';const auto& e=s.entries[i];std::cout<<'['<<(e.text?1:0)<<','<<e.bytes<<','<<static_cast<unsigned>(e.pending)<<",\""<<hex(e.padding,3)<<"\","<<e.time<<",\""<<(e.text?hex(e.text,256):"")<<"\"]";}
        std::cout<<"],\"events\":[";for(std::size_t i=0;i<t.events.size();++i){if(i)std::cout<<',';std::cout<<'"'<<t.events[i]<<'"';}std::cout<<"]}\n";
    }
}
