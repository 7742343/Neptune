#include "formatted_text.hpp"
#include <array>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
int main(){
    std::string line;
    while(std::getline(std::cin,line)){
        std::istringstream in(line);std::string id;unsigned cap,separate,length;std::uint64_t integer;std::uint32_t x,y,a,b,c,d,flags;
        in>>id>>cap>>separate>>length>>integer>>x>>y>>a>>b>>c>>d>>flags;
        alignas(16) std::array<std::uint8_t,2048> buffer;buffer.fill(0xa5);
        auto* external=buffer.data()+100;
        neptune::draw::Writer w{buffer.data()+16,buffer.data()+16+cap,nullptr};w.advance=separate?&external:&w.cursor;
        neptune::draw::Point point;std::memcpy(&point.x,&x,4);std::memcpy(&point.y,&y,4);float size;std::memcpy(&size,&d,4);
        std::u16string message(length,u'\u4e2d');const std::uint64_t args[]={integer,reinterpret_cast<std::uintptr_t>(message.c_str())};
        neptune::draw::formatted_text(w,point,a,b,c,size,static_cast<std::uint16_t>(flags),u"%#llx:%s",args);
        std::cout<<"{\"id\":\""<<id<<"\",\"cursor\":"<<(w.cursor-buffer.data())<<",\"external\":"<<(external-buffer.data())<<",\"bytes\":\"";
        for(auto v:buffer)std::cout<<std::hex<<std::setw(2)<<std::setfill('0')<<static_cast<unsigned>(v);
        std::cout<<std::dec<<"\"}\n";
    }
}
