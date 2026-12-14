#include "draw_commands.hpp"
#include <cstring>
#include <iomanip>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>
using namespace neptune::draw;
static std::vector<std::uint8_t> unhex(const std::string& s){std::vector<std::uint8_t> v;for(std::size_t i=0;i<s.size();i+=2)v.push_back(static_cast<std::uint8_t>(std::stoul(s.substr(i,2),nullptr,16)));return v;}
static std::string hex(const void* data,std::size_t size){std::ostringstream s;s<<std::hex<<std::setfill('0');auto* p=static_cast<const std::uint8_t*>(data);for(std::size_t i=0;i<size;++i)s<<std::setw(2)<<unsigned(p[i]);return s.str();}
static float f32(std::uint32_t u){float f;std::memcpy(&f,&u,4);return f;}
int main() {
    std::string id;unsigned mode;
    while(std::cin>>id>>mode) {
        if(mode<11) {
            unsigned capacity,separate;std::array<std::uint32_t,7> a;std::string input,initial;
            std::cin>>capacity>>separate;for(auto& v:a)std::cin>>v;std::cin>>input>>initial;
            auto raw=unhex(input),buffer=unhex(initial);if(raw.size()!=1024 || buffer.size()!=512)return 2;
            std::array<Point,32> points;std::array<std::uint32_t,64> indices;std::array<char16_t,256> text_value;
            std::memcpy(points.data(),raw.data(),256);std::memcpy(indices.data(),raw.data()+256,256);std::memcpy(text_value.data(),raw.data()+512,512);
            auto* external=buffer.data()+100;Writer w{buffer.data()+16,buffer.data()+16+capacity,nullptr};w.advance=separate?&external:&w.cursor;
            switch(mode) {
            case 0:op09(w,points[0],f32(a[0]),a[1],a[2],f32(a[3]));break;
            case 1:op0a(w,points[0],f32(a[0]),a[1],a[2]);break;
            case 2:op0e(w,a[0],points[0],points[1],points[2],a[1],static_cast<std::uint8_t>(a[2]),f32(a[3]));break;
            case 3:op02(w,points[0],points[1],a[0],f32(a[1]));break;
            case 4:op12(w,points.data(),indices.data(),a[0],a[1],a[2],f32(a[3]));break;
            case 5:op06(w,points[0],points[1],points[2],points[3],a[0]);break;
            case 6:op07(w,points[0],points[1],a[0],f32(a[1]),static_cast<std::uint16_t>(a[2]),f32(a[3]));break;
            case 7:op08(w,points[0],points[1],a[0],f32(a[1]),static_cast<std::uint16_t>(a[2]));break;
            case 8:op13(w,points[0],f32(a[0]),a[1],a[2],f32(a[3]));break;
            case 9:text(w,points[0],a[0],a[1],a[2],f32(a[3]),static_cast<std::uint16_t>(a[4]),text_value.data());break;
            case 10:op04(w,points[0],points[1],points[2],a[0]);break;
            }
            std::cout<<"{\"id\":\""<<id<<"\",\"cursor\":"<<(w.cursor-buffer.data())<<",\"external\":"<<(external-buffer.data())<<",\"bytes\":\""<<hex(buffer.data(),buffer.size())<<"\"}\n";
        } else {
            auto frames=std::make_unique<Frames>();
            for(auto& f:frames->frames){std::uint64_t lock;std::cin>>lock>>f.sequence;f.lock.store(lock);f.data.fill(0xa5);}
            unsigned enabled;std::cin>>frames->sequence>>enabled;frames->enabled=0xee;
            acquire(*frames);
            if(mode==12){frames->writer.cursor+=31;set_enabled(*frames,static_cast<std::uint8_t>(enabled));submit(*frames);}
            std::cout<<"{\"id\":\""<<id<<"\",\"active\":"<<(frames->active-frames->frames.data())<<",\"sequence\":"<<frames->sequence<<",\"enabled\":"<<unsigned(frames->enabled)<<",\"cursor\":"<<(frames->writer.cursor-frames->active->data.data())<<",\"capacity\":"<<(frames->writer.end-frames->active->data.data())<<",\"advance_alias\":"<<(frames->writer.advance==&frames->writer.cursor?"true":"false")<<",\"frames\":[";
            for(unsigned i=0;i<3;++i){if(i)std::cout<<',';const auto& f=frames->frames[i];std::cout<<"["<<f.lock.load()<<','<<f.sequence<<','<<unsigned(f.data[0])<<','<<unsigned(f.data[31])<<']';}std::cout<<"]}\n";
        }
    }
}
