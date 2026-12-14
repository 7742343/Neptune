#include "config_controller.hpp"
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>
using namespace neptune::config;
static std::string hex(const void* v,std::size_t n){std::ostringstream o;o<<std::hex<<std::setfill('0');auto* p=static_cast<const unsigned char*>(v);for(std::size_t i=0;i<n;++i)o<<std::setw(2)<<unsigned(p[i]);return o.str();}
static std::string wide_hex(const char16_t* p){if(!p)return "";std::size_t n=0;while(p[n])++n;return hex(p,n*2);}
struct Context {std::map<std::string,std::vector<std::uint8_t>> records;bool write_ok;std::vector<std::string> events;};
static std::uint8_t* alloc(void* p,std::size_t n){static_cast<Context*>(p)->events.push_back("alloc:"+std::to_string(n));auto* b=new std::uint8_t[n];std::memset(b,0x5a,n);return b;}
static void release(void* p,std::uint8_t* b){static_cast<Context*>(p)->events.push_back("release");delete[] b;}
static bool read(Context& c,const char* kind,const char* n,void* d,std::uint32_t cap,bool exact){
    c.events.push_back(std::string(kind)+":"+n+":"+std::to_string(cap)+":"+(exact?"1":"0"));
    const auto it=c.records.find(n);if(it==c.records.end())return false;
    if(exact?it->second.size()!=cap:it->second.size()>cap)return false;
    if(!it->second.empty())std::memcpy(d,it->second.data(),it->second.size());
    return true;
}
static bool rf(void* p,const char* n,void* d,std::uint32_t z,bool e){return read(*static_cast<Context*>(p),"file",n,d,z,e);}
static bool rr(void* p,const char* n,void* d,std::uint32_t z,bool e){return read(*static_cast<Context*>(p),"registry",n,d,z,e);}
static bool write(Context& c,const char* kind,const char* n,const void* d,std::uint32_t z){c.events.push_back(std::string(kind)+":"+n+":"+hex(d,z));return c.write_ok;}
static bool wf(void* p,const char* n,const void* d,std::uint32_t z){return write(*static_cast<Context*>(p),"write-file",n,d,z);}
static bool wr(void* p,const char* n,const void* d,std::uint32_t z){return write(*static_cast<Context*>(p),"write-registry",n,d,z);}
static void del(void* p,const char* n){static_cast<Context*>(p)->events.push_back(std::string("delete:")+n);}
static void notify(void* p,const char16_t* s){static_cast<Context*>(p)->events.push_back("notify:"+wide_hex(s));}
static std::uint32_t u32(std::ifstream& f){std::uint32_t v;f.read(reinterpret_cast<char*>(&v),4);return v;}
static void take(std::ifstream& f,void* d,std::size_t n){f.read(static_cast<char*>(d),static_cast<std::streamsize>(n));if(!f)throw 2;}
template<std::size_t N> static void control_in(std::ifstream& f,PresetSelection& p,std::array<std::uint16_t,N>& keys,std::array<std::uint16_t,N>& prev,std::uint16_t& count,std::uint16_t* prevcount){take(f,&p,sizeof(p));take(f,keys.data(),N*2);take(f,prev.data(),N*2);take(f,&count,2);if(prevcount)take(f,prevcount,2);}
template<std::size_t N> static std::string control_out(const PresetSelection& p,const std::array<std::uint16_t,N>& keys,const std::array<std::uint16_t,N>& prev,const std::uint16_t& count,const std::uint16_t* prevcount){return hex(&p,sizeof(p))+hex(keys.data(),N*2)+hex(prev.data(),N*2)+hex(&count,2)+(prevcount?hex(prevcount,2):"");}
int main(int argc,char** argv){
    if(argc!=2)return 2;
    std::ifstream f(argv[1],std::ios::binary);if(u32(f)!=0x4343504e)return 3;
    const auto mode=u32(f),language=u32(f),write_ok=u32(f);
    Controller s{};Context c{};c.write_ok=write_ok!=0;
    take(f,s.storage.values.data(),s.storage.values.size());take(f,s.storage.sharing.data(),s.storage.sharing.size());
    control_in(f,s.ar,s.ar_keys,s.previous_ar_keys,s.ar_key_count,&s.previous_ar_key_count);
    control_in(f,s.items,s.item_keys,s.previous_item_keys,s.item_key_count,nullptr);
    take(f,&s.sharing_snapshot_valid,1);take(f,s.sharing_snapshot.data(),s.sharing_snapshot.size());
    Table* list[]={&s.tables.esp,&s.tables.ar[0],&s.tables.ar[1],&s.tables.ar[2],&s.tables.items[0],&s.tables.items[1],&s.tables.items[2],&s.tables.items[3],&s.tables.advanced};
    for(auto* t:list){take(f,t->slots.data(),2048);for(auto& b:t->bindings){std::uint16_t offset;take(f,&offset,2);b=s.storage.values.data()+offset;}}
    const auto count=u32(f);for(unsigned i=0;i<count;++i){std::string key(u32(f),'\0');take(f,key.data(),key.size());std::vector<std::uint8_t> v(u32(f));take(f,v.data(),v.size());c.records.emplace(key,std::move(v));}
    ControllerEnvironment e{{&c,original_probe_limit,alloc,release,rf,rr,wr},wf,del,notify};
    if(mode==0)load_presets(s,language,e);else if(mode==1)import_presets(s,language,e);else if(mode==2)export_presets(s,language,e);else if(mode==3)flush_changes(s,e);else if(mode==4){flush_changes(s,e);flush_changes(s,e);}else return 4;
    std::cout<<"{\"values\":\""<<hex(s.storage.values.data(),s.storage.values.size())<<"\",\"sharing\":\""<<hex(s.storage.sharing.data(),s.storage.sharing.size())<<"\",\"ar\":\""<<control_out(s.ar,s.ar_keys,s.previous_ar_keys,s.ar_key_count,&s.previous_ar_key_count)<<"\",\"items\":\""<<control_out(s.items,s.item_keys,s.previous_item_keys,s.item_key_count,nullptr)<<"\",\"snapshot_valid\":"<<unsigned(s.sharing_snapshot_valid)<<",\"snapshot\":\""<<hex(s.sharing_snapshot.data(),s.sharing_snapshot.size())<<"\",\"tables\":[";
    for(unsigned i=0;i<9;++i){if(i)std::cout<<',';std::cout<<'"'<<hex(list[i]->slots.data(),2048)<<'"';}
    std::cout<<"],\"ar_labels\":[";for(unsigned i=0;i<3;++i){if(i)std::cout<<',';std::cout<<'"'<<wide_hex(s.ar_labels[i])<<'"';}
    std::cout<<"],\"item_labels\":[";for(unsigned i=0;i<4;++i){if(i)std::cout<<',';std::cout<<'"'<<wide_hex(s.item_labels[i])<<'"';}
    std::cout<<"],\"events\":[";for(std::size_t i=0;i<c.events.size();++i){if(i)std::cout<<',';std::cout<<'"'<<c.events[i]<<'"';}std::cout<<"]}\n";
}
