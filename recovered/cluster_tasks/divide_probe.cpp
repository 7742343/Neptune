#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "cluster_tasks.hpp"
#include <array>
#include <cstdio>
#include <cstdlib>
namespace N=neptune;
void* allocate(void*,std::size_t n){return std::malloc(n);}
void* reallocate(void*,void* p,std::size_t n){return std::realloc(p,n);}
int main(int argc,char** argv){
    SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
    if(argc!=2)return 2;
    N::cluster_tasks::State s{};N::frame_reads::State frame{};N::reference_tasks::State refs{};
    std::array<N::cluster_tasks::Node,256> nodes{};s.buckets=nodes.data();frame.cache.generation=2;
    frame.time.frame_interval=std::strtoll(argv[1],nullptr,10);
    N::frame_reads::store(nodes[0],0,std::uint64_t(0x10000));N::frame_reads::store(nodes[0],8,std::uint32_t(2));
    const auto result=N::cluster_tasks::begin(s,frame,refs,{nullptr,allocate,reallocate});
    std::printf("%u %u\n",unsigned(result),s.batch_size);std::free(s.due);return 0;
}
