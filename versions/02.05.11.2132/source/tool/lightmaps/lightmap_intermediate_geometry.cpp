/* ---------- headers */

#include "cseries/cseries.h"
#include "tool/lightmaps/lightmap_intermediate_geometry.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cseries/progress.h"
#include "cseries/sort.h"
#include "cseries/track_memory.h"
#include "geometry/geometry_definitions_new.h"
#include "math/real_math.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include <map>
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "lightmaps\\lightmap_intermediate_geometry.cpp"

#define MINIMUM_SHARED_EDGE_NORMAL_DOT_PRODUCT 0.707f

/* ---------- types */

struct s_add_part_data
{
	tag_block const *raw_vertices;
	real_vector2d bitmap_size;
	long material_index;
	long part_index;
	long section_index;
	long solid_triangle_count;

	/* the edges that start at a vertex */
	std::map<long, std::vector<long> > edge_indices;

	/* the intermediate vertex of each raw vertex */
	std::vector<long> vertex_indices;
};

/* ---------- code */

static bool geometry_part_is_solid(geometry_part const *part)
{
	return part->type == _geometry_part_type_opaque_shadow_casting || part->type == _geometry_part_type_opaque_non_shadowing;
}

static void material_get_bitmap_size(geometry_material const *material, real_vector2d *size)
{
	long bitmap_group_index = geometry_material_get_diffuse_map_index(material);

	set_real_vector2d(size, 128.0f, 128.0f);
	if (bitmap_group_index != NONE && bitmap_group_get(bitmap_group_index)->bitmaps.count > 0)
	{
		bitmap_data *bitmap = bitmap_group_try_and_get_bitmap(bitmap_group_index, 0);

		if (bitmap)
		{
			set_real_vector2d(size, bitmap->width, bitmap->height);
		}
	}
}

static real edge_get_length(c_lightmap_intermediate_edge const *edge, std::vector<c_lightmap_intermediate_vertex> const &vertices)
{
	return distance3d(&vertices[edge->m_vertex_indices[0]].m_position, &vertices[edge->m_vertex_indices[1]].m_position);
}

c_lightmap_intermediate_geometry::c_lightmap_intermediate_geometry(void)
{
	m_materials = NULL;
	m_maximum_section_index = NONE;
}

bool c_lightmap_intermediate_geometry::add_materials(tag_block const *materials)
{
	m_materials = materials;

	return materials != NULL;
}

bool c_lightmap_intermediate_geometry::finish_building(tag_block *errors, long object_index)
{
	m_object_index = object_index;
	resolve_non_manifold_edges();
	find_shared_edges();
	construct_designators();
	compute_validity();

	return true;
}

bool c_lightmap_intermediate_geometry::get_bounds(real_rectangle3d *bounds)
{
	long vertex_count = m_vertices.size();

	*bounds = *global_null_rectangle3d;
	for (long vertex_index = 0; vertex_index < vertex_count; vertex_index++)
	{
		real_rectangle3d_enclose_point(bounds, &m_vertices[vertex_index].m_position);
	}

	return vertex_count > 0;
}

real c_lightmap_intermediate_geometry::get_triangle_lightmap_scale(long triangle_index)
{
	real scale = 1.0f;

	if (triangle_index >= 0 && triangle_index < m_triangles.size())
	{
		long material_index = m_triangles[triangle_index].m_material_index;

		if (material_index >= 0 && material_index < m_materials->count)
		{
			scale = geometry_material_get_lightmap_resolution_scale(TAG_BLOCK_GET_ELEMENT(m_materials, material_index, geometry_material const));
		}
	}

	return scale;
}

void c_lightmap_intermediate_geometry::resolve_non_manifold_edges(void)
{
	long edge_count = m_edges.size();

	for (long edge_index = 0; edge_index < edge_count; edge_index++)
	{
		c_lightmap_intermediate_edge *edge = &m_edges[edge_index];

		while (edge->m_triangle_index_count > k_sides_per_edge_count)
		{
			long new_edge_index = m_edges.size();
			c_lightmap_intermediate_edge new_edge(edge->m_vertex_indices[0], edge->m_vertex_indices[1]);
			long triangle_index = edge->remove_triangle_num(0);
			real_vector3d index0_normal = m_triangles[triangle_index].m_plane.n;
			long paired_triangle_num = NONE;

			for (long triangle_num = 0; triangle_num < edge->m_triangle_index_count; triangle_num++)
			{
				real_vector3d triangle_normal = m_triangles[edge->m_triangle_indices[triangle_num]].m_plane.n;

				if (dot_product3d(&triangle_normal, &index0_normal) > -1.1f)
				{
					paired_triangle_num = triangle_num;
				}
			}
			match_assert(THIS_FILE, 153, paired_triangle_num!=NONE);

			long paired_triangle_index = edge->remove_triangle_num(paired_triangle_num);

			new_edge.add_triangle_index(triangle_index);
			new_edge.add_triangle_index(paired_triangle_index);
			m_triangles[triangle_index].replace_edge_index(edge_index, new_edge_index);
			m_triangles[paired_triangle_index].replace_edge_index(edge_index, new_edge_index);
			m_edges.push_back(new_edge);
		}

		if (edge->m_triangle_index_count == 1)
		{
			edge->m_triangle_indices[1] = NONE;
		}
	}
}

static long compare_edges_full(long edge_index0, long edge_index1, c_lightmap_intermediate_geometry const *geometry)
{
	c_lightmap_intermediate_edge const *edge0 = &geometry->m_edges[edge_index0];
	c_lightmap_intermediate_edge const *edge1 = &geometry->m_edges[edge_index1];
	long key_a[3];
	long key_b[3];

	/* does not depend on the direction of the edges */
	for (long component_index = 0; component_index < 3; component_index++)
	{
		key_a[component_index] = ((long const *)&geometry->m_vertices[edge0->m_vertex_indices[0]].m_position)[component_index]
			^ ((long const *)&geometry->m_vertices[edge0->m_vertex_indices[1]].m_position)[component_index];
		key_b[component_index] = ((long const *)&geometry->m_vertices[edge1->m_vertex_indices[0]].m_position)[component_index]
			^ ((long const *)&geometry->m_vertices[edge1->m_vertex_indices[1]].m_position)[component_index];
	}

	return csmemcmp(key_a, key_b, sizeof(key_a));
}

static bool compare_edges(void const *a, void const *b, void const *compare_data)
{
	long edge_index0 = *(long const *)a;
	long edge_index1 = *(long const *)b;

	return compare_edges_full(edge_index0, edge_index1, (c_lightmap_intermediate_geometry const *)compare_data) < 0;
}

void c_lightmap_intermediate_geometry::find_shared_edges(void)
{
	if (m_maximum_section_index != NONE)
	{
		long edge_count = m_edges.size();
		std::vector<long> edge_indices(edge_count);

		for (long unsorted_index = 0; unsorted_index < edge_count; unsorted_index++)
		{
			edge_indices[unsorted_index] = unsorted_index;
		}
		qsort_elements(&edge_indices[0], edge_count, sizeof(long), compare_edges, this);

		progress_new("building shared edges");
		for (long index = 0; index < edge_count; index++)
		{
			long edge_index = edge_indices[index];
			c_lightmap_intermediate_edge *edge = &m_edges[edge_index];
			long material_index = m_triangles[edge->m_triangle_indices[0]].m_material_index;

			progress_update(index, edge_count);
			if (edge->m_shared_edge_index == NONE && edge->m_triangle_indices[1] == NONE)
			{
				long side = get_filled_triangle_side(edge_index, edge->m_triangle_indices[0]);

				for (long other_index = index + 1; other_index < edge_count; other_index++)
				{
					long other_edge_index = edge_indices[other_index];
					c_lightmap_intermediate_edge *other_edge = &m_edges[other_edge_index];
					long other_material_index = m_triangles[other_edge->m_triangle_indices[0]].m_material_index;

					if (compare_edges_full(edge_index, other_edge_index, this) != 0)
					{
						break;
					}

					if (material_index == other_material_index && other_edge->m_shared_edge_index == NONE && other_edge->m_triangle_indices[1] == NONE)
					{
						bool shared = false;
						long other_side = get_filled_triangle_side(other_edge_index, other_edge->m_triangle_indices[0]);

						if (csmemcmp(&m_vertices.begin()[edge->m_vertex_indices[0]].m_position, &m_vertices.begin()[other_edge->m_vertex_indices[0]].m_position, sizeof(real_point3d)) == 0
							&& csmemcmp(&m_vertices.begin()[edge->m_vertex_indices[1]].m_position, &m_vertices.begin()[other_edge->m_vertex_indices[1]].m_position, sizeof(real_point3d)) == 0
							&& csmemcmp(&m_vertices.begin()[edge->m_vertex_indices[0]].m_texcoord, &m_vertices.begin()[other_edge->m_vertex_indices[0]].m_texcoord, sizeof(real_point2d)) == 0
							&& csmemcmp(&m_vertices.begin()[edge->m_vertex_indices[1]].m_texcoord, &m_vertices.begin()[other_edge->m_vertex_indices[1]].m_texcoord, sizeof(real_point2d)) == 0
							&& dot_product3d(&m_vertices.begin()[edge->m_vertex_indices[0]].m_normal, &m_vertices.begin()[other_edge->m_vertex_indices[0]].m_normal) > MINIMUM_SHARED_EDGE_NORMAL_DOT_PRODUCT
							&& dot_product3d(&m_vertices.begin()[edge->m_vertex_indices[1]].m_normal, &m_vertices.begin()[other_edge->m_vertex_indices[1]].m_normal) > MINIMUM_SHARED_EDGE_NORMAL_DOT_PRODUCT
							&& side != other_side)
						{
							shared = true;
						}
						else if (csmemcmp(&m_vertices.begin()[edge->m_vertex_indices[0]].m_position, &m_vertices.begin()[other_edge->m_vertex_indices[1]].m_position, sizeof(real_point3d)) == 0
							&& csmemcmp(&m_vertices.begin()[edge->m_vertex_indices[1]].m_position, &m_vertices.begin()[other_edge->m_vertex_indices[0]].m_position, sizeof(real_point3d)) == 0
							&& csmemcmp(&m_vertices.begin()[edge->m_vertex_indices[0]].m_texcoord, &m_vertices.begin()[other_edge->m_vertex_indices[1]].m_texcoord, sizeof(real_point2d)) == 0
							&& csmemcmp(&m_vertices.begin()[edge->m_vertex_indices[1]].m_texcoord, &m_vertices.begin()[other_edge->m_vertex_indices[0]].m_texcoord, sizeof(real_point2d)) == 0
							&& dot_product3d(&m_vertices.begin()[edge->m_vertex_indices[0]].m_normal, &m_vertices.begin()[other_edge->m_vertex_indices[1]].m_normal) > MINIMUM_SHARED_EDGE_NORMAL_DOT_PRODUCT
							&& dot_product3d(&m_vertices.begin()[edge->m_vertex_indices[1]].m_normal, &m_vertices.begin()[other_edge->m_vertex_indices[0]].m_normal) > MINIMUM_SHARED_EDGE_NORMAL_DOT_PRODUCT
							&& side == other_side)
						{
							std::swap(other_edge->m_vertex_indices[0], other_edge->m_vertex_indices[1]);
							shared = true;
						}

						if (shared)
						{
							edge->m_shared_edge_index = other_edge_index;
							other_edge->m_shared_edge_index = edge_index;
							break;
						}
					}
				}
			}
		}
		progress_done();
	}
}

void c_lightmap_intermediate_geometry::construct_designators(void)
{
	long triangle_count = m_triangles.size();

	for (long triangle_index = 0; triangle_index < triangle_count; triangle_index++)
	{
		c_lightmap_intermediate_triangle *triangle = &m_triangles[triangle_index];

		for (long side_index = 0; side_index < k_vertices_per_triangle_count; side_index++)
		{
			long edge_index = triangle->m_edge_indices[side_index];
			match_assert(THIS_FILE, 320, edge_index!=NONE);

			c_lightmap_intermediate_edge *edge = &m_edges[edge_index];
			bool edge_side;

			if (edge->m_vertex_indices[0] == triangle->m_vertex_indices[side_index] && edge->m_vertex_indices[1] == triangle->m_vertex_indices[(side_index + 1) % k_vertices_per_triangle_count])
			{
				edge_side = false;
			}
			else
			{
				match_assert(THIS_FILE, 331, edge->m_vertex_indices[1]==triangle->m_vertex_indices[side_index] && edge->m_vertex_indices[0]==triangle->m_vertex_indices[(side_index+1)%k_vertices_per_triangle_count]);
				edge_side = true;
			}

			triangle->m_edge_designators[side_index] = TRIANGLE_EDGE_DESIGNATOR_BUILD(edge_index, edge_side);
			edge->add_triangle_designator(triangle_index, side_index, edge_side);
		}
	}
}

void c_lightmap_intermediate_geometry::compute_validity(void)
{
	long triangle_count = m_triangles.size();

	for (long triangle_index = 0; triangle_index < triangle_count; triangle_index++)
	{
		c_lightmap_intermediate_triangle *triangle = &m_triangles[triangle_index];

		for (long side_index = 0; side_index < k_vertices_per_triangle_count; side_index++)
		{
			long edge_index = triangle->m_edge_indices[side_index];
			match_assert(THIS_FILE, 361, edge_index!=NONE);

			c_lightmap_intermediate_edge *edge = &m_edges[edge_index];

			if (distance3d(&m_vertices[edge->m_vertex_indices[0]].m_position, &m_vertices[edge->m_vertex_indices[1]].m_position) == 0.0f)
			{
				triangle->m_valid = false;
				printf("degenerate triangle found\n");
				break;
			}
		}
	}
}

long c_lightmap_intermediate_geometry::get_filled_triangle_side(long edge_index, long triangle_index)
{
	c_lightmap_intermediate_triangle *triangle = &m_triangles[triangle_index];
	long triangle_side = NONE;

	for (long side_index = 0; side_index < k_vertices_per_triangle_count; side_index++)
	{
		if (triangle->m_edge_indices[side_index] == edge_index)
		{
			match_assert(THIS_FILE, 394, edge_index!=NONE);

			c_lightmap_intermediate_edge *edge = &m_edges[edge_index];
			bool edge_side;

			if (edge->m_vertex_indices[0] == triangle->m_vertex_indices[side_index] && edge->m_vertex_indices[1] == triangle->m_vertex_indices[(side_index + 1) % k_vertices_per_triangle_count])
			{
				edge_side = false;
			}
			else
			{
				match_assert(THIS_FILE, 405, edge->m_vertex_indices[1]==triangle->m_vertex_indices[side_index] && edge->m_vertex_indices[0]==triangle->m_vertex_indices[(side_index+1)%k_vertices_per_triangle_count]);
				edge_side = true;
			}

			triangle_side = edge_side ? 1 : 0;
			break;
		}
	}
	match_assert(THIS_FILE, 415, triangle_side!=NONE);

	return triangle_side;
}

bool c_lightmap_intermediate_geometry::add_section(geometry_section const *section, long section_index, real_matrix4x3 const *transform)
{
	bool result = false;
	long solid_triangle_count = 0;
	long previous_part_triangles = 0;

	match_assert(THIS_FILE, 438, m_materials);
	match_assert(THIS_FILE, 439, transform);

	m_maximum_section_index = MAX(section_index, m_maximum_section_index);
	m_transform = *transform;

	std::vector<bool> section_vertices_referenced_bitvector(section->raw_vertices.count, false);

	for (long part_index = 0; part_index < section->parts.count; part_index++)
	{
		geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&section->parts, part_index, geometry_part const);
		long material_index = part->material_index;
		geometry_material const *material = TAG_BLOCK_GET_ELEMENT(m_materials, material_index, geometry_material const);

		if (geometry_part_is_solid(part))
		{
			s_add_part_data data;
			word const *strip_indices = TAG_BLOCK_GET_ELEMENT(&section->strip_indices, part->strip_start_index, word const);
			match_assert(THIS_FILE, 459, solid_triangle_count==previous_part_triangles);

			real_vector2d material_size;
			material_get_bitmap_size(material, &material_size);
			match_assert(THIS_FILE, 463, section->raw_vertices.count>0);

			data.vertex_indices.resize(section->raw_vertices.count, NONE);
			data.material_index = material_index;
			data.part_index = part_index;
			data.raw_vertices = &section->raw_vertices;
			data.bitmap_size = material_size;
			data.section_index = section_index;
			data.solid_triangle_count = solid_triangle_count;
			result = result || part->indices_length > 0;

			for (long strip_index = 0; strip_index < part->indices_length; strip_index++)
			{
				long vertex_index = strip_indices[strip_index];

				add_vertex(&data, vertex_index);
				if (strip_index >= 2)
				{
					word const *triangle_indices = &strip_indices[strip_index - 2];

					if (triangle_indices[0] != triangle_indices[1] && triangle_indices[1] != triangle_indices[2] && triangle_indices[2] != triangle_indices[0])
					{
						bool flip = (strip_index & 1) != 0;

						add_triangle(&data, strip_index, flip ? triangle_indices[1] : triangle_indices[0], flip ? triangle_indices[0] : triangle_indices[1], triangle_indices[2]);
					}
				}
			}

			solid_triangle_count = data.solid_triangle_count;
			previous_part_triangles += part->triangle_count;
		}
	}

	return result;
}

void c_lightmap_intermediate_geometry::add_vertex(s_add_part_data *data, long raw_vertex_index)
{
	if (data->vertex_indices[raw_vertex_index] == NONE)
	{
		long vertex_index = m_vertices.size();
		c_lightmap_intermediate_vertex new_mesh_vertex;

		new_mesh_vertex.m_material_index = data->material_index;
		new_mesh_vertex.m_part_index = data->part_index;
		new_mesh_vertex.m_section_index = data->section_index;
		new_mesh_vertex.m_section_vertex_index = raw_vertex_index;
		matrix4x3_transform_point(&m_transform, &TAG_BLOCK_GET_ELEMENT(data->raw_vertices, raw_vertex_index, geometry_vertex const)->position, &new_mesh_vertex.m_position);
		matrix4x3_transform_vector(&m_transform, &TAG_BLOCK_GET_ELEMENT(data->raw_vertices, raw_vertex_index, geometry_vertex const)->normal, &new_mesh_vertex.m_normal);
		new_mesh_vertex.m_texcoord = TAG_BLOCK_GET_ELEMENT(data->raw_vertices, raw_vertex_index, geometry_vertex const)->texcoord;
		new_mesh_vertex.m_texcoord.x *= data->bitmap_size.i;
		new_mesh_vertex.m_texcoord.y *= data->bitmap_size.j;
		m_vertices.push_back(new_mesh_vertex);
		data->vertex_indices[raw_vertex_index] = vertex_index;
	}
}

void c_lightmap_intermediate_geometry::add_triangle(s_add_part_data *data, long strip_index, long raw_vertex_index0, long raw_vertex_index1, long raw_vertex_index2)
{
	c_lightmap_intermediate_triangle new_triangle;
	long triangle_indices[k_vertices_per_triangle_count];

	triangle_indices[0] = data->vertex_indices[raw_vertex_index0];
	triangle_indices[1] = data->vertex_indices[raw_vertex_index1];
	triangle_indices[2] = data->vertex_indices[raw_vertex_index2];

	long triangle_index = m_triangles.size();

	new_triangle.m_vertex_indices[0] = triangle_indices[0];
	new_triangle.m_vertex_indices[1] = triangle_indices[1];
	new_triangle.m_vertex_indices[2] = triangle_indices[2];
	new_triangle.m_section_index = data->section_index;
	new_triangle.m_section_solid_triangle_index = data->solid_triangle_count++;
	new_triangle.m_strip_index = strip_index;
	new_triangle.m_material_index = data->material_index;
	new_triangle.m_part_index = data->part_index;
	plane3d_from_points(&new_triangle.m_plane, &m_vertices[triangle_indices[0]].m_position, &m_vertices[triangle_indices[2]].m_position, &m_vertices[triangle_indices[1]].m_position);

	for (long side_index = 0; side_index < k_vertices_per_triangle_count; side_index++)
	{
		long new_edge_index = m_edges.size();
		c_lightmap_intermediate_edge new_edge(triangle_indices[side_index], triangle_indices[(side_index + 1) % k_vertices_per_triangle_count]);

		new_edge.m_length = edge_get_length(&new_edge, m_vertices);
		if (data->edge_indices.find(new_edge.m_vertex_indices[0]) == data->edge_indices.end())
		{
			std::vector<long> edge_indices(1, new_edge_index);

			data->edge_indices[new_edge.m_vertex_indices[0]] = edge_indices;
			new_edge.add_triangle_index(triangle_index);
			new_triangle.m_edge_indices[side_index] = new_edge_index;
			m_edges.push_back(new_edge);
		}
		else
		{
			std::vector<long> &edge_indices = data->edge_indices[new_edge.m_vertex_indices[0]];
			long edge_index_count = edge_indices.size();
			long index;

			for (index = 0; index < edge_index_count; index++)
			{
				long existing_edge_index = edge_indices[index];

				if (m_edges[existing_edge_index].m_vertex_indices[1] == new_edge.m_vertex_indices[1])
				{
					m_edges[existing_edge_index].add_triangle_index(triangle_index);
					new_triangle.m_edge_indices[side_index] = existing_edge_index;
					break;
				}
			}

			if (index == edge_index_count)
			{
				new_edge.add_triangle_index(triangle_index);
				m_edges.push_back(new_edge);
				edge_indices.push_back(new_edge_index);
				new_triangle.m_edge_indices[side_index] = new_edge_index;
			}
		}
	}

	m_triangles.push_back(new_triangle);
}

long c_lightmap_intermediate_geometry::other_triangle_index_from_edge(long edge_index, long triangle_index, bool triangle_side)
{
	long input_triangle_side = triangle_side ? 1 : 0;
	long other_triangle_side = triangle_side ? 0 : 1;
	match_assert(THIS_FILE, 708, edge_index>=0 && edge_index<m_edges.size());

	c_lightmap_intermediate_edge const *edge = &m_edges[edge_index];
	match_assert(THIS_FILE, 711, EDGE_TRIANGLE_DESIGNATOR_INDEX(edge->m_triangle_designators[input_triangle_side])==triangle_index);

	long other_triangle_index;

	if (edge->m_shared_edge_index != NONE)
	{
		long other_triangle_designator = m_edges[edge->m_shared_edge_index].m_triangle_designators[other_triangle_side];
		match_assert(THIS_FILE, 718, other_triangle_designator!=NONE);

		other_triangle_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(other_triangle_designator);
	}
	else
	{
		long other_triangle_designator = edge->m_triangle_designators[other_triangle_side];

		other_triangle_index = other_triangle_designator != NONE ? EDGE_TRIANGLE_DESIGNATOR_INDEX(other_triangle_designator) : NONE;
	}

	return other_triangle_index;
}

void c_lightmap_intermediate_geometry::get_triangle_neighbors(long triangle_index, long *neighbor_indices)
{
	c_lightmap_intermediate_triangle const *triangle = NULL;
	long side_index = 0;

	match_assert(THIS_FILE, 741, triangle_index>=0 && triangle_index<m_triangles.size());

	triangle = &m_triangles[triangle_index];

	for (side_index = 0; side_index < k_vertices_per_triangle_count; side_index++)
	{
		long edge_designator = triangle->m_edge_designators[side_index];
		match_assert(THIS_FILE, 751, edge_designator!=NONE);

		long edge_index = TRIANGLE_EDGE_DESIGNATOR_INDEX(edge_designator);
		bool edge_side = TRIANGLE_EDGE_DESIGNATOR_SIDE(edge_designator);

		neighbor_indices[side_index] = other_triangle_index_from_edge(edge_index, triangle_index, edge_side);
	}
}
