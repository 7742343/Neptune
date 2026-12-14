#pragma once
#include "../business_read_cycle/object_commit.hpp"
#include "../business_read_cycle/object_view.hpp"
#include "../business_read_cycle/launch_preparation.hpp"
#include "../business_read_cycle/post_read_preamble.hpp"
namespace neptune::business_owner {
//One worker-owned frame scratch. Preserve fields the native branch leaves
//untouched, including direct-launch target XY; do not replace them with a
//second persistent target or synthesized actor.
struct FrameScratch {
    business_read_cycle::ObjectCommitScratch commit;
    business_read_cycle::ObjectViewScratch view;
    business_read_cycle::AimActivationFrame activation;
    business_read_cycle::DirectLaunchFrame launch;
    business_read_cycle::LaunchPreparedFrame prepared;
    business_read_cycle::PostReadGate gate;
};
enum class FrameRoute:std::uint32_t {
    submitted=0x694cf,
    //69458..694CF completed, including geometry-worker join/resource release.
    peripheral_cleaned=0x69458,
    remote_owner_requires_teardown=0xffffffff
};
struct FrameInputs {
    const memory::Refresh& refresh;
    business_read_cycle::geometry::GeometryTransform transform;
};
}
