#pragma once
#include "geometry_shutdown.hpp"
namespace neptune::business_read_cycle::geometry {
enum class WorkerTableKind {binding,body,shape,mesh,shape_expiry,pair_expiry,key};
void clear_worker_table(Table&,WorkerTableKind,const Memory&);
struct WorkerCleanupApi {
    void(*detach)(void*,std::uint32_t);
    void(*commit_scene)(void*);
    void(*release_geometry)(void*);
    void(*release_scene)(void*);
    decltype(&AcquireSRWLockExclusive) lock;
    decltype(&ReleaseSRWLockExclusive) unlock;
};
bool bind_worker_cleanup(WorkerCleanupApi&) noexcept;
//24C50 dynamic /24FB0 static. Only nonempty tables are reset. The body scene is
//detached+committed under its real exclusive lock; geometry release follows it.
void cleanup_geometry_worker(Cache&,Table& shape_expiry,Table& pair_expiry,
    void* scene,SRWLOCK&,const Memory& nodes,const Memory& payloads,const WorkerCleanupApi&);
}
