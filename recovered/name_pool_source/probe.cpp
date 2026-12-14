// Isolated function-input adapter. No real target process or VMM is created.
#include "name_pool_source.hpp"
#include <cstring>
namespace N=neptune::name_pool_source;
namespace P=neptune::pointer_transform;
extern "C" __declspec(dllexport) unsigned name_pool_source_probe(
    bool(*read)(void*,std::uint64_t,void*,std::size_t),void* user,
    const std::uint64_t* fields,const unsigned char* headers,const unsigned char* decoder_bytes,
    std::size_t decoder_length,const unsigned char* explicit_test_hashes,
    std::uint64_t* output,char* name){
    std::memset(output,0,10*sizeof(std::uint64_t));std::memset(name,0,64);
    P::ImageIdentity image{fields[0],std::uint32_t(fields[1]),std::uint32_t(fields[2]),{}};
    std::memcpy(image.headers_sha256.data(),headers,32);
    image.sections.push_back({0,image.size,0x60000000}); // Explicit fixture RX region, never production PE parsing.
    P::Binding decoder;decoder.image_base=fields[0];decoder.target=fields[3];
    if(!P::parse_exact(decoder_bytes,decoder_length,decoder.target,decoder.program))return 99;
    decoder.captured_bytes.assign(decoder_bytes,decoder_bytes+decoder_length);
    N::Root root;N::Status status;
    if(explicit_test_hashes){auto profile=N::current_profile();
        for(unsigned i=0;i<2;++i)std::memcpy(profile.code[i].sha256.data(),explicit_test_hashes+i*32,32);
        status=N::detail::locate_profile({user,read},image,decoder,std::uint32_t(fields[4]),root,profile);
    }else status=N::locate_current({user,read},image,decoder,std::uint32_t(fields[4]),root);
    output[0]=root.address;output[1]=root.ciphertext;output[2]=root.container;
    output[3]=root.first;output[4]=root.second;output[5]=root.count;output[6]=root.map_id;
    output[7]=status.address;std::memcpy(name,root.name.data(),64);
    return static_cast<unsigned>(status.error);
}
extern "C" __declspec(dllexport) unsigned name_pool_world_probe(
    bool(*read)(void*,std::uint64_t,void*,std::size_t),void* user,
    const std::uint64_t* fields,const unsigned char* headers,const unsigned char* decoder_bytes,
    std::size_t decoder_length,const unsigned char* explicit_test_hashes,
    std::uint64_t* output,char* name){
    std::memset(output,0,10*sizeof(std::uint64_t));std::memset(name,0,64);
    P::ImageIdentity image{fields[0],std::uint32_t(fields[1]),std::uint32_t(fields[2]),{}};
    std::memcpy(image.headers_sha256.data(),headers,32);
    image.sections.push_back({0,image.size,0x60000000}); // Explicit fixture RX region, never production PE parsing.
    P::Binding decoder;decoder.image_base=fields[0];decoder.target=fields[3];
    if(!P::parse_exact(decoder_bytes,decoder_length,decoder.target,decoder.program))return 99;
    decoder.captured_bytes.assign(decoder_bytes,decoder_bytes+decoder_length);
    N::WorldRoot world;N::Status status;
    if(explicit_test_hashes){auto profile=N::current_profile();
        for(unsigned i=0;i<2;++i)std::memcpy(profile.code[i].sha256.data(),explicit_test_hashes+i*32,32);
        status=N::detail::locate_world_profile({user,read},image,decoder,world,profile);
    }else status=N::locate_world_current({user,read},image,decoder,world);
    const auto& root=world.names;
    output[0]=root.address;output[1]=root.ciphertext;output[2]=root.container;
    output[3]=root.first;output[4]=root.second;output[5]=root.count;output[6]=root.map_id;
    output[7]=world.world;output[8]=world.world_ciphertext;output[9]=world.raw_map_id;
    std::memcpy(name,root.name.data(),64);return static_cast<unsigned>(status.error);
}
