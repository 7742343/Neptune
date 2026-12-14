#pragma once
#include "geometry_publication.hpp"
#include "geometry_pair_selection.hpp"
#include "geometry_instances.hpp"
#include "geometry_mesh_stage.hpp"
#include "geometry_mesh_validation.hpp"
#include "geometry_instance_prepare.hpp"
#include "geometry_shape_update.hpp"
namespace neptune::business_read_cycle::geometry {
struct WorkerScratch {
    Table shape_expiry{},pair_expiry{},body_requests{},shape_requests{},body_shapes{},pending_bodies{},pending_shapes{},invalid_shapes{},removed_pairs{},scheduled{},read_keys{};
    GeometryKeys missing{};
    DetachedInstances detached{};
    GeometryWords retired_instances{},empty_meshes{};
    RetiredMeshPayloads retired_meshes{};
    RetiredMeshes retired_buffers{};
    MeshUpdates updates{};
    std::uint64_t last_expiry_sweep=0;
    std::array<std::uint64_t,3> removal_reasons{};
};
void initialize_geometry_worker_scratch(WorkerScratch&,const Memory&);
// Worker cache cleanup must precede scratch destruction, as in the original.
void destroy_geometry_worker_scratch(WorkerScratch&,const Memory&);
struct WorkerCycleApi {
    MeshCommitApi mesh;
    InstancePrepareApi prepare;
    InstanceApi publish;
    ShapeUpdateApi update;
    WorkerCleanupApi cleanup;
};
bool bind_geometry_worker_cycle(WorkerCycleApi&) noexcept;
struct WorkerCycleContext {
    WorkerScratch& scratch;Cache& cache;const Table& transfers;
    const SourceReader& reader;SourceRootsView roots;SourceLists& lists;
    std::int32_t root_offset;bool dynamic;const Publication& publication;
    std::uint32_t& random_seed;void* device;void* scene;SRWLOCK& lock;
    const Memory& nodes;const MeshHeap& payloads;const WorkerCycleApi& api;
};
// One complete post-gate business pass, original29F54..2D3D9 /2DA..30EF3.
// Includes actual reader, original ownership transfers, real scene lock, and
// post-commit retirement. Scheduling/VM gate and thread entry are separate.
void run_geometry_worker_cycle(WorkerCycleContext&,std::uint64_t now);
// B270C results in these workers are dead; retain the actual OS sampling call.
void sample_geometry_worker_clock();
}
