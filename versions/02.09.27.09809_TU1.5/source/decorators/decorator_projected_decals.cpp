/* ---------- headers */

#include "cseries/cseries.h"
#include "decorators/decorator_projected_decals.h"
#include "decorators/decorators.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

#include <stddef.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\decorators\\decorator_projected_decals.cpp"

/* ---------- public code */

void decorator_build_decal_bounding_volume(s_decorator_projected_decal const &decal, real_matrix4x3 *transform, real_rectangle3d *bounds)
{
	match_assert(THIS_FILE, 132, transform);
	match_assert(THIS_FILE, 133, bounds);

	bounds->x0 = -decal.extents.i;
	bounds->x1 = decal.extents.i;
	bounds->y0 = -decal.extents.j;
	bounds->y1 = decal.extents.j;
	bounds->z0 = -decal.extents.k;
	bounds->z1 = decal.extents.k;

	cross_product3d(&decal.left, &decal.up, &transform->forward);
	transform->left = decal.left;
	transform->up = decal.up;
	transform->position = decal.position;
	transform->scale = 1.0f;
}

s_decorator_projected_decal const &c_decorator_placement_definition::get_projected_decal(long decal_index) const
{
	return *TAG_BLOCK_GET_ELEMENT(&m_decals, decal_index, s_decorator_projected_decal);
}

long c_decorator_placement_definition::get_decal_block_offset()
{
	return offsetof(c_decorator_placement_definition, m_decals);
}
