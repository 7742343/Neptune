#include "text_format.hpp"
#include <array>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
static std::vector<unsigned char> unhex(const std::string& s) {
    std::vector<unsigned char> r;
    for(std::size_t i=0;i<s.size();i+=2)r.push_back(static_cast<unsigned char>(std::stoul(s.substr(i,2),nullptr,16)));
    return r;
}
int main() {
    std::string line;
    while(std::getline(std::cin,line)) {
        std::istringstream in(line);std::string id,mode;in>>id>>mode;
        std::array<char16_t,1024> out;out.fill(0x5a5a);std::size_t n=0,consumed=0;
        if(mode=="format") {
            std::string hex,token;in>>hex;auto bytes=unhex(hex);
            std::vector<char16_t> fmt(bytes.size()/2+4,0);std::memcpy(fmt.data(),bytes.data(),bytes.size());
            std::vector<std::vector<unsigned char>> blocks;std::vector<std::uint64_t> args;
            while(in>>token) {
                if(token[0]=='n')args.push_back(std::stoull(token.substr(2),nullptr,16));
                else {blocks.push_back(unhex(token.substr(2)));args.push_back(reinterpret_cast<std::uintptr_t>(blocks.back().data()));}
            }
            args.resize(args.size()+8,0);n=neptune::text::format(out.data(),fmt.data(),args.data());
        } else if(mode=="decimal") {
            std::string hex;in>>hex;auto bytes=unhex(hex);std::vector<char16_t> fmt(bytes.size()/2+1,0);
            std::memcpy(fmt.data(),bytes.data(),bytes.size());const char16_t* p=fmt.data();
            n=neptune::text::decimal(p);consumed=static_cast<std::size_t>(p-fmt.data());
        } else {
            std::uint64_t raw;std::uint32_t neg,base,precision,width,flags;std::size_t offset;
            in>>raw>>neg>>base>>precision>>width>>flags>>offset;
            if(mode=="u32")n=neptune::text::unsigned32(out.data(),offset,static_cast<std::uint32_t>(raw),neg!=0,base,precision,width,flags);
            else if(mode=="u64")n=neptune::text::unsigned64(out.data(),offset,raw,neg!=0,base,precision,width,flags);
            else if(mode=="float") {double v;std::memcpy(&v,&raw,8);n=neptune::text::floating(out.data(),offset,v,precision,width,flags);}
            else return 2;
        }
        std::cout<<id<<' '<<n<<' '<<consumed<<' ';
        const auto* b=reinterpret_cast<const unsigned char*>(out.data());
        for(std::size_t i=0;i<sizeof(out);++i)std::cout<<std::hex<<std::setw(2)<<std::setfill('0')<<static_cast<unsigned>(b[i]);
        std::cout<<std::dec<<'\n';
    }
}
