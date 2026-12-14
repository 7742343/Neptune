#include "process_word.hpp"
#include <iostream>
#include <string>
int main(int argc, char** argv) {
    if(argc != 5) return 2;
    const auto a=std::stoull(argv[1],nullptr,0),t=std::stoull(argv[2],nullptr,0);
    const auto f=std::stoull(argv[3],nullptr,0),p=std::stoull(argv[4],nullptr,0);
    std::cout << neptune::recovered::startup_process_word_inferred(a,t,f,static_cast<std::uint32_t>(p));
}
