#include "render_options.hpp"
#include <cstring>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>
namespace N=neptune::render_options;
namespace {
struct Blob {std::uint8_t options[104],monitor[32],optimization[16];};static_assert(sizeof(Blob)==152);
template<class T>T get(const void* base,std::size_t offset){T v;std::memcpy(&v,static_cast<const char*>(base)+offset,sizeof(v));return v;}
template<class T>void put(void* base,std::size_t offset,T v){std::memcpy(static_cast<char*>(base)+offset,&v,sizeof(v));}
std::string hex(const void* p,std::size_t n){std::ostringstream s;s<<std::hex<<std::setfill('0');for(std::size_t i=0;i<n;++i)s<<std::setw(2)<<unsigned(static_cast<const unsigned char*>(p)[i]);return s.str();}
struct Events {std::vector<std::string> items;static bool write(void* p,const char* key,const void* value,std::uint32_t n){static_cast<Events*>(p)->items.push_back(std::string("registry:")+key+":"+hex(value,n));return true;}};
}
extern "C" __declspec(dllexport) int render_options_probe(const void* input,std::size_t size,char* output,std::size_t capacity){try{
 if(size!=160)return 1;Blob b;std::memcpy(&b,input,152);const auto width=get<std::int32_t>(input,152),height=get<std::int32_t>(input,156);N::State s;
 auto transfer=[&](bool read){auto field=[&](void* base,std::size_t offset,auto& value){if(read)std::memcpy(&value,static_cast<char*>(base)+offset,sizeof(value));else std::memcpy(static_cast<char*>(base)+offset,&value,sizeof(value));};
  field(b.options,6,s.edit_custom_resolution);field(b.options,7,s.custom_resolution);field(b.options,8,s.edit_resolution);field(b.options,30,s.resolution);field(b.options,52,s.custom_width);field(b.options,54,s.custom_height);field(b.options,56,s.aspect_scale);
  field(b.options,60,s.topmost);field(b.options,61,s.edit_topmost);field(b.options,62,s.transparent);field(b.options,63,s.edit_transparent);field(b.options,64,s.draw_fps);field(b.options,65,s.edit_draw_fps);field(b.options,66,s.fps_limit);field(b.options,68,s.edit_fps_limit);field(b.options,70,s.multi_processor);field(b.options,71,s.edit_multi_processor);
  field(b.monitor,8,s.monitor);field(b.monitor,10,s.edit_monitor);field(b.monitor,28,s.maximum_frequency);field(b.optimization,0,s.super_optimization);field(b.optimization,8,s.edit_super_optimization);};transfer(true);
 Events e;const auto rebuild=N::commit(s,width,height,{&e,Events::write});transfer(false);std::ostringstream out;out<<"{\"bytes\":\""<<hex(&b,sizeof(b))<<"\",\"rebuild\":"<<(rebuild?"true":"false")<<",\"events\":[";for(std::size_t i=0;i<e.items.size();++i){if(i)out<<',';out<<'"'<<e.items[i]<<'"';}out<<"]}";const auto value=out.str();if(value.size()+1>capacity)return 2;std::memcpy(output,value.c_str(),value.size()+1);return 0;
}catch(...){return 3;}}
