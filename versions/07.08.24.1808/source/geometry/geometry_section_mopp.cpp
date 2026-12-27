/* ---------- headers */

#include "cseries/cseries.h"
#include "geometry/geometry_definitions_new.h"
#include "geometry/geometry_section_mopp.h"
#include "math/real_math.h"
#include "physics/havok_shape_collection.h"
#include "physics/havok_utilities.h"
#include "tag_files/tag_groups.h"

#include <hkbase/hkBase.h>
#include <hkcollide2/hkCollide2.h>
#include <hkcollide2/algorithms/util/hkAabbUtil.h>
#include <hkcollide2/shape/triangle/hkTriangleShape.h>

/* ---------- constants */

#define THIS_FILE "..\\geometry\\geometry_section_mopp.cpp"

/* ---------- public code */

c_geometry_section_shape::c_geometry_section_shape(geometry_section *section, geometry_section_info const *section_info, e_geometry_section_shape_type type) :
	hkShapeCollection(),
	m_section(section),
	m_section_info(section_info),
	m_type(type)
{
}

c_geometry_section_subpart_shape::c_geometry_section_subpart_shape(geometry_section *section, geometry_section_info const *section_info, long index) :
	c_geometry_section_shape(section, section_info, _geometry_section_shape_type_subpart),
	m_index(index)
{
}

c_geometry_section_part_shape::c_geometry_section_part_shape(geometry_section *section, geometry_section_info const *section_info, long index) :
	c_geometry_section_shape(section, section_info, _geometry_section_shape_type_part),
	m_index(index)
{
}

c_geometry_section_part_subpart_shape::c_geometry_section_part_subpart_shape(geometry_section *section, geometry_section_info const *section_info, long index) :
	c_geometry_section_shape(section, section_info, _geometry_section_shape_type_subpart),
	m_index(index)
{
}

void c_geometry_section_shape::getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const
{
	hkVector4 center;
	hkVector4 half_extent;
	real_rectangle3d bounds = *global_null_rectangle3d;

	for (long part_index = 0; part_index < m_section->parts.count; part_index++)
	{
		geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&m_section->parts, part_index, geometry_part);

		real_rectangle3d_enclose_rectangle(&bounds, &part->bounds);
	}

	center.set((bounds.x0 + bounds.x1) * 0.5f, (bounds.y0 + bounds.y1) * 0.5f, (bounds.z0 + bounds.z1) * 0.5f);
	half_extent.set((bounds.x1 - bounds.x0) * 0.5f, (bounds.y1 - bounds.y0) * 0.5f, (bounds.z1 - bounds.z0) * 0.5f);
	match_assert(THIS_FILE, 45, IN_RANGE(half_extent(_x), _real_epsilon, 10000.0f));
	match_assert(THIS_FILE, 46, IN_RANGE(half_extent(_y), _real_epsilon, 10000.0f));
	match_assert(THIS_FILE, 47, IN_RANGE(half_extent(_z), _real_epsilon, 10000.0f));

	hkAabbUtil::calcAabb(local_to_world, half_extent, center, tolerance, out);
}

int c_geometry_section_shape::getNumChildShapes() const
{
	match_assert(THIS_FILE, 55, m_type>=0 && m_type<k_number_of_geometry_section_shape_types);

	if (m_type == _geometry_section_shape_type_subpart)
	{
		match_assert(THIS_FILE, 58, m_section->subparts.count>0);
		return m_section->subparts.count;
	}
	else
	{
		match_assert(THIS_FILE, 63, m_type==_geometry_section_shape_type_part);
		match_assert(THIS_FILE, 64, m_section->parts.count>0);
		return m_section->parts.count;
	}
}

hkShape const *c_geometry_section_shape::getChildShape(hkShapeKey key, AllocBuffer &buffer) const
{
	match_assert(THIS_FILE, 91, m_type>=0 && m_type<k_number_of_geometry_section_shape_types);

	if (m_type == _geometry_section_shape_type_subpart)
	{
		return new (buffer) c_geometry_section_subpart_shape(m_section, m_section_info, key);
	}
	else
	{
		match_assert(THIS_FILE, 98, m_type==_geometry_section_shape_type_part);
		return new (buffer) c_geometry_section_part_shape(m_section, m_section_info, key);
	}
}

void c_geometry_section_subpart_shape::getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const
{
	hkVector4 center;
	hkVector4 half_extent;
	geometry_subpart const *subpart = TAG_BLOCK_GET_ELEMENT(&m_section->subparts, m_index, geometry_subpart);
	match_assert(THIS_FILE, 121, subpart);
	geometry_visibility const *visibility = TAG_BLOCK_GET_ELEMENT(&m_section->visibility_bounds, subpart->visibility_bounds_index, geometry_visibility);
	match_assert(THIS_FILE, 123, visibility);

	center.set(visibility->position.x, visibility->position.y, visibility->position.z);
	half_extent.set(visibility->radius, visibility->radius, visibility->radius);
	match_assert(THIS_FILE, 128, IN_RANGE(half_extent(_x), _real_epsilon, 10000.0f));
	match_assert(THIS_FILE, 129, IN_RANGE(half_extent(_y), _real_epsilon, 10000.0f));
	match_assert(THIS_FILE, 130, IN_RANGE(half_extent(_z), _real_epsilon, 10000.0f));

	hkAabbUtil::calcAabb(local_to_world, half_extent, center, tolerance, out);
}

int c_geometry_section_subpart_shape::getNumChildShapes() const
{
	geometry_subpart const *subpart = TAG_BLOCK_GET_ELEMENT(&m_section->subparts, m_index, geometry_subpart);

	match_assert(THIS_FILE, 139, subpart);
	match_assert(THIS_FILE, 140, subpart->indices_length>0);

	return subpart->indices_length / 3;
}

hkShape const *c_geometry_section_subpart_shape::getChildShape(hkShapeKey key, AllocBuffer &buffer) const
{
	geometry_subpart const *subpart = TAG_BLOCK_GET_ELEMENT(&m_section->subparts, m_index, geometry_subpart);
	match_assert(THIS_FILE, 167, subpart);

	word starting_index = (word)(subpart->indices_start_index + 3 * key);
	word const *indices;
	word triangle_indices[3];

	match_assert(THIS_FILE, 169, starting_index>=0 && starting_index<m_section->indices.count-2);
	indices = (word const *)tag_block_get_address(&m_section->indices);
	triangle_indices[0] = indices[starting_index];
	triangle_indices[1] = indices[starting_index + 1];
	triangle_indices[2] = indices[starting_index + 2];

	hkVector4 points[3];

	for (long vertex_index = 0; vertex_index < 3; vertex_index++)
	{
		geometry_vertex const *raw_vertex = TAG_BLOCK_GET_ELEMENT(&m_section->raw_vertices, triangle_indices[vertex_index], geometry_vertex);
		match_assert(THIS_FILE, 199, raw_vertex);
		real_point3d const *vertex = &raw_vertex->point.position;

		match_assert_valid_real_point3d(THIS_FILE, 202, vertex);
		match_assert(THIS_FILE, 204, IN_RANGE(vertex->x, -10000.f, 10000.0f));
		match_assert(THIS_FILE, 205, IN_RANGE(vertex->y, -10000.f, 10000.0f));
		match_assert(THIS_FILE, 206, IN_RANGE(vertex->z, -10000.f, 10000.0f));

		points[vertex_index].set(vertex->x, vertex->y, vertex->z);
	}

	return new (buffer) hkTriangleShape(points[0], points[1], points[2]);
}

void c_geometry_section_part_shape::getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const
{
	hkVector4 center;
	hkVector4 half_extent;
	geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&m_section->parts, m_index, geometry_part);

	match_assert(THIS_FILE, 233, part);
	center.set(part->position.x, part->position.y, part->position.z);

	/* This is the center of the bounds, not their extent, but it is what the original has. */
	half_extent.set(
		(part->bounds.x1 - part->bounds.x0) * 0.5f + part->bounds.x0,
		(part->bounds.y1 - part->bounds.y0) * 0.5f + part->bounds.y0,
		(part->bounds.z1 - part->bounds.z0) * 0.5f + part->bounds.z0);
	match_assert(THIS_FILE, 240, IN_RANGE(half_extent(_x), _real_epsilon, 10000.0f));
	match_assert(THIS_FILE, 241, IN_RANGE(half_extent(_y), _real_epsilon, 10000.0f));
	match_assert(THIS_FILE, 242, IN_RANGE(half_extent(_z), _real_epsilon, 10000.0f));

	hkAabbUtil::calcAabb(local_to_world, half_extent, center, tolerance, out);
}

int c_geometry_section_part_shape::getNumChildShapes() const
{
	geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&m_section->parts, m_index, geometry_part);

	match_assert(THIS_FILE, 251, part);
	match_assert(THIS_FILE, 252, part->indices_length>0);

	return part->indices_length / 3;
}

hkShape const *c_geometry_section_part_shape::getChildShape(hkShapeKey key, AllocBuffer &buffer) const
{
	geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&m_section->parts, m_index, geometry_part);
	match_assert(THIS_FILE, 279, part);

	word starting_index = (word)(part->indices_start_index + 3 * key);
	word const *indices;
	word triangle_indices[3];

	match_assert(THIS_FILE, 281, starting_index>=0 && starting_index<m_section->indices.count-2);
	indices = (word const *)tag_block_get_address(&m_section->indices);
	triangle_indices[0] = indices[starting_index];
	triangle_indices[1] = indices[starting_index + 1];
	triangle_indices[2] = indices[starting_index + 2];

	hkVector4 points[3];

	for (long vertex_index = 0; vertex_index < 3; vertex_index++)
	{
		geometry_vertex const *raw_vertex = TAG_BLOCK_GET_ELEMENT(&m_section->raw_vertices, triangle_indices[vertex_index], geometry_vertex);
		match_assert(THIS_FILE, 311, raw_vertex);
		real_point3d const *vertex = &raw_vertex->point.position;

		match_assert_valid_real_point3d(THIS_FILE, 314, vertex);
		match_assert(THIS_FILE, 316, IN_RANGE(vertex->x, -10000.f, 10000.0f));
		match_assert(THIS_FILE, 317, IN_RANGE(vertex->y, -10000.f, 10000.0f));
		match_assert(THIS_FILE, 318, IN_RANGE(vertex->z, -10000.f, 10000.0f));

		points[vertex_index].set(vertex->x, vertex->y, vertex->z);
	}

	return new (buffer) hkTriangleShape(points[0], points[1], points[2]);
}

void c_geometry_section_part_subpart_shape::getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const
{
	hkVector4 center;
	hkVector4 half_extent;
	geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&m_section->parts, m_index, geometry_part);

	match_assert(THIS_FILE, 345, part);
	center.set(part->position.x, part->position.y, part->position.z);

	/* This is the center of the bounds, not their extent, but it is what the original has. */
	half_extent.set(
		(part->bounds.x1 - part->bounds.x0) * 0.5f + part->bounds.x0,
		(part->bounds.y1 - part->bounds.y0) * 0.5f + part->bounds.y0,
		(part->bounds.z1 - part->bounds.z0) * 0.5f + part->bounds.z0);
	match_assert(THIS_FILE, 352, IN_RANGE(half_extent(_x), _real_epsilon, 10000.0f));
	match_assert(THIS_FILE, 353, IN_RANGE(half_extent(_y), _real_epsilon, 10000.0f));
	match_assert(THIS_FILE, 354, IN_RANGE(half_extent(_z), _real_epsilon, 10000.0f));

	hkAabbUtil::calcAabb(local_to_world, half_extent, center, tolerance, out);
}

int c_geometry_section_part_subpart_shape::getNumChildShapes() const
{
	geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&m_section->parts, m_index, geometry_part);

	match_assert(THIS_FILE, 363, part);

	return part->subpart_count;
}

hkShape const *c_geometry_section_part_subpart_shape::getChildShape(hkShapeKey key, AllocBuffer &buffer) const
{
	geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&m_section->parts, m_index, geometry_part);

	match_assert(THIS_FILE, 393, part);

	return new (buffer) c_geometry_section_subpart_shape(m_section, m_section_info, key + part->first_subpart_index);
}
