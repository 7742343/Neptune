#include "persistent_messages.hpp"
#include <array>
#include <cstring>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
namespace M=neptune::messages;
namespace {
std::string hex(const void* data,std::size_t n){std::ostringstream o;o<<std::hex<<std::setfill('0');auto* p=static_cast<const unsigned char*>(data);for(std::size_t i=0;i<n;++i)o<<std::setw(2)<<unsigned(p[i]);return o.str();}
struct Reader {const unsigned char* p;std::size_t n;template<class T>T get(){if(n<sizeof(T))throw std::runtime_error("input");T t;std::memcpy(&t,p,sizeof(T));p+=sizeof(T);n-=sizeof(T);return t;}};
struct Effects {
 M::State state;std::vector<std::vector<unsigned char>> blocks;std::vector<std::string> events;std::int64_t now;std::uint8_t fill;
 static void* allocate(void* u,std::size_t n){auto& e=*static_cast<Effects*>(u);e.events.push_back("allocate:"+std::to_string(n));e.blocks.emplace_back(n,e.fill);return e.blocks.back().data();}
 static void release(void*,void*){throw std::runtime_error("unexpected release");}
 static std::int64_t clock(void* u){auto& e=*static_cast<Effects*>(u);e.events.push_back("clock:"+std::to_string(e.now));return e.now;}
 static void enter(void* u){auto& e=*static_cast<Effects*>(u);e.events.push_back("enter:"+std::to_string(e.state.active));}
 static void leave(void* u){auto& e=*static_cast<Effects*>(u);e.events.push_back("leave:"+std::to_string(e.state.active));}
};
}
extern "C" __declspec(dllexport) int messages_probe(const void* data,std::size_t size,char* output,std::size_t capacity){try{
 Reader in{static_cast<const unsigned char*>(data),size};const auto mode=in.get<std::uint32_t>(),kind=in.get<std::uint32_t>();const auto seconds=in.get<std::int32_t>();const auto confirmation=in.get<std::uint32_t>();const auto choice=in.get<std::int32_t>();Effects e{};e.now=in.get<std::int64_t>();e.fill=in.get<std::uint8_t>();e.state.active=in.get<std::uint8_t>();e.state.head=reinterpret_cast<M::Node*>(in.get<std::uint64_t>());
 const auto accept=reinterpret_cast<M::Action>(in.get<std::uint64_t>()),cancel=reinterpret_cast<M::Action>(in.get<std::uint64_t>());const auto bytes=in.get<std::uint32_t>();if(bytes>6144||bytes<2||bytes%2||bytes>in.n)return 1;
 std::vector<char16_t> text(bytes/2);std::memcpy(text.data(),in.p,bytes);in.p+=bytes;in.n-=bytes;const auto n=in.get<std::uint32_t>();std::vector<std::uint64_t> args;for(std::uint32_t i=0;i<n;++i)args.push_back(in.get<std::uint64_t>());if(in.n||text.back())return 1;
 M::Api api{&e,Effects::allocate,Effects::release,Effects::clock,Effects::enter,Effects::leave};
 if(mode==0)M::enqueue(e.state,api,text.data(),static_cast<std::int32_t>(bytes/2-1),static_cast<std::uint8_t>(kind),seconds,static_cast<std::uint8_t>(confirmation),accept,cancel,choice);
 else if(mode==1)M::post(e.state,api,static_cast<std::uint8_t>(kind),text.data(),args.data());
 else if(mode==2)M::confirm(e.state,api,seconds,accept,cancel,choice,text.data(),args.data());
 else return 1;
 if(e.blocks.size()!=2||e.blocks[0].size()!=80||e.state.head!=reinterpret_cast<M::Node*>(e.blocks[0].data()))return 2;
 std::array<unsigned char,80> node;std::memcpy(node.data(),e.blocks[0].data(),80);std::memset(node.data(),0,8);
 std::ostringstream o;o<<"{\"node\":\""<<hex(node.data(),80)<<"\",\"text\":\""<<hex(e.blocks[1].data(),e.blocks[1].size())<<"\",\"active\":"<<unsigned(e.state.active)<<",\"events\":[";
 for(std::size_t i=0;i<e.events.size();++i){if(i)o<<',';o<<'"'<<e.events[i]<<'"';}o<<"]}";const auto s=o.str();if(s.size()+1>capacity)return 3;std::memcpy(output,s.c_str(),s.size()+1);return 0;
}catch(...){return 4;}}
