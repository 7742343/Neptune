#include "device_enumeration.hpp"
#include <iostream>
int main(){
    neptune::devices::enumeration::Ports ports{};
    const bool available=neptune::devices::enumeration::scan(ports);
    std::cout<<"available="<<available<<" count="<<ports.count<<"\n";
    for(std::uint32_t i=0;i<ports.count;++i)std::cout<<ports.items[i].path<<"\n";
    // Read-only SetupAPI discovery, no port is opened or sent a command.
    return available?0:1;
}
