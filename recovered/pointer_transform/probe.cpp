#include "pointer_transform.hpp"
#include "inverse.hpp"
#include <cstring>
namespace P=neptune::pointer_transform;
extern "C" __declspec(dllexport) int pointer_inverse_probe(const unsigned char* a,std::size_t na,std::uint64_t va,
    const unsigned char* b,std::size_t nb,std::uint64_t vb){
    P::Program decoder,encoder;
    if(!P::parse_exact(a,na,va,decoder)||!P::parse_exact(b,nb,vb,encoder))return -1;
    return P::prove_inverse(decoder,encoder)?1:0;
}
extern "C" __declspec(dllexport) unsigned pointer_transform_probe(const unsigned char* code,std::size_t size,std::uint64_t address,unsigned prefix,const std::uint64_t* inputs,unsigned count,std::uint64_t* outputs,std::uint64_t* metadata){
    P::Program program;const auto s=prefix?P::parse_prefix(code,size,address,program):P::parse_exact(code,size,address,program);
    metadata[0]=s.offset;metadata[1]=program.byte_length;metadata[2]=program.instructions.size();metadata[3]=program.ready;
    if(s)for(unsigned i=0;i<count;++i)outputs[i]=P::evaluate(program,inputs[i]);
    return static_cast<unsigned>(s.error);
}
extern "C" __declspec(dllexport) unsigned pointer_locator_probe(bool(*reader)(void*,std::uint64_t,void*,std::size_t),void* user,const std::uint64_t* fields,const unsigned char* hash,std::uint64_t input,std::uint64_t* output,unsigned again){
    P::ImageIdentity image{fields[0],static_cast<std::uint32_t>(fields[1]),static_cast<std::uint32_t>(fields[2]),{}};std::memcpy(image.headers_sha256.data(),hash,32);
    P::Reader r{user,reader};P::Binding b;auto s=P::locate_current(r,image,b);
    if(s&&again)s=P::revalidate(r,b);
    output[0]=s?P::evaluate(b.program,input):0;output[1]=s.offset;output[2]=b.program.byte_length;output[3]=b.target;output[4]=b.program.ready;
    return static_cast<unsigned>(s.error);
}
