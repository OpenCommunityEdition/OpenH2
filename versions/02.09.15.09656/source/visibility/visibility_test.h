#ifndef __VISIBILITY_TEST_H__
#define __VISIBILITY_TEST_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

/* What the tests of a volume return. */
enum
{
	_visibility_none = 0,
	_visibility_partial,
	_visibility_complete
};

/* ---------- forward declarations */

union real_point3d;
union real_rectangle3d;
struct visibility_volume;

/* ---------- prototypes */

long visibility_volume_test_point(visibility_volume const *volume, real_point3d const *point);
long visibility_volume_test_sphere(visibility_volume const *volume, real_point3d const *point, real radius);
long visibility_volume_test_box(visibility_volume const *volume, real_rectangle3d const *bounds, bool test_frustum_against_cube);
long visibility_volume_test_triangle(visibility_volume const *volume, real_point3d const *p0, real_point3d const *p1, real_point3d const *p2);

#endif // __VISIBILITY_TEST_H__
