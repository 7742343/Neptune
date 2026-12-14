#include "crypto.hpp"
#include <cstring>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
using namespace neptune::recovered::crypto;
std::vector<byte> bytes(const std::string& s) {
    if (s == "-") return {};
    if (s.size() % 2) throw std::runtime_error("odd hex length");
    std::vector<byte> v;
    for (std::size_t i=0; i<s.size(); i+=2) v.push_back(static_cast<byte>(std::stoul(s.substr(i,2),nullptr,16)));
    return v;
}
void print(const byte* p, std::size_t n) {
    for (std::size_t i=0; i<n; ++i) std::cout << std::hex << std::setw(2) << std::setfill('0') << unsigned(p[i]);
    std::cout << std::dec;
}
int main() {
    std::string line;
    try {
        while (std::getline(std::cin, line)) {
            std::istringstream is(line); std::string op,x,y,z; is>>op>>x>>y>>z;
            auto a=bytes(x); std::cout<<op<<' ';
            if (op=="expand") {
                if(a.size()!=16) return 2;
                byte out[176]; aes128_expand_key(a.data(),out); print(out,176);
            } else if(op=="mix" || op=="invmix") {
                if(a.size()!=16) return 2;
                if(op=="mix") aes_mix_columns(a.data()); else aes_inverse_mix_columns(a.data());
                print(a.data(),16);
            } else if(op=="round" || op=="invround") {
                auto k=bytes(y); if(a.size()!=16 || k.size()!=16) return 2;
                if(op=="round") aes_encrypt_round(a.data(),k.data()); else aes_decrypt_round(a.data(),k.data());
                print(a.data(),16);
            } else if(op=="encrypt") {
                auto iv=bytes(y), data=bytes(z); if(a.size()!=16 || iv.size()!=16 || data.size()>1048576) return 2;
                const auto size=16*(data.size()/16+1)+16;
                std::vector<byte> out(size+64,0xa5);
                auto result=aes128_cbc_encrypt_envelope(data.data(),static_cast<std::int32_t>(data.size()),a.data(),iv.data(),out.data()+32);
                std::cout<<result<<' ';print(out.data(),out.size());
            } else if(op=="decrypt") {
                auto data=bytes(y); if(a.size()!=16 || data.size()>1048576) return 2;
                std::vector<byte> out(data.size()+64,0xa5);
                auto result=aes128_cbc_decrypt_envelope(data.data(),static_cast<std::int32_t>(data.size()),a.data(),out.data()+32);
                std::cout<<result<<' ';print(out.data(),out.size());
            } else if(op=="sha") {
                auto block=bytes(y);if(a.size()!=32 || block.size()!=64) return 2;
                std::uint32_t state[8];std::memcpy(state,a.data(),32);sha256_compress(state,block.data());
                print(reinterpret_cast<const byte*>(state),32);
            } else return 2;
            std::cout<<'\n';
        }
    } catch(const std::exception& ex) { std::cerr<<ex.what()<<'\n';return 1; }
}
