#include "geometry_worker_thread.hpp"
namespace G=neptune::business_read_cycle::geometry;
extern "C" __declspec(dllexport) void geometry_worker_gate_probe(const std::uint64_t* v,std::uint32_t* out){
    const G::WorkerGateInput i{v[1],v[2],v[3],static_cast<std::uint8_t>(v[4]),static_cast<std::uint8_t>(v[5]),
        static_cast<std::uint8_t>(v[6]),static_cast<std::uint8_t>(v[7]),static_cast<std::uint8_t>(v[8])};
    out[0]=static_cast<std::uint32_t>(G::geometry_worker_gate(i,v[0]!=0));
    out[1]=G::geometry_worker_due(v[0]!=0,v[9],v[10],static_cast<std::uint8_t>(v[11]));
}
