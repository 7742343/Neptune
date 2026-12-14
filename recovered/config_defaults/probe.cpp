#include "config_defaults.hpp"
#include <cstring>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

using namespace neptune::config;
static std::string hex(const Storage& s) {
    std::ostringstream o;
    o<<std::hex<<std::setfill('0');
    for (auto b:s.values) o<<std::setw(2)<<unsigned(b);
    for (auto b:s.sharing) o<<std::setw(2)<<unsigned(b);
    return o.str();
}
struct Call {std::int32_t index; std::uint32_t value; std::string state;};
struct Palette {Storage* state; std::vector<std::uint32_t> values; std::vector<Call> calls;};
static std::uint32_t palette(void* opaque, std::int32_t index) {
    auto& p=*static_cast<Palette*>(opaque);
    const auto value=p.values.at(p.calls.size());
    p.calls.push_back({index,value,hex(*p.state)});
    return value;
}
static float from_hex(const std::string& v) {
    const auto bits=static_cast<std::uint32_t>(std::stoul(v,nullptr,16));
    float result; std::memcpy(&result,&bits,4); return result;
}
int main() {
    std::string line;
    while(std::getline(std::cin,line)) {
        if(line.empty()) continue;
        std::istringstream in(line);
        std::string id,mode,a,b,c;
        unsigned pattern,sharing;
        in>>id>>mode>>a>>b>>c>>pattern>>sharing;
        Storage s;
        for(std::size_t k=0;k<s.values.size();++k) s.values[k]=static_cast<std::uint8_t>(pattern+k*37);
        for(std::size_t k=0;k<s.sharing.size();++k) s.sharing[k]=static_cast<std::uint8_t>(pattern+k*17);
        s.sharing[6]=static_cast<std::uint8_t>(sharing);
        Palette p{&s,{}, {}};
        std::uint32_t color;
        while(in>>color) p.values.push_back(color);
        const Inputs inputs{from_hex(a),from_hex(b),from_hex(c),&p,palette};
        std::uint32_t result=0;
        if(mode=="reset_advanced") result=reset_advanced(s,inputs);
        else if(mode=="reset_ar") reset_ar(s,inputs);
        else if(mode=="reset_esp") result=reset_esp(s,inputs);
        else if(mode=="reset_items") reset_items(s,inputs);
        else if(mode=="all") {
            reset_esp(s,inputs); reset_ar(s,inputs); reset_items(s,inputs);
            result=reset_advanced(s,inputs);
        } else return 2;
        std::cout<<"{\"id\":\""<<id<<"\",\"result\":"<<result
                 <<",\"state\":\""<<hex(s)<<"\",\"calls\":[";
        for(std::size_t i=0;i<p.calls.size();++i) {
            const auto& call=p.calls[i];
            if(i) std::cout<<',';
            std::cout<<"{\"index\":"<<call.index<<",\"value\":"<<call.value
                     <<",\"state\":\""<<call.state<<"\"}";
        }
        std::cout<<"]}\n";
    }
}
