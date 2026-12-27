#ifndef __CONNECTED_GEOMETRY_CONVEYOR_SURFACE_BUILDER_H__
#define __CONNECTED_GEOMETRY_CONVEYOR_SURFACE_BUILDER_H__
#pragma once

/* ---------- headers */

#include "tool/geometry/connected_geometry/connected_geometry.h"

/* ---------- types */

class connected_conveyor_surface_builder
{
public:
	connected_conveyor_surface_builder(connected_geometry *geometry);

	bool build(void);

private:
	connected_geometry *geometry;
};

#endif // __CONNECTED_GEOMETRY_CONVEYOR_SURFACE_BUILDER_H__
