#include "config_tables.hpp"
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
using namespace neptune::config;
static std::string hex(const void* v,std::size_t n) {
    std::ostringstream o;o<<std::hex<<std::setfill('0');const auto* p=static_cast<const unsigned char*>(v);
    for(std::size_t i=0;i<n;++i) o<<std::setw(2)<<unsigned(p[i]);
    return o.str();
}
struct Context {
    std::array<std::uint8_t,2048> incoming;
    bool read_ok,write_ok;
    std::vector<std::string> events;
};
static void fail(void*) {throw 29;}
static std::uint8_t* alloc(void* p,std::size_t n) {
    auto& c=*static_cast<Context*>(p);c.events.push_back("alloc:"+std::to_string(n));
    auto* b=new std::uint8_t[n];std::memset(b,0x5a,n);return b;
}
static void release(void* p,std::uint8_t* b) {
    static_cast<Context*>(p)->events.push_back("release");delete[] b;
}
static bool read_common(Context& c,const char* source,const char* name,void* dst,std::uint32_t cap,bool exact) {
    c.events.push_back(std::string(source)+":"+name+":"+std::to_string(cap)+":"+(exact?"1":"0"));
    if(c.read_ok) std::memcpy(dst,c.incoming.data(),2048);
    return c.read_ok;
}
static bool read_file(void* p,const char* n,void* d,std::uint32_t cap,bool ex) {return read_common(*static_cast<Context*>(p),"file",n,d,cap,ex);}
static bool read_reg(void* p,const char* n,void* d,std::uint32_t cap,bool ex) {return read_common(*static_cast<Context*>(p),"registry",n,d,cap,ex);}
static bool write_reg(void* p,const char* n,const void* d,std::uint32_t cap) {
    auto& c=*static_cast<Context*>(p);c.events.push_back(std::string("write:")+n+":"+hex(d,cap));return c.write_ok;
}
static void dump_table(const Table& t,const std::uint8_t* value_base) {
    std::cout<<"{\"metadata\":\""<<hex(t.slots.data(),2048)<<"\",\"bindings\":[";
    for(unsigned i=0;i<256;++i){if(i)std::cout<<',';if(t.slots[i].occupied)std::cout<<(t.bindings[i]-value_base);else std::cout<<-1;}
    std::cout<<"]}";
}
int main(int argc,char** argv) {
    if(argc!=2)return 2;
    std::ifstream f(argv[1],std::ios::binary);
    std::vector<std::uint8_t> raw((std::istreambuf_iterator<char>(f)),{});
    if(raw.size()!=28+1024+2048+512+2048)return 3;
    std::array<std::uint32_t,7> h;std::memcpy(h.data(),raw.data(),28);
    if(h[0]!=0x5442434e)return 4;
    const auto mode=h[1];
    std::array<std::uint8_t,1024> values;std::memcpy(values.data(),raw.data()+28,1024);
    Table t;std::memcpy(t.slots.data(),raw.data()+28+1024,2048);
    for(unsigned i=0;i<256;++i){std::uint16_t offset;std::memcpy(&offset,raw.data()+28+1024+2048+i*2,2);t.bindings[i]=values.data()+offset;}
    Context c{};std::memcpy(c.incoming.data(),raw.data()+28+1024+2048+512,2048);
    c.read_ok=(h[2]&1)!=0;c.write_ok=(h[2]&2)!=0;
    const TableEnvironment env{&c,fail,alloc,release,read_file,read_reg,write_reg};
    bool failed=false;
    Tables groups;
    Storage storage;
    std::vector<Table*> list;
    const std::uint8_t* base=values.data();
    try {
        if(mode==0)insert(t,h[3],values.data()+h[4],static_cast<std::uint8_t>(h[5]),env);
        else if(mode==1)apply(t);
        else if(mode==2)flush_changed(t,"preset",env);
        else if(mode==3)load_registry(t,"preset",env);
        else if(mode==4)import_file(t,"preset",env);
        else if(mode==5) {
            list={&groups.esp,&groups.ar[0],&groups.ar[1],&groups.ar[2],&groups.items[0],&groups.items[1],&groups.items[2],&groups.items[3],&groups.advanced};
            for(unsigned i=0;i<list.size();++i)std::memset(list[i],static_cast<int>((h[6]+i*17)&255),sizeof(Table));
            std::memcpy(storage.values.data(),values.data(),storage.values.size());storage.sharing.fill(0x67);
            register_tables(groups,storage,env);base=storage.values.data();
        } else return 5;
    } catch(int n){failed=(n==29);if(!failed)throw;}
    if(mode!=5)list={&t};
    std::cout<<"{\"failed\":"<<(failed?"true":"false")<<",\"values\":\"";
    if(mode==5)std::cout<<hex(storage.values.data(),storage.values.size());else std::cout<<hex(values.data(),values.size());
    std::cout<<"\",\"tables\":[";
    for(std::size_t i=0;i<list.size();++i){if(i)std::cout<<',';dump_table(*list[i],base);}
    std::cout<<"],\"events\":[";
    for(std::size_t i=0;i<c.events.size();++i){if(i)std::cout<<',';std::cout<<'"'<<c.events[i]<<'"';}
    std::cout<<"]}\n";
}
