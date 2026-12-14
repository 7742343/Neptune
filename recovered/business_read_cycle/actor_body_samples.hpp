#pragma once
#include "actor_body_primitives.hpp"
#include "actor_visibility.hpp"
namespace neptune::business_read_cycle {
struct BodySamples {
    std::array<BodyVector,8> world;
    std::array<draw::Point,8> screen;
    std::array<std::uint8_t,8> projected;
};
void sample_body_capsule(const BodyVector&,const BodyVector&,float,const BodyVector& observer,BodySamples&,const ActorBodyProjectionContext&); //471CC
void sample_body_quad(const BodyVector&,const BodyVector&,const BodyVector&,const BodyVector&,BodySamples&,const ActorBodyProjectionContext&); //4768C
void split_body_polygon(const BodyVector*,const draw::Point*,const std::uint8_t* projected,const std::uint8_t* visible,std::int32_t,float,BodyPolygon&,ActorVisibilityContext&); //3E220
void occlude_body_polygon(const BodyVector*,const draw::Point*,const std::uint8_t*,std::int32_t,float,const BodyVector& observer,BodyPolygon&,ActorVisibilityContext&); //3EC5C
}
