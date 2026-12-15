#pragma once
#include "shapes.hpp"
#include "../text_geometry/probe_support.hpp"

struct ShapeInputs {
    geometry_test::Inputs base;
    neptune::geometry::LineTextures* lines;
};
static_assert(sizeof(ShapeInputs) == 104 && offsetof(ShapeInputs, lines) == 96);
