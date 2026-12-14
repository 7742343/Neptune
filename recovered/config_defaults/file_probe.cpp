#include "config_file.hpp"
#include <array>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>
using namespace neptune::config;
static std::vector<std::uint8_t> unhex(const std::string& s) {
    std::vector<std::uint8_t> out;if(s=="-")return out;
    for(std::size_t i=0;i<s.size();i+=2)out.push_back(static_cast<std::uint8_t>(std::stoul(s.substr(i,2),nullptr,16)));
    return out;
}
static std::string hex(const std::vector<std::uint8_t>& v) {
    std::ostringstream o;o<<std::hex<<std::setfill('0');
    for(auto b:v)o<<std::setw(2)<<unsigned(b);
    return o.str();
}
int main() {
    std::string line;
    while(std::getline(std::cin,line)) {
        if(line.empty())continue;
        std::istringstream in(line);
        std::string id,keyh,fileh,payloadh;unsigned mode,capacity,exact,read_ok,write_ok;
        in>>id>>mode>>capacity>>exact>>read_ok>>write_ok>>keyh>>fileh>>payloadh;
        auto key=unhex(keyh),file=unhex(fileh),payload=unhex(payloadh);
        const std::string name(key.begin(),key.end());
        std::vector<std::uint8_t> output(512,0xa5);
        bool result=false;
        if(mode==0) {
            if(read_ok)result=read_record({file.data(),file.size()},name,output.data(),capacity,exact!=0);
        } else {
            if(!read_ok)file.clear();
            output=rewrite_record({file.data(),file.size()},name,{payload.data(),payload.size()});
            result=write_ok!=0;
        }
        std::cout<<"{\"id\":\""<<id<<"\",\"result\":"<<(result?"true":"false")<<",\"bytes\":\""<<hex(output)<<"\"}\n";
    }
}
