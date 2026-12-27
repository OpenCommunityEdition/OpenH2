/* ---------- headers */

#include "cseries/cseries.h"
#include "decorators/decorator_projected_decals.h"
#include "decorators/decorators.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

#include <stddef.h>

/* ---------- constants */

#define THIS_FILE "..\\decorators\\decorator_projected_decals.cpp"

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

#ifdef TAG_BUILD

long c_decorator_placement_definition::add_projected_decal(s_decorator_projected_decal const &decal)
{
	long decal_index = tag_block_add_element(&m_decals);

	set_projected_decal(decal, decal_index);

	return decal_index;
}

void c_decorator_placement_definition::set_projected_decal(
	s_decorator_projected_decal const &decal,
	long decal_index)
{
	s_decorator_projected_decal *element = TAG_BLOCK_GET_ELEMENT(&m_decals, decal_index, s_decorator_projected_decal);
	s_decorator_projected_decal new_decal = decal;
	long cell_index = get_cell(decal.position);
	c_decorator_cell_collection &collection = get_decorator_collection(cell_index);

	choose_projected_decal_permutation(new_decal);
	new_decal.previous_position = new_decal.position;
	*element = new_decal;

	if (collection.m_decorator_cache_block_index == NONE)
	{
		collection.m_decorator_cache_block_index = (short)add_cache_block();
	}

	long group_index = collection.get_group(*this, (char)new_decal.decorator_set_index, new_decal.class_index, new_decal.permutation_index, false);

	get_decorator_group(group_index).m_decorator_cache_block_index = collection.m_decorator_cache_block_index;
	build_cache_block(
		collection.m_decorator_cache_block_index,
		real_to_long_floor(decal.position.x * k_decorator_block_inverse_size),
		real_to_long_floor(decal.position.y * k_decorator_block_inverse_size),
		real_to_long_floor(decal.position.z * k_decorator_block_inverse_size));
}

void c_decorator_placement_definition::update_projected_decal(
	s_decorator_projected_decal const &decal,
	long decal_index)
{
	s_decorator_projected_decal *element = TAG_BLOCK_GET_ELEMENT(&m_decals, decal_index, s_decorator_projected_decal);
	long previous_collection_index = get_cell(decal.previous_position);
	long collection_index = get_cell(decal.position);
	c_decorator_cell_collection &previous_collection = get_decorator_collection(previous_collection_index);
	c_decorator_cell_collection &collection = get_decorator_collection(collection_index);

	if (collection.m_decorator_cache_block_index == NONE)
	{
		collection.m_decorator_cache_block_index = (short)add_cache_block();
	}

	if (previous_collection_index != collection_index ||
		element->decorator_set_index != decal.decorator_set_index ||
		element->class_index != decal.class_index ||
		element->permutation_index != decal.permutation_index)
	{
		long group_index = collection.get_group(*this, (char)decal.decorator_set_index, decal.class_index, decal.permutation_index, false);

		get_decorator_group(group_index).m_decorator_cache_block_index = collection.m_decorator_cache_block_index;
	}

	*element = decal;

	if (collection_index != previous_collection_index)
	{
		if (previous_collection.m_decorator_cache_block_index == NONE)
		{
			previous_collection.m_decorator_cache_block_index = (short)add_cache_block();
		}
		build_cache_block(
			previous_collection.m_decorator_cache_block_index,
			real_to_long_floor(decal.previous_position.x * k_decorator_block_inverse_size),
			real_to_long_floor(decal.previous_position.y * k_decorator_block_inverse_size),
			real_to_long_floor(decal.previous_position.z * k_decorator_block_inverse_size));
	}

	element->previous_position = decal.position;
	build_cache_block(
		collection.m_decorator_cache_block_index,
		real_to_long_floor(decal.position.x * k_decorator_block_inverse_size),
		real_to_long_floor(decal.position.y * k_decorator_block_inverse_size),
		real_to_long_floor(decal.position.z * k_decorator_block_inverse_size));
}

void c_decorator_placement_definition::delete_projected_decal(long decal_index)
{
	s_decorator_projected_decal const *element = TAG_BLOCK_GET_ELEMENT(&m_decals, decal_index, s_decorator_projected_decal);
	real_point3d position = element->position;
	long cell_index = get_cell(position);
	c_decorator_cell_collection &collection = get_decorator_collection(cell_index);

	tag_block_delete_element(&m_decals, decal_index);

	if (collection.m_decorator_cache_block_index == NONE)
	{
		collection.m_decorator_cache_block_index = (short)add_cache_block();
	}
	build_cache_block(
		collection.m_decorator_cache_block_index,
		real_to_long_floor(position.x * k_decorator_block_inverse_size),
		real_to_long_floor(position.y * k_decorator_block_inverse_size),
		real_to_long_floor(position.z * k_decorator_block_inverse_size));
}

#endif
