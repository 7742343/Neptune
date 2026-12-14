#include "font_tables.hpp"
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
        std::istringstream in(line);std::string id,name;unsigned mode,glyph,offset,kind;F::Header h{};std::uint64_t scale_bits;
        in>>id>>name>>mode>>glyph>>offset>>kind>>h.byte_size>>h.cmap>>h.hhea>>h.hmtx>>h.glyf>>h.loca>>h.units_per_em>>h.loca_format>>h.horizontal_metrics>>scale_bits;
        auto iter=files.find(name);
        if(iter==files.end()){std::ifstream f(std::string(argv[1])+"/"+name,std::ios::binary);if(!f)return 3;std::vector<std::uint8_t> b((std::istreambuf_iterator<char>(f)),{});iter=files.emplace(name,std::move(b)).first;}
        h.data=iter->second.data();alignas(8) std::uint8_t output[16];std::memset(output,0xa5,sizeof(output));int result=0;
        std::uint16_t out16=0xa5a5;std::uint32_t out32=0xa5a5a5a5,other=0xa5a5a5a5;std::int32_t bearing;std::memcpy(&bearing,&other,4);
        switch(mode){
        case 0:result=F::glyph_index(h,static_cast<std::uint16_t>(glyph),out16);break;
        case 1:result=F::cmap_groups(h,offset,static_cast<std::uint16_t>(glyph),out16,kind);break;
        case 2:result=F::cmap_segments(h,offset,static_cast<std::uint16_t>(glyph),out16);break;
        case 3:result=F::cmap_trimmed(h,offset,static_cast<std::uint16_t>(glyph),out16);break;
        case 4:result=F::horizontal_metrics(h,static_cast<std::uint16_t>(glyph),out32,bearing);std::memcpy(output,&out32,4);std::memcpy(output+4,&bearing,4);break;
        case 5:result=F::glyph_offset(h,static_cast<std::uint16_t>(glyph),out32);std::memcpy(output,&out32,4);break;
        case 6:{F::Transform transform{};transform.font=&h;std::memcpy(&transform.height,&scale_bits,8);F::VerticalMetrics metrics{};result=F::vertical_metrics(transform,metrics);std::memcpy(output,&metrics,12);break;}
        default:return 4;
        }
        if(mode<4)std::memcpy(output,&out16,2);
        std::cout<<id<<' '<<result<<' ';
        for(auto b:output)std::cout<<std::hex<<std::setw(2)<<std::setfill('0')<<static_cast<unsigned>(b);
        std::cout<<std::dec<<'\n';
    }
}
