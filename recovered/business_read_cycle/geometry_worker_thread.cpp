#include "geometry_worker_thread.hpp"
#include <xmmintrin.h>
namespace neptune::business_read_cycle::geometry {
WorkerGate geometry_worker_gate(const WorkerGateInput& i,bool dynamic) noexcept {
    if(i.stop)return WorkerGate::stop;
    if(!i.enabled||!i.world_valid||!i.ready||!(dynamic?i.allow_dynamic:i.allow_static)||i.world!=i.previous_world)
        return WorkerGate::reset;
    return WorkerGate::ready;
}
bool geometry_worker_due(bool dynamic,std::uint64_t now,std::uint64_t last,std::uint8_t render_model) noexcept {
    return now-last>(dynamic?200u:3000u)&&render_model==0;
}
namespace {
template<class T>T shared(const T& value){return *reinterpret_cast<const volatile T*>(&value);}
void cleanup(WorkerCycleContext& c){
    cleanup_geometry_worker(c.cache,c.scratch.shape_expiry,c.scratch.pair_expiry,
        c.scene,c.lock,c.nodes,c.payloads.memory,c.api.cleanup);
}
void diagnostic_consistency(const Cache& cache){
    //2D427..2D4A5/30F41..30FBF: a body without its shape reaches original INT3.
    // The preceding mesh lookup has no externally consumed result.
    for(auto* p=cache.bodies.head->next;p!=cache.bodies.head;p=p->next)
        if(!find_mesh(cache.shapes,reinterpret_cast<const Body*>(p)->key.shape))DebugBreak();
}
}
DWORD WINAPI geometry_worker_thread(void* context){
    auto& thread=*static_cast<WorkerThreadContext*>(context);auto& c=thread.cycle;
    thread.os.priority(thread.os.current_thread(),0);
    _mm_setcsr(_mm_getcsr()|0x8040u);
    initialize_geometry_worker_scratch(c.scratch,c.nodes);
    std::uint64_t previous_world=0,last=0;
    for(;;){
        WorkerGateInput input{};
        input.stop=static_cast<std::uint64_t>(InterlockedCompareExchange64(&thread.stop,0,0));
        // Preserve short-circuit live reads. Disabled mode does not fetch world.
        if(!input.stop){
            input.enabled=shared(c.publication.enabled);
            if(input.enabled){input.world_valid=thread.world_valid;
                if(input.world_valid){input.ready=shared(c.publication.ready);
                    if(input.ready){
                        if(c.dynamic)input.allow_dynamic=shared(c.publication.allow_dynamic);
                        else input.allow_static=shared(c.publication.allow_static);
                        if(c.dynamic?input.allow_dynamic:input.allow_static)input.world=shared(c.publication.world);
                    }
                }
            }
        }
        input.previous_world=previous_world;
        const auto gate=geometry_worker_gate(input,c.dynamic);
        if(gate==WorkerGate::stop)break;
        if(gate==WorkerGate::reset){
            cleanup(c);thread.os.sleep(1000);previous_world=input.world;continue;
        }
        thread.os.sleep(c.dynamic?200u:1000u);
        const auto now=thread.os.tick();
        if(now-last<=(c.dynamic?200u:3000u))continue;
        if(thread.render_model)continue;
        run_geometry_worker_cycle(c,now);
        if(thread.diagnostic)diagnostic_consistency(c.cache);
        sample_geometry_worker_clock();
        last=thread.os.tick();
    }
    cleanup(c);destroy_geometry_worker_scratch(c.scratch,c.nodes);
    return 0;
}
}
