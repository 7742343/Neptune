#include "font_metrics.hpp"
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>
namespace F=neptune::font;
int main(int argc,char** argv){
    if(argc!=2)return 2;
    std::map<std::string,std::vector<std::uint8_t>> files;std::string line;
    while(std::getline(std::cin,line)){
        std::istringstream in(line);std::string id,name;unsigned mode,glyph,offset;F::Header h{};F::Transform t{};std::uint64_t width,height,tx,ty;
        in>>id>>name>>mode>>glyph>>offset>>h.byte_size>>h.hmtx>>h.glyf>>h.loca>>h.units_per_em>>h.loca_format>>h.horizontal_metrics>>width>>height>>tx>>ty>>t.flags;
        auto iter=files.find(name);
        if(iter==files.end()){std::ifstream f(std::string(argv[1])+"/"+name,std::ios::binary);if(!f)return 3;std::vector<std::uint8_t> b((std::istreambuf_iterator<char>(f)),{});iter=files.emplace(name,std::move(b)).first;}
        h.data=iter->second.data();t.font=&h;std::memcpy(&t.width,&width,8);std::memcpy(&t.height,&height,8);std::memcpy(&t.translate_x,&tx,8);std::memcpy(&t.translate_y,&ty,8);
        std::uint8_t output[24];std::memset(output,0xa5,sizeof(output));int status;
        if(mode==0){F::GlyphBox box;std::memcpy(&box,output,sizeof(box));status=F::glyph_box(t,offset,box);std::memcpy(output,&box,sizeof(box));}
        else{F::GlyphMetrics metrics;std::memcpy(&metrics,output,sizeof(metrics));status=F::glyph_metrics(t,static_cast<std::uint16_t>(glyph),metrics);std::memcpy(output,&metrics,sizeof(metrics));}
        std::cout<<id<<' '<<status<<' ';
        for(auto b:output)std::cout<<std::hex<<std::setw(2)<<std::setfill('0')<<static_cast<unsigned>(b);
        std::cout<<std::dec<<'\n';
    }
}
