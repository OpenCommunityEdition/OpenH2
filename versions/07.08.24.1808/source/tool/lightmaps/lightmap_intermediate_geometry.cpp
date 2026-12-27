/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cseries/progress.h"
#include "cseries/sort.h"
#include "errors/error_report.h"
#include "geometry/geometry_definitions_new.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "physics/bsp2d.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp.h"
#include "physics/collision_bsp_definitions.h"
#include "render/render_debug.h"
#include "render/render_layers.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess_definitions.h"
#include "shaders/shaders.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"
#include "tool/lightmaps/light_transport_manager.h"
#include "tool/lightmaps/lightmap_intermediate_geometry.h"
#include "tool/lightmaps/lightmap_proxy.h"
#include "tool/lightmaps/lightmaps.h"
#include "tool/lightmaps/lightmaps_util.h"

#include <map>
#include <stack>
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE ".\\lightmaps\\lightmap_intermediate_geometry.cpp"

/* edges are shared only if the surface does not bend by more than this */
#define MAXIMUM_SHARED_EDGE_NORMAL_ANGLE (k_degrees_to_radians * 5.0f)

/* half a texel of a bitmap with 256 pixels */
#define SHARED_EDGE_TEXCOORD_TOLERANCE (1.0f / 512.0f)

#define INDIRECT_ILLUMINATION_ENTRY_OFFSET 0.0001f
#define INDIRECT_ILLUMINATION_SURFACE_OFFSET 0.001f

/* a sample whose light comes from all sides has a short vector: below this length it does not count */
static real const k_minimum_incident_radiosity_length = 0.4f;

enum
{
	MAXIMUM_LIGHTMAP_SKIES = 64
};

/* the properties of a shader template that the lightmapper reads */
enum
{
	_lightmap_shader_property_diffuse_map = 1,
	_lightmap_shader_property_alphatest_map = 8,
	_lightmap_shader_property_translucent_map,
	_lightmap_shader_property_translucent_color,
	_lightmap_shader_property_translucent_alpha
};

/* ---------- macros */

/* the entries of a triangle before those of a row */
#define INDIRECT_ILLUMINATION_ROW_OFFSET(side_count, row_index) ((row_index) * ((side_count) - (row_index) + (side_count) + 1) / 2)

/* ---------- types */

struct s_add_part_data
{
	s_add_part_data()
	{
	}

	geometry_section const *section;
	real_vector2d bitmap_size;
	long material_index;
	long part_index;
	long sky_region_index;
	long section_index;
	long solid_triangle_count;

	/* the edges that start at a vertex */
	std::map<long, std::vector<long, c_lightmap_allocator<long> > > edge_indices;

	/* the intermediate vertex of each raw vertex */
	std::vector<long, c_lightmap_allocator<long> > vertex_indices;

	bool transparent;
	bool opaque;
	bool alpha_tested;
	bool unlit;
	bool unrasterized;
	bool dislikes_photons;
	bool ignored_by_lightmapper;
};

/* ---------- classes */

/* The weighted mean of samples of light, each of which is a vector: its length tells how much of the light comes from one direction. */
class c_incident_radiosity_mixer
{
public:
	c_incident_radiosity_mixer()
	{
		set_real_vector3d(&m_vector, 0.0f, 0.0f, 0.0f);
		m_length = 0.0f;
		m_weight = 0.0f;
	}

	real add(real_vector3d const *render_vector, real weight);
	void get_mean(real_vector3d *mean, real_vector3d const *normal) const;

private:
	real_vector3d m_vector;
	real m_length;
	real m_weight;
};

/* ---------- prototypes */

static bool points_match(real_point3d const *point0, real_point3d const *point1);
static bool normals_match(real_vector3d const *normal0, real_vector3d const *normal1);
static bool texcoords_match(real_point2d const *texcoord0, real_point2d const *texcoord1);
static long compare_edges_full(long edge_index0, long edge_index1, c_lightmap_geometry const *geometry);
static bool compare_edges(void const *a, void const *b, void const *compare_data);

static void material_get_bitmap_size(geometry_material const *material, real_vector2d *size);
static long sky_index_from_surface(long surface_index);

/* ---------- globals */

static long shared_edge_report_index = NONE;
static bool shared_edge_report = true;

/* ---------- code */

c_lightmap_geometry::c_lightmap_geometry()
{
	m_maximum_section_index = NONE;
	m_material_block = NULL;
}

bool c_lightmap_geometry::add_materials(tag_block const *materials)
{
	m_material_block = materials;

	if (m_material_block)
	{
		long material_count = m_material_block->count;

		m_materials.reserve(material_count);
		for (long material_index = 0; material_index < material_count; material_index++)
		{
			geometry_material const *geometry_material = TAG_BLOCK_GET_ELEMENT(m_material_block, material_index, struct geometry_material const);
			c_lightmap_material material;

			material.m_resolution_scale = geometry_material_get_lightmap_resolution_scale(geometry_material) * global_lightmap_control.luminels_per_world_unit;
			material.m_diffuse_scale = pow(geometry_material_get_lightmap_diffuse_scale(geometry_material) * global_lightmap_control.diffuse_map_scale, 2.2f);
			material.m_foliage_scale = geometry_material_get_lightmap_foliage_scale(geometry_material);
			material.m_ignored_by_lightmapper = false;

			long const property_names[] = {_lightmap_shader_property_diffuse_map, _lightmap_shader_property_alphatest_map, _lightmap_shader_property_translucent_map};
			bitmap_data const **property_targets[] = {&material.m_diffuse_map, &material.m_alphatest_map, &material.m_translucent_map};

			for (unsigned long map_num = 0; map_num < NUMBEROF(property_targets); map_num++)
			{
				long map_index = NONE;

				if (geometry_material->shader.index != NONE)
				{
					s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, geometry_material->shader.index);

					shader_get_property(&shader->parameters, shader->shader_template.index, _shader_parameter_type_bitmap, property_names[map_num], &map_index);
				}

				if (map_index != NONE)
				{
					struct bitmap_group const *texture_group = bitmap_group_get(map_index);

					*property_targets[map_num] = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1345, texture_group)->bitmaps, 0, bitmap_data const);
				}
				else
				{
					*property_targets[map_num] = NULL;
				}
			}

			if (geometry_material->shader.index != NONE)
			{
				s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, geometry_material->shader.index);
				unsigned long available_layer_flags = shader_get_available_layers(geometry_material->shader.index, 0);
				real_rgb_color temp_translucent_color;

				temp_translucent_color.red = 1.0f;
				temp_translucent_color.green = 1.0f;
				temp_translucent_color.blue = 1.0f;
				shader_get_property(&shader->parameters, shader->shader_template.index, _shader_parameter_type_color, _lightmap_shader_property_translucent_color, &temp_translucent_color);
				shader_get_property(&shader->parameters, shader->shader_template.index, _shader_parameter_type_value, _lightmap_shader_property_translucent_alpha, &material.m_translucent_alpha);
				color_degamma(&temp_translucent_color, &material.m_translucent_color);
				if (TEST_FLAG(available_layer_flags, _render_layer_overlay))
				{
					material.m_ignored_by_lightmapper = true;
				}
			}

			m_materials.push_back(material);
		}
	}

	return m_material_block != NULL;
}

bool c_lightmap_geometry::finish_building(tag_block *errors, long object_index)
{
	bool success = true;

	m_object_index = object_index;
	resolve_non_manifold_edges();
	find_shared_edges();
	construct_designators();
	compute_validity();
	compute_two_sided_triangles();
	compute_plucker_coordinates();

	return success;
}

bool c_lightmap_geometry::get_bounds(real_rectangle3d *bounds)
{
	long vertex_count = m_vertices.size();

	*bounds = *global_null_rectangle3d;
	for (long vertex_index = 0; vertex_index < vertex_count; vertex_index++)
	{
		real_rectangle3d_enclose_point(bounds, &m_vertices[vertex_index].m_position);
	}

	return vertex_count > 0;
}

bool c_lightmap_geometry::has_triangles() const
{
	return m_triangles.size() > 0;
}

real c_lightmap_geometry::get_triangle_lightmap_resolution_scale(long triangle_index)
{
	real scale = 1.0f;

	if (triangle_index >= 0 && triangle_index < m_triangles.size())
	{
		c_lightmap_mesh_triangle const *triangle = &m_mesh_triangles[triangle_index];
		long material_index = triangle->m_material_index;

		if (material_index >= 0 && material_index < m_material_block->count)
		{
			scale = m_materials[material_index].m_resolution_scale;
		}
	}

	return scale;
}

real c_lightmap_geometry::get_triangle_lightmap_diffuse_scale(long triangle_index)
{
	real scale = 1.0f;

	if (triangle_index >= 0 && triangle_index < m_triangles.size())
	{
		c_lightmap_mesh_triangle const *triangle = &m_mesh_triangles[triangle_index];
		long material_index = triangle->m_material_index;

		if (material_index >= 0 && material_index < m_material_block->count)
		{
			scale = m_materials[material_index].m_diffuse_scale;
		}
	}

	return scale;
}

bitmap_data const *c_lightmap_geometry::get_triangle_diffuse_map(long triangle_index)
{
	bitmap_data const *diffuse_map = NULL;

	if (triangle_index >= 0 && triangle_index < m_triangles.size())
	{
		c_lightmap_mesh_triangle const *triangle = &m_mesh_triangles[triangle_index];
		long material_index = triangle->m_material_index;

		if (material_index >= 0 && material_index < m_material_block->count)
		{
			diffuse_map = m_materials[material_index].m_diffuse_map;
		}
	}

	return diffuse_map;
}

bool c_lightmap_geometry::triangle_dislikes_photons(long triangle_index)
{
	long unused = 0; // never read
	bool dislikes_photons = false;

	if (triangle_index >= 0 && triangle_index < m_triangles.size())
	{
		c_lightmap_mesh_triangle const *triangle = &m_mesh_triangles[triangle_index];

		dislikes_photons = triangle->dislikes_photons();
	}

	return dislikes_photons;
}

bool c_lightmap_geometry::vertices_match(long vertex_index0, long vertex_index1) const
{
	bool match = false;
	c_lightmap_mesh_vertex const *vertex0 = &m_vertices[vertex_index0];
	c_lightmap_mesh_vertex const *vertex1 = &m_vertices[vertex_index1];

	if (points_match(&vertex0->m_position, &vertex1->m_position)
		&& normals_match(&vertex0->m_normal, &vertex1->m_normal)
		&& texcoords_match(&vertex0->m_texcoord, &vertex1->m_texcoord))
	{
		match = true;
	}

	return match;
}

void c_lightmap_geometry::resolve_non_manifold_edges()
{
	long edge_count = m_edges.size();

	for (long edge_index = 0; edge_index < edge_count; edge_index++)
	{
		c_lightmap_edge *edge = &m_edges[edge_index];

		while (edge->m_triangle_index_count > k_sides_per_edge_count)
		{
			long new_edge_index = m_edges.size();
			c_lightmap_edge new_edge(edge->m_vertex_indices[0], edge->m_vertex_indices[1]);
			real_vector3d index0_normal;
			long triangle_index = edge->remove_triangle_num(0);
			long paired_triangle_index;
			long paired_triangle_num = NONE;
			real best_dot_product = -1.1f; // never raised: the last triangle is taken

			index0_normal = m_mesh_triangles[triangle_index].m_plane.n;

			for (long triangle_num = 0; triangle_num < edge->m_triangle_index_count; triangle_num++)
			{
				real_vector3d triangle_normal = m_mesh_triangles[edge->m_triangle_indices[triangle_num]].m_plane.n;
				real triangle_dot_product = dot_product3d(&triangle_normal, &index0_normal);

				if (triangle_dot_product > best_dot_product)
				{
					paired_triangle_num = triangle_num;
				}
			}
			match_assert(THIS_FILE, 225, paired_triangle_num!=NONE);

			paired_triangle_index = edge->remove_triangle_num(paired_triangle_num);

			new_edge.add_triangle_index(triangle_index);
			new_edge.add_triangle_index(paired_triangle_index);
			m_triangles[triangle_index].replace_edge_index(edge_index, new_edge_index);
			m_triangles[paired_triangle_index].replace_edge_index(edge_index, new_edge_index);
			m_edges.push_back(new_edge);
			edge_count++;
			edge = &m_edges[edge_index];
		}

		/* two triangles that both go the same way along the edge cannot be on its two sides */
		if (edge->m_triangle_index_count == k_sides_per_edge_count)
		{
			c_lightmap_triangle const *intermediate_triangle0 = &m_triangles[edge->m_triangle_indices[0]];
			c_lightmap_triangle const *intermediate_triangle1 = &m_triangles[edge->m_triangle_indices[1]];
			c_lightmap_mesh_triangle const *triangle0 = &m_mesh_triangles[edge->m_triangle_indices[0]];
			c_lightmap_mesh_triangle const *triangle1 = &m_mesh_triangles[edge->m_triangle_indices[1]];
			bool edge_side0 = triangle0->get_edge_side(edge->m_vertex_indices[0], edge->m_vertex_indices[1]);
			bool edge_side1 = triangle1->get_edge_side(edge->m_vertex_indices[0], edge->m_vertex_indices[1]);

			if (edge_side0 == edge_side1)
			{
				long new_edge_index = m_edges.size();
				c_lightmap_edge new_edge(edge->m_vertex_indices[0], edge->m_vertex_indices[1]);
				long triangle_index = edge->remove_triangle_num(1);

				new_edge.add_triangle_index(triangle_index);
				m_triangles[triangle_index].replace_edge_index(edge_index, new_edge_index);
				m_edges.push_back(new_edge);
				edge_count++;
				edge = &m_edges[edge_index];
			}
		}

		if (edge->m_triangle_index_count == 1)
		{
			edge->m_triangle_indices[1] = NONE;
		}
	}
}

static bool points_match(real_point3d const *point0, real_point3d const *point1)
{
	bool match = csmemcmp(point0, point1, sizeof(real_point3d)) == 0;

	return match;
}

static bool normals_match(real_vector3d const *normal0, real_vector3d const *normal1)
{
	real angle_cosine = cos(MAXIMUM_SHARED_EDGE_NORMAL_ANGLE);
	bool match = dot_product3d(normal0, normal1) > angle_cosine;

	return match;
}

/* Whole repetitions of the bitmap make no difference. */
static bool texcoords_match(real_point2d const *texcoord0, real_point2d const *texcoord1)
{
	real tolerance = SHARED_EDGE_TEXCOORD_TOLERANCE;
	real x0 = fabs(texcoord0->x - real_to_long_round(texcoord0->x));
	real y0 = fabs(texcoord0->y - real_to_long_round(texcoord0->y));
	real x1 = fabs(texcoord1->x - real_to_long_round(texcoord1->x));
	real y1 = fabs(texcoord1->y - real_to_long_round(texcoord1->y));
	bool match = false;

	if (fabs(x0 - x1) < tolerance && fabs(y0 - y1) < tolerance)
	{
		match = true;
	}
	else
	{
		match = false;
	}

	return match;
}

void c_lightmap_geometry::find_shared_edges()
{
	bool success = false; // never read

	if (false)
	{
		shared_edge_report = false;
		shared_edge_report_index = match_report_silent(THIS_FILE, 384)(global_lightmap_control.error_report, "shared edges", "");
	}

	if (m_maximum_section_index != NONE)
	{
		long edge_count = m_edges.size();
		std::vector<long, c_lightmap_allocator<long> > edge_indices(edge_count);
		long index;

		for (index = 0; index < edge_count; index++)
		{
			edge_indices[index] = index;
		}
		qsort_elements(&edge_indices[0], edge_count, sizeof(long), compare_edges, this);

		lightmap_progress_new(c_string_resource(0x136a).c_str());
		for (index = 0; index < edge_count; index++)
		{
			long edge_index = edge_indices[index];
			c_lightmap_edge *edge = &m_edges[edge_index];
			long material_index = m_mesh_triangles[edge->m_triangle_indices[0]].m_material_index;

			lightmap_progress_update(index, edge_count);
			if (edge->m_shared_edge_index == NONE && edge->m_triangle_indices[1] == NONE)
			{
				long side = get_filled_triangle_side(edge_index, edge->m_triangle_indices[0]);

				for (long other_index = index + 1; other_index < edge_count; other_index++)
				{
					long other_edge_index = edge_indices[other_index];
					c_lightmap_edge *other_edge = &m_edges[other_edge_index];
					long other_material_index = m_mesh_triangles[other_edge->m_triangle_indices[0]].m_material_index;

					if (compare_edges_full(edge_index, other_edge_index, this) != 0)
					{
						break;
					}

					if (material_index == other_material_index && other_edge->m_shared_edge_index == NONE && other_edge->m_triangle_indices[1] == NONE)
					{
						long other_side = get_filled_triangle_side(other_edge_index, other_edge->m_triangle_indices[0]);
						bool shared = false;

						if (points_match(&m_vertices[edge->m_vertex_indices[0]].m_position, &m_vertices[other_edge->m_vertex_indices[0]].m_position)
							&& points_match(&m_vertices[edge->m_vertex_indices[1]].m_position, &m_vertices[other_edge->m_vertex_indices[1]].m_position)
							&& normals_match(&m_vertices[edge->m_vertex_indices[0]].m_normal, &m_vertices[other_edge->m_vertex_indices[0]].m_normal)
							&& normals_match(&m_vertices[edge->m_vertex_indices[1]].m_normal, &m_vertices[other_edge->m_vertex_indices[1]].m_normal)
							&& texcoords_match(&m_vertices[edge->m_vertex_indices[0]].m_texcoord, &m_vertices[other_edge->m_vertex_indices[0]].m_texcoord)
							&& texcoords_match(&m_vertices[edge->m_vertex_indices[1]].m_texcoord, &m_vertices[other_edge->m_vertex_indices[1]].m_texcoord)
							&& side != other_side)
						{
							shared = true;
						}
						else if (points_match(&m_vertices[edge->m_vertex_indices[0]].m_position, &m_vertices[other_edge->m_vertex_indices[1]].m_position)
							&& points_match(&m_vertices[edge->m_vertex_indices[1]].m_position, &m_vertices[other_edge->m_vertex_indices[0]].m_position)
							&& normals_match(&m_vertices[edge->m_vertex_indices[0]].m_normal, &m_vertices[other_edge->m_vertex_indices[1]].m_normal)
							&& normals_match(&m_vertices[edge->m_vertex_indices[1]].m_normal, &m_vertices[other_edge->m_vertex_indices[0]].m_normal)
							&& texcoords_match(&m_vertices[edge->m_vertex_indices[0]].m_texcoord, &m_vertices[other_edge->m_vertex_indices[1]].m_texcoord)
							&& texcoords_match(&m_vertices[edge->m_vertex_indices[1]].m_texcoord, &m_vertices[other_edge->m_vertex_indices[0]].m_texcoord)
							&& side == other_side)
						{
							shared = true;
							std::swap(other_edge->m_vertex_indices[0], other_edge->m_vertex_indices[1]);
						}

						if (shared)
						{
							if (shared_edge_report_index != NONE)
							{
								global_lightmap_control.error_report->add_line(shared_edge_report_index, &m_vertices[edge->m_vertex_indices[0]].m_position, &m_vertices[other_edge->m_vertex_indices[1]].m_position, global_real_argb_blue);
							}
							edge->m_shared_edge_index = other_edge_index;
							other_edge->m_shared_edge_index = edge_index;
							break;
						}
					}
				}
			}
		}
		lightmap_progress_done();
	}
}

static long compare_edges_full(long edge_index0, long edge_index1, c_lightmap_geometry const *geometry)
{
	c_lightmap_edge const *edge0 = &geometry->m_edges[edge_index0];
	c_lightmap_edge const *edge1 = &geometry->m_edges[edge_index1];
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
	c_lightmap_geometry const *geometry = (c_lightmap_geometry const *)compare_data;

	return compare_edges_full(edge_index0, edge_index1, geometry) < 0;
}

void c_lightmap_geometry::construct_designators()
{
	long triangle_count = m_triangles.size();

	for (long triangle_index = 0; triangle_index < triangle_count; triangle_index++)
	{
		c_lightmap_mesh_triangle *mesh_triangle = &m_mesh_triangles[triangle_index];
		c_lightmap_triangle *triangle = &m_triangles[triangle_index];

		for (long side_index = 0; side_index < k_vertices_per_triangle_count; side_index++)
		{
			long edge_index = triangle->m_edge_indices[side_index];
			long edge_designator;

			match_assert(THIS_FILE, 504, edge_index!=NONE);

			c_lightmap_edge *edge = &m_edges[edge_index];
			bool edge_side;

			if (edge->m_vertex_indices[0] == mesh_triangle->m_vertex_indices[side_index] && edge->m_vertex_indices[1] == mesh_triangle->m_vertex_indices[(side_index + 1) % k_vertices_per_triangle_count])
			{
				edge_side = false;
			}
			else
			{
				match_assert(THIS_FILE, 515, edge->m_vertex_indices[1]==mesh_triangle->m_vertex_indices[side_index] && edge->m_vertex_indices[0]==mesh_triangle->m_vertex_indices[(side_index+1)%k_vertices_per_triangle_count]);
				edge_side = true;
			}

			edge_designator = TRIANGLE_EDGE_DESIGNATOR_BUILD(edge_index, edge_side);
			triangle->m_edge_designators[side_index] = edge_designator;
			edge->add_triangle_designator(triangle_index, side_index, edge_side);
		}
	}
}

void c_lightmap_geometry::compute_validity()
{
	long triangle_count = m_triangles.size();

	for (long triangle_index = 0; triangle_index < triangle_count; triangle_index++)
	{
		c_lightmap_triangle *triangle = &m_triangles[triangle_index];
		c_lightmap_mesh_triangle *mesh_triangle = &m_mesh_triangles[triangle_index];

		for (long side_index = 0; side_index < k_vertices_per_triangle_count; side_index++)
		{
			long edge_index = triangle->m_edge_indices[side_index];
			match_assert(THIS_FILE, 546, edge_index!=NONE);

			c_lightmap_edge *edge = &m_edges[edge_index];
			real length = distance3d(&m_vertices[edge->m_vertex_indices[0]].m_position, &m_vertices[edge->m_vertex_indices[1]].m_position);

			if (length == 0.0f)
			{
				SET_FLAG(mesh_triangle->m_flags, c_lightmap_mesh_triangle::_valid_bit, false);
				break;
			}
		}
	}
}

void c_lightmap_geometry::compute_two_sided_triangles()
{
	long material_index = NONE - 1;
	long triangle_count = m_triangles.size();
	long triangle_index;
	long first_triangle_index = NONE;

	lightmap_progress_new(c_string_resource(0x136b).c_str());
	for (triangle_index = 0; triangle_index < triangle_count; triangle_index++)
	{
		if (triangle_index % 10 == 0)
		{
			lightmap_progress_update(triangle_index, triangle_count);
		}

		/* the triangles of a part follow each other */
		if (m_mesh_triangles[triangle_index].m_material_index != material_index)
		{
			if (first_triangle_index != NONE)
			{
				compute_two_sided_triangles(first_triangle_index, triangle_index);
			}
			material_index = m_mesh_triangles[triangle_index].m_material_index;
			first_triangle_index = triangle_index;
		}
	}

	if (first_triangle_index != NONE)
	{
		compute_two_sided_triangles(first_triangle_index, triangle_index);
	}
	lightmap_progress_done();
}

/* Finds the pairs of triangles that are the two faces of one sheet. */
void c_lightmap_geometry::compute_two_sided_triangles(long first_triangle_index, long end_triangle_index)
{
	long triangle_count = m_triangles.size();

	for (long triangle_index = first_triangle_index; triangle_index < end_triangle_index; triangle_index++)
	{
		c_lightmap_triangle *intermediate_triangle = &m_triangles[triangle_index];
		c_lightmap_mesh_triangle *triangle = &m_mesh_triangles[triangle_index];

		if (triangle->is_valid())
		{
			for (long other_triangle_index = first_triangle_index; other_triangle_index < triangle_index; other_triangle_index++)
			{
				c_lightmap_triangle *other_intermediate_triangle = &m_triangles[other_triangle_index];
				c_lightmap_mesh_triangle *other_triangle = &m_mesh_triangles[other_triangle_index];

				if (other_triangle->is_valid()
					&& other_triangle->m_two_sided_triangle_index == NONE
					&& dot_product3d(&triangle->m_plane.n, &other_triangle->m_plane.n) < -0.99f
					&& fabs(other_triangle->m_plane.d + triangle->m_plane.d) < 0.01f)
				{
					long corner = 0;
					long other_corner;

					for (other_corner = 0; other_corner < k_vertices_per_triangle_count; other_corner++)
					{
						if (realpoint3dcmp(&m_vertices[triangle->m_vertex_indices[corner]].m_position, &m_vertices[other_triangle->m_vertex_indices[other_corner]].m_position))
						{
							break;
						}
					}

					if (other_corner != k_vertices_per_triangle_count)
					{
						/* the other face goes around the other way */
						for (corner = 1; corner < k_vertices_per_triangle_count; corner++)
						{
							other_corner--;
							if (other_corner == NONE)
							{
								other_corner = k_vertices_per_triangle_count - 1;
							}

							if (!realpoint3dcmp(&m_vertices[triangle->m_vertex_indices[corner]].m_position, &m_vertices[other_triangle->m_vertex_indices[other_corner]].m_position))
							{
								break;
							}
						}

						if (corner == k_vertices_per_triangle_count)
						{
							triangle->m_two_sided_triangle_index = other_triangle_index;
							other_triangle->m_two_sided_triangle_index = triangle_index;
							break;
						}
					}
				}
			}
		}
	}
}

void c_lightmap_geometry::compute_plucker_coordinates()
{
	long edge_count = m_edges.size();

	for (long edge_index = 0; edge_index < edge_count; edge_index++)
	{
		c_lightmap_edge const *edge = &m_edges[edge_index];
		c_lightmap_mesh_vertex const *vertex0 = &m_vertices[edge->m_vertex_indices[0]];
		c_lightmap_mesh_vertex const *vertex1 = &m_vertices[edge->m_vertex_indices[1]];
		s_plucker_coordinates plucker_edge;

		plucker_coordinates_from_points(&vertex0->m_position, &vertex1->m_position, &plucker_edge);
		for (long edge_side = 0; edge_side < k_sides_per_edge_count; edge_side++)
		{
			if (edge->m_triangle_designators[edge_side] != NONE)
			{
				long triangle_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(edge->m_triangle_designators[edge_side]);
				c_lightmap_mesh_triangle *mesh_triangle = &m_mesh_triangles[triangle_index];
				c_lightmap_triangle const *triangle = &m_triangles[triangle_index];

				for (long side_index = 0; side_index < k_edges_per_triangle_count; side_index++)
				{
					long edge_designator = triangle->m_edge_designators[side_index];
					long triangle_edge_index = TRIANGLE_EDGE_DESIGNATOR_INDEX(edge_designator);
					bool reversed = TRIANGLE_EDGE_DESIGNATOR_SIDE(edge_designator);

					if (triangle_edge_index == edge_index)
					{
						mesh_triangle->m_side_plucker_coordinates[side_index] = plucker_edge;
						SET_FLAG(mesh_triangle->m_flags, side_index + c_lightmap_mesh_triangle::_first_side_reversed_bit, reversed);
						break;
					}
				}
			}
		}
	}
}

long c_lightmap_geometry::get_filled_triangle_side(long edge_index, long triangle_index)
{
	c_lightmap_triangle const *triangle = &m_triangles[triangle_index];
	c_lightmap_mesh_triangle const *mesh_triangle = &m_mesh_triangles[triangle_index];
	long side_index;
	long triangle_side = NONE;

	for (side_index = 0; side_index < k_vertices_per_triangle_count; side_index++)
	{
		if (triangle->m_edge_indices[side_index] == edge_index)
		{
			match_assert(THIS_FILE, 736, edge_index!=NONE);

			c_lightmap_edge const *edge = &m_edges[edge_index];
			bool edge_side;

			if (edge->m_vertex_indices[0] == mesh_triangle->m_vertex_indices[side_index] && edge->m_vertex_indices[1] == mesh_triangle->m_vertex_indices[(side_index + 1) % k_vertices_per_triangle_count])
			{
				edge_side = false;
			}
			else
			{
				match_assert(THIS_FILE, 747, edge->m_vertex_indices[1]==mesh_triangle->m_vertex_indices[side_index] && edge->m_vertex_indices[0]==mesh_triangle->m_vertex_indices[(side_index+1)%k_vertices_per_triangle_count]);
				edge_side = true;
			}

			triangle_side = edge_side != 0;
			break;
		}
	}
	match_assert(THIS_FILE, 757, triangle_side!=NONE);

	return triangle_side;
}

/* Computes the indirect light at points that lie evenly on every triangle, about four world units apart. */
void c_lightmap_geometry::compute_indirect_illumination_entries(i_nug_owner *proxy, c_indirect_illumination_entries *entries, real_matrix4x3 const *transform, char const *description, bool only_reserve)
{
	wchar_t buff[1024] = L"";
	long triangle_count = m_triangles.size();
	long triangle_index;

	swprintf_s(buff, NUMBEROF(buff), c_string_resource(0x140b).c_str(), c_string_converter(description).get_wide());
	lightmap_progress_new(buff);
	for (triangle_index = 0; triangle_index < triangle_count; triangle_index++)
	{
		c_lightmap_triangle *triangle = &m_triangles[triangle_index];
		c_lightmap_mesh_triangle const *mesh_triangle = &m_mesh_triangles[triangle_index];
		i_nug_owner *triangle_proxy = proxy;

		if (!triangle_proxy)
		{
			if (triangle->m_section_index < global_lightmap_control.world_proxy->m_structure_proxy->m_sections.size())
			{
				triangle_proxy = global_lightmap_control.world_proxy->m_structure_proxy->m_sections[triangle->m_section_index];
			}
			else
			{
				triangle_proxy = global_lightmap_control.world_proxy->m_structure_proxy;
			}
		}

		if (triangle_index % 100 == 0)
		{
			lightmap_progress_update(triangle_index, triangle_count);
		}

		if (!mesh_triangle->is_transparent() && mesh_triangle->is_opaque() && !mesh_triangle->is_unlit())
		{
			real surface_offset = INDIRECT_ILLUMINATION_SURFACE_OFFSET;
			real average_length = (distance3d(&m_vertices[mesh_triangle->m_vertex_indices[0]].m_position, &m_vertices[mesh_triangle->m_vertex_indices[1]].m_position) + distance3d(&m_vertices[mesh_triangle->m_vertex_indices[2]].m_position, &m_vertices[mesh_triangle->m_vertex_indices[0]].m_position)) / 2.0f;
			real const maximum_scale = 2.0f;
			real scale = MIN(maximum_scale, get_triangle_lightmap_resolution_scale(triangle_index) * 0.25f);
			real side_length = scale * average_length;
			long side_count = MAX((long)floor(side_length + 0.5f), 2);
			real step = 1.0f / ((side_count - 1) + side_count * (2.0f * INDIRECT_ILLUMINATION_ENTRY_OFFSET));
			long entry_count = side_count * (side_count + 1) / 2;
			long u_index;
			long v_index;

			triangle->m_indirect_illumination_side_count = side_count;
			triangle->m_first_indirect_illumination_entry_index = entries->size();
			triangle->m_indirect_illumination_entry_count = entry_count;

			for (v_index = 0; v_index < side_count; v_index++)
			{
				real v = v_index * step + INDIRECT_ILLUMINATION_ENTRY_OFFSET;
				long row_count = side_count - v_index;

				for (u_index = 0; u_index < row_count; u_index++)
				{
					real u = u_index * step + INDIRECT_ILLUMINATION_ENTRY_OFFSET;
					real_point3d sample_point;
					real_vector3d sample_smooth_normal;
					s_indirect_illumination_entry entry;

					entry.radiance.red = entry.radiance.green = entry.radiance.blue = 0.0f;
					shade_vector3d(
						(real_vector3d const *)&m_vertices[mesh_triangle->m_vertex_indices[0]].m_position,
						(real_vector3d const *)&m_vertices[mesh_triangle->m_vertex_indices[1]].m_position,
						(real_vector3d const *)&m_vertices[mesh_triangle->m_vertex_indices[2]].m_position,
						u,
						v,
						(real_vector3d *)&sample_point);
					shade_vector3d(
						&m_vertices[mesh_triangle->m_vertex_indices[0]].m_normal,
						&m_vertices[mesh_triangle->m_vertex_indices[1]].m_normal,
						&m_vertices[mesh_triangle->m_vertex_indices[2]].m_normal,
						u,
						v,
						&sample_smooth_normal);
					point_from_line3d(&sample_point, &sample_smooth_normal, surface_offset, &sample_point);
					matrix4x3_transform_point(transform, &sample_point, &sample_point);
					matrix4x3_transform_vector(transform, &sample_smooth_normal, &sample_smooth_normal);

					if (!only_reserve)
					{
						long manager_count = global_lightmap_control.light_transport_managers.size();

						for (long manager_index = 0; manager_index < manager_count; manager_index++)
						{
							real_rgb_radiance sample_radiance;

							global_lightmap_control.light_transport_managers[manager_index]->indirect_radiance_estimate(triangle_proxy, &sample_point, &sample_smooth_normal, &sample_radiance);
							entry.radiance.red += sample_radiance.red;
							entry.radiance.green += sample_radiance.green;
							entry.radiance.blue += sample_radiance.blue;
						}
						match_assert(THIS_FILE, 872, entry.radiance.red>=0.f && entry.radiance.green>=0.f && entry.radiance.blue>=0.f);
					}
					entries->push_back(entry);

					/* Draws the sample. */
					if (false)
					{
						static bool add_debug_report = true;
						static long debug_report_index;
						real_linear_rgb_color degamma_color;
						real_argb_color color;

						color.alpha = 1.0f;
						radiance_to_color(&entry.radiance, &degamma_color, global_lightmap_control.output.white_reference, global_lightmap_control.output.black_reference, global_lightmap_control.output.schlick_parameter);
						color_regamma(&degamma_color, &color.rgb);
						if (add_debug_report)
						{
							add_debug_report = false;
							debug_report_index = match_report_silent(THIS_FILE, 896)(global_lightmap_control.error_report, "test", "test");
						}
						global_lightmap_control.error_report->add_vertex(debug_report_index, &sample_point, 0.05f, &color);
					}
				}
			}
		}
	}
	lightmap_progress_done();
}

/* New in 2007, and nothing calls it: the mean of the light at points of the triangles, for each vertex. The names are ours, but for those of its larger locals. */
void c_lightmap_geometry::compute_incident_radiosities(i_nug_owner *proxy, c_incident_radiosities *incident_radiosities, c_indirect_illumination_entries *entries, real_matrix4x3 const *transform, char const *description, bool only_reserve)
{
	std::vector<c_incident_radiosity_mixer, c_lightmap_allocator<c_incident_radiosity_mixer> > vertex_mixers(m_intermediate_vertices.size());
	wchar_t buff[1024];
	long triangle_count = m_triangles.size();
	long triangle_index;
	long vertex_count = m_intermediate_vertices.size();
	long vertex_index;

	static bool add_debug_report = true;
	static long debug_report_index;

	swprintf_s(buff, NUMBEROF(buff), c_string_resource(0x140c).c_str(), c_string_converter(description).get_wide());
	lightmap_progress_new(buff);
	if (false)
	{
		if (add_debug_report)
		{
			add_debug_report = false;
			debug_report_index = match_report_silent(THIS_FILE, 944)(global_lightmap_control.error_report, "test", "test");
		}
	}

	for (triangle_index = 0; triangle_index < triangle_count; triangle_index++)
	{
		c_lightmap_mesh_triangle const *mesh_triangle = &m_mesh_triangles[triangle_index];
		c_lightmap_triangle const *triangle = &m_triangles[triangle_index];
		i_nug_owner *triangle_proxy = proxy;

		if (!triangle_proxy)
		{
			if (triangle->m_section_index < global_lightmap_control.world_proxy->m_structure_proxy->m_sections.size())
			{
				triangle_proxy = global_lightmap_control.world_proxy->m_structure_proxy->m_sections[triangle->m_section_index];
			}
			else
			{
				triangle_proxy = global_lightmap_control.world_proxy->m_structure_proxy;
			}
		}

		if (triangle_index % 100 == 0)
		{
			lightmap_progress_update(triangle_index, triangle_count + vertex_count);
		}

		if (!mesh_triangle->is_transparent() && mesh_triangle->is_opaque())
		{
			c_incident_radiosity_mixer triangle_mixer;

			if (!mesh_triangle->is_unrasterized() && !only_reserve)
			{
				real surface_offset = INDIRECT_ILLUMINATION_SURFACE_OFFSET;
				real average_length = (distance3d(&m_vertices[mesh_triangle->m_vertex_indices[0]].m_position, &m_vertices[mesh_triangle->m_vertex_indices[1]].m_position) + distance3d(&m_vertices[mesh_triangle->m_vertex_indices[2]].m_position, &m_vertices[mesh_triangle->m_vertex_indices[0]].m_position)) / 2.0f;
				real const maximum_scale = 4.0f;
				real scale = MIN(maximum_scale, get_triangle_lightmap_resolution_scale(triangle_index) * 0.25f);
				real side_length = scale * average_length;
				long side_count = MAX((long)floor(side_length + 0.5f), 2);
				real step = 1.0f / ((side_count - 1) + side_count * (2.0f * INDIRECT_ILLUMINATION_ENTRY_OFFSET));
				long entry_count = side_count * (side_count + 1) / 2;
				long u_index;
				long v_index;

				for (v_index = 0; v_index < side_count; v_index++)
				{
					real v = v_index * step + INDIRECT_ILLUMINATION_ENTRY_OFFSET;
					long row_count = side_count - v_index;

					for (u_index = 0; u_index < row_count; u_index++)
					{
						real u = u_index * step + INDIRECT_ILLUMINATION_ENTRY_OFFSET;
						real_point3d sample_point;
						real_vector3d sample_smooth_normal;
						s_indirect_illumination_entry entry;
						real weight;
						real_vector3d incident_radiosity;
						real_rgb_radiance radiance;
						real_xyz_radiance xyz_radiance;

						entry.radiance.red = entry.radiance.green = entry.radiance.blue = 0.0f;
						shade_vector3d(
							(real_vector3d const *)&m_vertices[mesh_triangle->m_vertex_indices[0]].m_position,
							(real_vector3d const *)&m_vertices[mesh_triangle->m_vertex_indices[1]].m_position,
							(real_vector3d const *)&m_vertices[mesh_triangle->m_vertex_indices[2]].m_position,
							u,
							v,
							(real_vector3d *)&sample_point);
						shade_vector3d(
							&m_vertices[mesh_triangle->m_vertex_indices[0]].m_normal,
							&m_vertices[mesh_triangle->m_vertex_indices[1]].m_normal,
							&m_vertices[mesh_triangle->m_vertex_indices[2]].m_normal,
							u,
							v,
							&sample_smooth_normal);
						point_from_line3d(&sample_point, &sample_smooth_normal, surface_offset, &sample_point);
						matrix4x3_transform_point(transform, &sample_point, &sample_point);
						matrix4x3_transform_vector(transform, &sample_smooth_normal, &sample_smooth_normal);
						incident_radiosity_estimate(triangle_proxy, &sample_point, &sample_smooth_normal, &incident_radiosity);
						get_indirect_illumination(entries, triangle_index, u, v, transform, &radiance);
						rgb_radiance_to_xyz(&radiance, &xyz_radiance);
						weight = triangle_mixer.add(&incident_radiosity, xyz_radiance.y * 1000.0f);

						if (false)
						{
							real_argb_color color;

							color.alpha = 1.0f;
							color.rgb.red = color.rgb.green = PIN(weight, 0.0f, 1.0f);
							color.rgb.blue = 1.0f;
							global_lightmap_control.error_report->add_vector(debug_report_index, &sample_point, &incident_radiosity, 0.5f, &color);
						}
					}
				}
			}
			else
			{
				real_vector3d bogus_sample = mesh_triangle->m_plane.n;

				triangle_mixer.add(&bogus_sample, 1.0f);
			}

			real_vector3d triangle_radiosity;

			triangle_mixer.get_mean(&triangle_radiosity, &mesh_triangle->m_plane.n);
			for (long side_index = 0; side_index < k_edges_per_triangle_count; side_index++)
			{
				long edge_designator = triangle->m_edge_designators[side_index];
				long edge_index = TRIANGLE_EDGE_DESIGNATOR_INDEX(edge_designator);
				bool edge_side = TRIANGLE_EDGE_DESIGNATOR_SIDE(edge_designator);
				c_lightmap_edge const *edge = &m_edges[edge_index];

				if (false)
				{
					real_argb_color color;

					color.alpha = 1.0f;
					color.rgb.red = color.rgb.blue = 0.0f;
					color.rgb.green = 1.0f;
					global_lightmap_control.error_report->add_vector(debug_report_index, &m_vertices[edge->m_vertex_indices[edge_side != 0]].m_position, &triangle_radiosity, 0.5f, &color);
				}

				vertex_mixers[edge->m_vertex_indices[edge_side != 0]].add(&triangle_radiosity, fabs(mesh_triangle->m_projected_area));
				if (edge->m_shared_edge_index != NONE)
				{
					c_lightmap_edge const *shared_edge = &m_edges[edge->m_shared_edge_index];

					vertex_mixers[shared_edge->m_vertex_indices[edge_side != 0]].add(&triangle_radiosity, fabs(mesh_triangle->m_projected_area));
				}
			}
		}
	}

	for (vertex_index = 0; vertex_index < vertex_count; vertex_index++)
	{
		c_lightmap_vertex const *vertex = &m_intermediate_vertices[vertex_index];
		c_lightmap_mesh_vertex const *mesh_vertex = &m_vertices[vertex_index];
		s_incident_radiosity vertex_radiosity;

		if (vertex_index % 100 == 0)
		{
			lightmap_progress_update(vertex_index + triangle_count, triangle_count + vertex_count);
		}
		vertex_mixers[vertex_index].get_mean(&vertex_radiosity.vector, &mesh_vertex->m_normal);
		incident_radiosities->push_back(vertex_radiosity);
	}
	lightmap_progress_done();
}

long c_lightmap_geometry::report_memory_usage(long depth) const
{
	long total_size = 0;
	long base_size = sizeof(*this) + m_sky_region_to_sky_index.size() * sizeof(long) + m_sky_region_is_checkerboard.size();

	total_size += base_size;

	/* the original adds the size of an element to the number of elements; the author meant to multiply */
	long vertices_size = m_intermediate_vertices.size() + sizeof(c_lightmap_vertex);
	total_size += vertices_size;
	long mesh_vertices_size = m_vertices.size() + sizeof(c_lightmap_mesh_vertex);
	total_size += mesh_vertices_size;
	long edges_size = m_edges.size() + sizeof(c_lightmap_edge);
	total_size += edges_size;
	long triangles_size = m_triangles.size() + sizeof(c_lightmap_triangle);
	total_size += triangles_size;
	long mesh_triangles_size = m_mesh_triangles.size() + sizeof(c_lightmap_mesh_triangle);
	total_size += mesh_triangles_size;
	long materials_size = m_materials.size() + sizeof(c_lightmap_material);
	total_size += materials_size;

	lightmap_report_memory_usage("c_lightmap_geometry (TOTAL)", total_size, depth);
	lightmap_report_memory_usage("c_lightmap_geometry (base)", base_size, depth + 1);
	lightmap_report_memory_usage("c_lightmap_geometry (vertices)", vertices_size, depth + 1);
	lightmap_report_memory_usage("c_lightmap_geometry (mesh_vertices)", mesh_vertices_size, depth + 1);
	lightmap_report_memory_usage("c_lightmap_geometry (edges)", edges_size, depth + 1);
	lightmap_report_memory_usage("c_lightmap_geometry (triangles)", triangles_size, depth + 1);
	lightmap_report_memory_usage("c_lightmap_geometry (mesh_triangles)", mesh_triangles_size, depth + 1);
	lightmap_report_memory_usage("c_lightmap_geometry (materials)", materials_size, depth + 1);

	return total_size;
}

/* Interpolates between the three entries around a point of the triangle. */
void c_lightmap_geometry::get_indirect_illumination(c_indirect_illumination_entries *entries, long triangle_index, real u, real v, real_matrix4x3 const *transform, real_rgb_radiance *radiance)
{
	c_lightmap_mesh_triangle const *mesh_triangle = &m_mesh_triangles[triangle_index];
	c_lightmap_triangle const *triangle = &m_triangles[triangle_index];

	if (!mesh_triangle->is_unlit())
	{
		long side_count = triangle->m_indirect_illumination_side_count;
		real step = 1.0f / (side_count - 1);

		u = PIN(u, 0.0f, 1.0f);
		v = PIN(v, 0.0f, 1.0f);

		long u_index = (long)floor((side_count - 1) * u);
		long v_index = (long)floor((side_count - 1) * v);

		while (u_index + v_index >= side_count - 1)
		{
			if (u_index > v_index)
			{
				u_index--;
			}
			else
			{
				v_index--;
			}
		}

		real u_fraction = (u - u_index * step) * (side_count - 1);
		real v_fraction = (v - v_index * step) * (side_count - 1);

		/* the results get lost: they forgot to assign them */
		PIN(u_fraction, 0.0f, 1.0f);
		PIN(v_fraction, 0.0f, 1.0f);

		match_assert(THIS_FILE, 1207, u_index>=0 && v_index>=0);
		if (u_index + v_index + 2 < side_count && u_fraction + v_fraction >= 1.0f)
		{
			long br_sample_offset = INDIRECT_ILLUMINATION_ROW_OFFSET(side_count, v_index + 1) + u_index + 1;
			long bl_sample_offset = INDIRECT_ILLUMINATION_ROW_OFFSET(side_count, v_index + 1) + u_index;
			long tr_sample_offset = INDIRECT_ILLUMINATION_ROW_OFFSET(side_count, v_index) + u_index + 1;

			match_assert(THIS_FILE, 1216, br_sample_offset<triangle->m_indirect_illumination_entry_count);
			match_assert(THIS_FILE, 1217, bl_sample_offset<triangle->m_indirect_illumination_entry_count);
			match_assert(THIS_FILE, 1218, tr_sample_offset<triangle->m_indirect_illumination_entry_count);

			shade_vector3d(
				(real_vector3d const *)&(*entries)[triangle->m_first_indirect_illumination_entry_index + br_sample_offset].radiance,
				(real_vector3d const *)&(*entries)[triangle->m_first_indirect_illumination_entry_index + bl_sample_offset].radiance,
				(real_vector3d const *)&(*entries)[triangle->m_first_indirect_illumination_entry_index + tr_sample_offset].radiance,
				1.0f - u_fraction,
				1.0f - v_fraction,
				(real_vector3d *)radiance);
		}
		else
		{
			long tl_sample_offset = INDIRECT_ILLUMINATION_ROW_OFFSET(side_count, v_index) + u_index;
			long bl_sample_offset = INDIRECT_ILLUMINATION_ROW_OFFSET(side_count, v_index + 1) + u_index;
			long tr_sample_offset = INDIRECT_ILLUMINATION_ROW_OFFSET(side_count, v_index) + u_index + 1;

			match_assert(THIS_FILE, 1236, tl_sample_offset<triangle->m_indirect_illumination_entry_count);
			match_assert(THIS_FILE, 1237, bl_sample_offset<triangle->m_indirect_illumination_entry_count);
			match_assert(THIS_FILE, 1238, tr_sample_offset<triangle->m_indirect_illumination_entry_count);

			shade_vector3d(
				(real_vector3d const *)&(*entries)[triangle->m_first_indirect_illumination_entry_index + tl_sample_offset].radiance,
				(real_vector3d const *)&(*entries)[triangle->m_first_indirect_illumination_entry_index + tr_sample_offset].radiance,
				(real_vector3d const *)&(*entries)[triangle->m_first_indirect_illumination_entry_index + bl_sample_offset].radiance,
				u_fraction,
				v_fraction,
				(real_vector3d *)radiance);
		}

		/* somebody looked for one bright spot */
		if (false)
		{
			real_point3d test = {142.03f, -6.45f, 40.63f};
			real_point3d search_point;

			shade_vector3d(
				(real_vector3d const *)&m_vertices[mesh_triangle->m_vertex_indices[0]].m_position,
				(real_vector3d const *)&m_vertices[mesh_triangle->m_vertex_indices[1]].m_position,
				(real_vector3d const *)&m_vertices[mesh_triangle->m_vertex_indices[2]].m_position,
				u,
				v,
				(real_vector3d *)&search_point);
			matrix4x3_transform_point(transform, &search_point, &search_point);
			if (distance_squared3d(&test, &search_point) < 9.0f)
			{
				wprintf(c_string_resource(3839).c_str(), radiance->red, radiance->green, radiance->blue);
				if (radiance->red > 10.0f)
				{
					__debugbreak();
				}
			}
		}
	}
	else
	{
		radiance->red = radiance->green = radiance->blue = 0.0f;
	}

	radiance->red = MAX(radiance->red, 0.0f);
	radiance->green = MAX(radiance->green, 0.0f);
	radiance->blue = MAX(radiance->blue, 0.0f);
	match_assert(THIS_FILE, 1287, radiance->red>=0.f && radiance->green>=0.f && radiance->blue>=0.f);
}

bool c_lightmap_geometry::add_section(geometry_section const *section, long section_index, real_matrix4x3 const *transform, bool force_triangle_list, bool unlit, bool unrasterized)
{
	bool result = false;
	long part_index;
	long solid_triangle_count = 0;
	long previous_part_triangles = 0;

	match_assert(THIS_FILE, 1401, m_material_block);
	match_assert(THIS_FILE, 1402, transform);

	m_maximum_section_index = MAX(section_index, m_maximum_section_index);
	m_transform = *transform;

	std::vector<bool, c_lightmap_allocator<bool> > section_vertices_referenced_bitvector(section->raw_vertices.count, false);

	for (part_index = 0; part_index < section->parts.count; part_index++)
	{
		geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&section->parts, part_index, geometry_part const);
		long material_index = part->material_index;
		geometry_material const *material = TAG_BLOCK_GET_ELEMENT(m_material_block, material_index, geometry_material const);
		bool triangle_strip = false;

		if (!force_triangle_list)
		{
			triangle_strip = !TEST_FLAG(part->flags, _geometry_part_override_triangle_list_bit);
		}

		if (part->type == _geometry_part_type_opaque_shadow_casting || part->type == _geometry_part_type_opaque_non_shadowing || part->type == _geometry_part_type_transparent)
		{
			real_vector2d material_size;
			s_add_part_data data;
			word const *indices = TAG_BLOCK_GET_ELEMENT(&section->indices, part->indices_start_index, word const);

			match_assert(THIS_FILE, 1431, solid_triangle_count==previous_part_triangles);
			material_get_bitmap_size(material, &material_size);
			match_assert(THIS_FILE, 1435, section->raw_vertices.count>0);

			data.vertex_indices.resize(section->raw_vertices.count, NONE);
			data.material_index = material_index;
			data.part_index = part_index;
			data.section = section;
			data.bitmap_size = material_size;
			data.section_index = section_index;
			data.solid_triangle_count = solid_triangle_count;
			data.sky_region_index = NONE;
			data.opaque = part->type == _geometry_part_type_opaque_shadow_casting || part->type == _geometry_part_type_opaque_non_shadowing;
			data.transparent = part->type == _geometry_part_type_transparent;
			data.alpha_tested = false;
			data.dislikes_photons = TEST_FLAG(part->flags, _geometry_part_dislikes_photons_bit);
			data.unlit = unlit;
			data.unrasterized = unrasterized;
			data.ignored_by_lightmapper = TEST_FLAG(part->flags, _geometry_part_ignored_by_lightmapper_bit);
			if (material_index != NONE)
			{
				data.alpha_tested = m_materials[material_index].m_alphatest_map != NULL;
				data.ignored_by_lightmapper = data.ignored_by_lightmapper || m_materials[material_index].m_ignored_by_lightmapper;
			}
			result = result || part->indices_length > 0;

			long strip_index;

			if (triangle_strip)
			{
				for (strip_index = 0; strip_index < part->indices_length; strip_index++)
				{
					long vertex_index = indices[strip_index];

					add_section_vertex(&data, vertex_index);
					if (strip_index >= 2)
					{
						word const *triangle_indices = &indices[strip_index - 2];

						if (triangle_indices[0] != triangle_indices[1] && triangle_indices[1] != triangle_indices[2] && triangle_indices[2] != triangle_indices[0])
						{
							bool reversed = (strip_index - 2) & 1;

							add_triangle(&data, strip_index, reversed ? triangle_indices[1] : triangle_indices[0], reversed ? triangle_indices[0] : triangle_indices[1], triangle_indices[2]);
						}
					}
				}
			}
			else
			{
				for (strip_index = 0; strip_index < part->indices_length; strip_index += k_vertices_per_triangle_count)
				{
					long corner;
					word const *triangle_indices = &indices[strip_index];

					for (corner = 0; corner < k_vertices_per_triangle_count; corner++)
					{
						long vertex_index = indices[strip_index + corner];

						add_section_vertex(&data, vertex_index);
					}
					add_triangle(&data, strip_index, triangle_indices[0], triangle_indices[1], triangle_indices[2]);
				}
			}

			long part_triangle_count = data.solid_triangle_count - solid_triangle_count;

			solid_triangle_count = data.solid_triangle_count;
			previous_part_triangles += triangle_strip ? part_triangle_count : part->indices_length / k_vertices_per_triangle_count;
		}
	}

	return result;
}

static void mark_lit_surfaces_recursive(tag_block const *bsp2d_nodes, unsigned int *surface_cluster_flags, long cluster_index, short node_index)
{
	if (!TEST_FLAG(node_index, 15))
	{
		bsp2d_node const *node = TAG_BLOCK_GET_ELEMENT(bsp2d_nodes, node_index & 0x7FFF, bsp2d_node const);

		mark_lit_surfaces_recursive(bsp2d_nodes, surface_cluster_flags, cluster_index, node->child_indices[0]);
		mark_lit_surfaces_recursive(bsp2d_nodes, surface_cluster_flags, cluster_index, node->child_indices[1]);
	}
	else
	{
		short surface_index = node_index & 0x7FFF;

		if (!lightmap_cluster_is_unlit(cluster_index))
		{
			match_assert(THIS_FILE, 1615, surface_index>=0 && surface_index<MAXIMUM_SURFACES_PER_COLLISION_BSP);
			BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 1616, surface_cluster_flags), surface_index, false);
		}
	}
}

/* What remains are the surfaces that can be seen only from clusters that are left out of the lightmaps. */
/* that the vector has another type here than in add_sky_surfaces is certain, but not which: `unsigned int` is a guess */
void find_checkerboard_sky_surfaces(structure_bsp const *structure, unsigned int *surface_bit_vector)
{
	collision_bsp const *bsp = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1628, structure)->collision_bsp, 0, collision_bsp const);

	csmemset(surface_bit_vector, NONE, BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_SURFACES_PER_COLLISION_BSP) * sizeof(unsigned long));
	wprintf(c_string_resource(3840).c_str());
	for (long leaf_index = 0; leaf_index < bsp->leaves.count; leaf_index++)
	{
		long cluster_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1636, structure)->leaves, leaf_index, structure_leaf const)->cluster_index;
		collision_leaf const *leaf = TAG_BLOCK_GET_ELEMENT(&bsp->leaves, leaf_index, collision_leaf const);

		for (long reference_index = leaf->first_bsp2d_reference_index; reference_index < leaf->first_bsp2d_reference_index + leaf->bsp2d_reference_count; reference_index++)
		{
			bsp2d_reference const *reference = TAG_BLOCK_GET_ELEMENT(&bsp->bsp2d_references, reference_index, bsp2d_reference const);

			mark_lit_surfaces_recursive(&bsp->bsp2d.nodes, surface_bit_vector, cluster_index, reference->root_index);
		}
	}
	wprintf(c_string_resource(3841).c_str());
}

/* The surfaces of the sky are only in the collision bsp. Those that are connected and have the same sky are a region. */
void c_lightmap_geometry::add_sky_surfaces()
{
	structure_bsp *structure = global_structure_bsp_get();
	collision_bsp const *bsp = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1661, structure)->collision_bsp, 0, collision_bsp const);
	s_add_part_data *data = new s_add_part_data;
	long sky_region_count = 0;
	long *surface_is_sky_bitvector = new long[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_SURFACES_PER_COLLISION_BSP)];
	long *surface_is_visited_bitvector = new long[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_SURFACES_PER_COLLISION_BSP)];
	long *surface_is_checkerboard_bitvector = new long[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_SURFACES_PER_COLLISION_BSP)];
	long surface_count = bsp->surfaces.count;
	long surface_index;

	csmemset(surface_is_sky_bitvector, 0, BIT_VECTOR_SIZE_IN_LONGS(surface_count) * sizeof(unsigned long));
	csmemset(surface_is_visited_bitvector, 0, BIT_VECTOR_SIZE_IN_LONGS(surface_count) * sizeof(unsigned long));
	match_assert(THIS_FILE, 1672, m_sky_region_to_sky_index.size()==0);
	find_checkerboard_sky_surfaces(structure, (unsigned int *)surface_is_checkerboard_bitvector);

	data->vertex_indices.resize(bsp->vertices.count, NONE);
	data->material_index = NONE;
	data->part_index = NONE;
	data->section = NULL;
	set_real_vector2d(&data->bitmap_size, 0.0f, 0.0f);
	data->section_index = NONE;
	data->solid_triangle_count = 0;
	data->transparent = false;
	data->opaque = false;
	data->alpha_tested = false;
	data->dislikes_photons = false;
	data->unlit = false;
	data->unrasterized = false;
	data->ignored_by_lightmapper = false;

	for (surface_index = 0; surface_index < surface_count; surface_index++)
	{
		collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, collision_surface const);
		structure_collision_material const *material = surface->material_index == NONE ? NULL : TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1698, global_structure_bsp_get())->collision_materials, surface->material_index, structure_collision_material const);
		bool sky = !material || material->shader.index == NONE && material->old_shader.index == NONE;

		BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 1701, surface_is_sky_bitvector), surface_index, sky);
	}

	while (true)
	{
		long starting_surface_index = NONE;

		for (surface_index = 0; surface_index < surface_count; surface_index++)
		{
			if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1710, surface_is_sky_bitvector), surface_index) && !BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1711, surface_is_visited_bitvector), surface_index))
			{
				starting_surface_index = surface_index;
				break;
			}
		}

		if (starting_surface_index != NONE)
		{
			std::vector<long, c_lightmap_allocator<long> > sky_surfaces;
			std::stack<long> sky_surfaces_to_visit;
			long sky_index = NONE;
			bool checkerboard = true;

			sky_surfaces_to_visit.push(starting_surface_index);
			while (!sky_surfaces_to_visit.empty())
			{
				long local_surface_index = sky_surfaces_to_visit.top();
				collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, local_surface_index, collision_surface const);

				sky_surfaces_to_visit.pop();
				if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1740, surface_is_visited_bitvector), local_surface_index))
				{
					if (sky_index == NONE)
					{
						sky_index = sky_index_from_surface(local_surface_index);
						if (sky_index == NONE)
						{
							wprintf(c_string_resource(3842).c_str(), local_surface_index);
						}
					}

					sky_surfaces.push_back(local_surface_index);
					BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 1754, surface_is_visited_bitvector), local_surface_index, true);
					if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1755, surface_is_checkerboard_bitvector), local_surface_index))
					{
						checkerboard = false;
					}

					long edge_index = surface->first_edge_index;

					do
					{
						collision_edge const *edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, collision_edge const);
						bool side = edge->surface_indices[1] == local_surface_index;
						collision_vertex const *vertex = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[!side], collision_vertex const);
						long neighbor_surface_index = edge->surface_indices[!side];

						if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1772, surface_is_sky_bitvector), neighbor_surface_index) && !BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1773, surface_is_visited_bitvector), neighbor_surface_index))
						{
							sky_surfaces_to_visit.push(neighbor_surface_index);
						}
						edge_index = edge->edge_indices[side];
					}
					while (edge_index != surface->first_edge_index);
				}
			}

			if (sky_index != NONE)
			{
				bool unused = false; // never read
				long region_surface_count = sky_surfaces.size();
				long region_surface_num;
				long report_index = NONE;
				real_argb_color report_color;

				data->sky_region_index = sky_region_count;
				m_sky_region_to_sky_index.push_back(sky_index);
				m_sky_region_is_checkerboard.push_back(checkerboard);
				sky_region_count++;

				/* draws the regions, each in its own color */
				if (false)
				{
					char buff[800];

					sprintf_s(buff, sizeof(buff), "sky(%d/%d)", sky_region_count, sky_index);
					report_index = match_report_silent(THIS_FILE, 1809)(global_lightmap_control.error_report, buff, "");
					render_debug_unique_color(sky_region_count, &report_color);
				}

				for (region_surface_num = 0; region_surface_num < region_surface_count; region_surface_num++)
				{
					surface_index = sky_surfaces[region_surface_num];

					collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, collision_surface const);
					long corner_indices[MAXIMUM_VERTICES_PER_COLLISION_SURFACE];
					real_point3d corners[MAXIMUM_VERTICES_PER_COLLISION_SURFACE];
					long corner_count = 0;
					long edge_index = surface->first_edge_index;

					do
					{
						collision_edge const *edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, collision_edge const);
						bool side = edge->surface_indices[1] == surface_index;
						collision_vertex const *vertex = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[!side], collision_vertex const);
						long neighbor_surface_index = edge->surface_indices[!side];

						match_assert(THIS_FILE, 1832, corner_count<MAXIMUM_VERTICES_PER_COLLISION_SURFACE);
						corner_indices[corner_count] = edge->vertex_indices[!side];
						corners[corner_count] = vertex->point;
						corner_count++;
						edge_index = edge->edge_indices[side];
					}
					while (edge_index != surface->first_edge_index);

					for (long corner = 0; corner < corner_count; corner++)
					{
						add_vertex(data, corner_indices[corner], &corners[corner], global_up3d, global_origin2d);
						if (corner >= 2)
						{
							add_triangle(data, surface_index, corner_indices[corner], corner_indices[0], corner_indices[corner - 1]);
							if (report_index != NONE)
							{
								global_lightmap_control.error_report->add_triangle_outline(report_index, &corners[corner], &corners[corner - 1], &corners[0], &report_color);
							}
						}
					}
				}
			}
		}
		else
		{
			break;
		}
	}

	delete data;
	delete[] surface_is_sky_bitvector;
	delete[] surface_is_visited_bitvector;
	delete[] surface_is_checkerboard_bitvector;
}

void c_lightmap_geometry::add_vertex(s_add_part_data *data, long vertex_index, real_point3d const *position, real_vector3d const *normal, real_point2d const *texcoord)
{
	if (data->vertex_indices[vertex_index] == NONE)
	{
		long intermediate_vertex_index = m_intermediate_vertices.size();
		c_lightmap_vertex new_vertex;
		c_lightmap_mesh_vertex new_mesh_vertex;

		new_vertex.m_material_index = data->material_index;
		new_vertex.m_part_index = data->part_index;
		new_vertex.m_section_index = data->section_index;
		new_vertex.m_section_vertex_index = vertex_index;
		new_mesh_vertex.m_position = *position;
		new_mesh_vertex.m_normal = *normal;
		new_mesh_vertex.m_texcoord = *texcoord;
		m_intermediate_vertices.push_back(new_vertex);
		m_vertices.push_back(new_mesh_vertex);
		data->vertex_indices[vertex_index] = intermediate_vertex_index;
	}
}

void c_lightmap_geometry::add_section_vertex(s_add_part_data *data, long raw_vertex_index)
{
	if (data->vertex_indices[raw_vertex_index] == NONE)
	{
		long intermediate_vertex_index = m_intermediate_vertices.size();
		c_lightmap_vertex new_vertex;
		c_lightmap_mesh_vertex new_mesh_vertex;

		new_vertex.m_material_index = data->material_index;
		new_vertex.m_part_index = data->part_index;
		new_vertex.m_section_index = data->section_index;
		new_vertex.m_section_vertex_index = raw_vertex_index;
		matrix4x3_transform_point(&m_transform, &TAG_BLOCK_GET_ELEMENT(&data->section->raw_vertices, raw_vertex_index, geometry_vertex const)->point.position, &new_mesh_vertex.m_position);
		matrix4x3_transform_vector(&m_transform, &TAG_BLOCK_GET_ELEMENT(&data->section->raw_vertices, raw_vertex_index, geometry_vertex const)->normal, &new_mesh_vertex.m_normal);
		new_mesh_vertex.m_texcoord = TAG_BLOCK_GET_ELEMENT(&data->section->raw_vertices, raw_vertex_index, geometry_vertex const)->texcoord;
		m_intermediate_vertices.push_back(new_vertex);
		m_vertices.push_back(new_mesh_vertex);
		data->vertex_indices[raw_vertex_index] = intermediate_vertex_index;
	}
}

void c_lightmap_geometry::add_triangle(s_add_part_data *data, long strip_index, long raw_vertex_index0, long raw_vertex_index1, long raw_vertex_index2)
{
	long triangle_index;
	c_lightmap_triangle new_triangle;
	c_lightmap_mesh_triangle new_mesh_triangle;
	long triangle_indices[k_vertices_per_triangle_count];

	triangle_indices[0] = data->vertex_indices[raw_vertex_index0];
	triangle_indices[1] = data->vertex_indices[raw_vertex_index1];
	triangle_indices[2] = data->vertex_indices[raw_vertex_index2];

	triangle_index = m_triangles.size();
	new_mesh_triangle.m_vertex_indices[0] = triangle_indices[0];
	new_mesh_triangle.m_vertex_indices[1] = triangle_indices[1];
	new_mesh_triangle.m_vertex_indices[2] = triangle_indices[2];
	new_mesh_triangle.m_material_index = data->material_index;
	new_triangle.m_section_index = data->section_index;
	new_triangle.m_section_solid_triangle_index = data->solid_triangle_count++;
	new_triangle.m_strip_index = strip_index;
	new_triangle.m_part_index = data->part_index;
	new_triangle.m_sky_region_index = data->sky_region_index;
	SET_FLAG(new_mesh_triangle.m_flags, c_lightmap_mesh_triangle::_transparent_bit, data->transparent);
	SET_FLAG(new_mesh_triangle.m_flags, c_lightmap_mesh_triangle::_opaque_bit, data->opaque);
	SET_FLAG(new_mesh_triangle.m_flags, c_lightmap_mesh_triangle::_alpha_tested_bit, data->alpha_tested);
	SET_FLAG(new_mesh_triangle.m_flags, c_lightmap_mesh_triangle::_unlit_bit, data->unlit);
	SET_FLAG(new_mesh_triangle.m_flags, c_lightmap_mesh_triangle::_unrasterized_bit, data->unrasterized);
	SET_FLAG(new_mesh_triangle.m_flags, c_lightmap_mesh_triangle::_dislikes_photons_bit, data->dislikes_photons);
	SET_FLAG(new_mesh_triangle.m_flags, c_lightmap_mesh_triangle::_ignored_by_lightmapper_bit, data->ignored_by_lightmapper);

	plane3d_from_points(&new_mesh_triangle.m_plane, &m_vertices[new_mesh_triangle.m_vertex_indices[0]].m_position, &m_vertices[new_mesh_triangle.m_vertex_indices[1]].m_position, &m_vertices[new_mesh_triangle.m_vertex_indices[2]].m_position);
	if (fabs(new_mesh_triangle.m_plane.n.i) > fabs(new_mesh_triangle.m_plane.n.j))
	{
		if (fabs(new_mesh_triangle.m_plane.n.i) > fabs(new_mesh_triangle.m_plane.n.k))
		{
			new_mesh_triangle.m_projection = _x;
		}
		else
		{
			new_mesh_triangle.m_projection = _z;
		}
	}
	else
	{
		if (fabs(new_mesh_triangle.m_plane.n.j) > fabs(new_mesh_triangle.m_plane.n.k))
		{
			new_mesh_triangle.m_projection = _y;
		}
		else
		{
			new_mesh_triangle.m_projection = _z;
		}
	}

	switch (new_mesh_triangle.m_projection)
	{
	case _x:
		new_mesh_triangle.m_projected_area = (m_vertices[new_mesh_triangle.m_vertex_indices[0]].m_position.y - m_vertices[new_mesh_triangle.m_vertex_indices[1]].m_position.y) * (m_vertices[new_mesh_triangle.m_vertex_indices[2]].m_position.z - m_vertices[new_mesh_triangle.m_vertex_indices[1]].m_position.z)
			- (m_vertices[new_mesh_triangle.m_vertex_indices[0]].m_position.z - m_vertices[new_mesh_triangle.m_vertex_indices[1]].m_position.z) * (m_vertices[new_mesh_triangle.m_vertex_indices[2]].m_position.y - m_vertices[new_mesh_triangle.m_vertex_indices[1]].m_position.y);
		break;
	case _y:
		new_mesh_triangle.m_projected_area = (m_vertices[new_mesh_triangle.m_vertex_indices[0]].m_position.z - m_vertices[new_mesh_triangle.m_vertex_indices[1]].m_position.z) * (m_vertices[new_mesh_triangle.m_vertex_indices[2]].m_position.x - m_vertices[new_mesh_triangle.m_vertex_indices[1]].m_position.x)
			- (m_vertices[new_mesh_triangle.m_vertex_indices[0]].m_position.x - m_vertices[new_mesh_triangle.m_vertex_indices[1]].m_position.x) * (m_vertices[new_mesh_triangle.m_vertex_indices[2]].m_position.z - m_vertices[new_mesh_triangle.m_vertex_indices[1]].m_position.z);
		break;
	case _z:
		new_mesh_triangle.m_projected_area = (m_vertices[new_mesh_triangle.m_vertex_indices[0]].m_position.x - m_vertices[new_mesh_triangle.m_vertex_indices[1]].m_position.x) * (m_vertices[new_mesh_triangle.m_vertex_indices[2]].m_position.y - m_vertices[new_mesh_triangle.m_vertex_indices[1]].m_position.y)
			- (m_vertices[new_mesh_triangle.m_vertex_indices[0]].m_position.y - m_vertices[new_mesh_triangle.m_vertex_indices[1]].m_position.y) * (m_vertices[new_mesh_triangle.m_vertex_indices[2]].m_position.x - m_vertices[new_mesh_triangle.m_vertex_indices[1]].m_position.x);
		break;
	}

	for (long side_index = 0; side_index < k_vertices_per_triangle_count; side_index++)
	{
		long new_edge_index = m_edges.size();
		c_lightmap_edge new_edge(triangle_indices[side_index], triangle_indices[(side_index + 1) % k_vertices_per_triangle_count]);

		new_edge.m_length = distance3d(&m_vertices[new_edge.m_vertex_indices[0]].m_position, &m_vertices[new_edge.m_vertex_indices[1]].m_position);
		if (data->edge_indices.find(new_edge.m_vertex_indices[0]) == data->edge_indices.end())
		{
			std::vector<long, c_lightmap_allocator<long> > vertex_edges(1, new_edge_index);

			data->edge_indices[new_edge.m_vertex_indices[0]] = vertex_edges;
			new_edge.add_triangle_index(triangle_index);
			new_triangle.m_edge_indices[side_index] = new_edge_index;
			m_edges.push_back(new_edge);
		}
		else
		{
			std::vector<long, c_lightmap_allocator<long> > &edge_indices = data->edge_indices[new_edge.m_vertex_indices[0]];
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
	m_mesh_triangles.push_back(new_mesh_triangle);
}

long c_lightmap_geometry::other_triangle_index_from_edge(long edge_index, long triangle_index, bool triangle_side)
{
	c_lightmap_edge const *edge;
	long other_triangle_index = NONE;
	long input_triangle_side = triangle_side != 0;
	long other_triangle_side = !triangle_side;

	match_assert(THIS_FILE, 2113, edge_index>=0 && edge_index<m_edges.size());
	edge = &m_edges[edge_index];
	match_assert(THIS_FILE, 2116, EDGE_TRIANGLE_DESIGNATOR_INDEX(edge->m_triangle_designators[input_triangle_side])==triangle_index);

	if (edge->m_shared_edge_index != NONE)
	{
		c_lightmap_edge const *shared_edge = &m_edges[edge->m_shared_edge_index];
		long other_triangle_designator = shared_edge->m_triangle_designators[other_triangle_side];

		match_assert(THIS_FILE, 2123, other_triangle_designator!=NONE);
		other_triangle_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(other_triangle_designator);
	}
	else
	{
		long other_triangle_designator = edge->m_triangle_designators[other_triangle_side];

		if (other_triangle_designator != NONE)
		{
			other_triangle_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(other_triangle_designator);
		}
	}

	return other_triangle_index;
}

void c_lightmap_geometry::get_triangle_neighbors(long triangle_index, long *neighbor_indices)
{
	long side_index;

	match_assert(THIS_FILE, 2146, triangle_index>=0 && triangle_index<m_triangles.size());

	c_lightmap_triangle const *triangle = &m_triangles[triangle_index];

	for (side_index = 0; side_index < k_vertices_per_triangle_count; side_index++)
	{
		long edge_designator = triangle->m_edge_designators[side_index];
		long edge_index = TRIANGLE_EDGE_DESIGNATOR_INDEX(edge_designator);

		match_assert(THIS_FILE, 2156, edge_designator!=NONE);
		edge_index = TRIANGLE_EDGE_DESIGNATOR_INDEX(edge_designator);

		c_lightmap_edge const *edge = &m_edges[edge_index];
		long neighbor_index = other_triangle_index_from_edge(edge_index, triangle_index, TRIANGLE_EDGE_DESIGNATOR_SIDE(edge_designator));

		neighbor_indices[side_index] = neighbor_index;
	}
}

void c_lightmap_geometry::add_triangle_to_error_report(error_report_state *errors, long report_index, long triangle_index, bool outline, real_argb_color const *color)
{
	c_lightmap_mesh_triangle const *triangle = &m_mesh_triangles[triangle_index];

	if (outline)
	{
		errors->add_triangle_outline(report_index, &m_vertices[triangle->m_vertex_indices[0]].m_position, &m_vertices[triangle->m_vertex_indices[1]].m_position, &m_vertices[triangle->m_vertex_indices[2]].m_position, color);
	}
	else
	{
		errors->add_triangle(report_index, &m_vertices[triangle->m_vertex_indices[0]].m_position, &m_vertices[triangle->m_vertex_indices[1]].m_position, &m_vertices[triangle->m_vertex_indices[2]].m_position, color);
	}
}

bool c_lightmap_material::passes_alpha_test(real_point2d const *texcoord) const
{
	unsigned long pixel = 0xFFFFFFFF;

	if (m_alphatest_map)
	{
		pixel = bitmap_2d_get_pixel(m_alphatest_map, texcoord, 1.0f);
	}

	return (pixel >> 24) != 0;
}

void c_lightmap_material::get_transmission(real_point2d const *texcoord, real_linear_rgb_color *transmission) const
{
	unsigned long pixel = 0xFFFFFFFF;
	real_argb_color translucent_map_color;
	real_linear_rgb_color linear_translucent_map_color;

	if (m_translucent_map)
	{
		pixel = bitmap_2d_get_pixel(m_translucent_map, texcoord, 1.0f);
	}
	pixel32_to_real_argb_color(pixel, &translucent_map_color);
	color_degamma(&translucent_map_color.rgb, &linear_translucent_map_color);

	real alpha = m_translucent_alpha * translucent_map_color.alpha;

	transmission->red = m_translucent_color.red * linear_translucent_map_color.red * alpha + (1.0f - alpha);
	transmission->green = m_translucent_color.green * linear_translucent_map_color.green * alpha + (1.0f - alpha);
	transmission->blue = m_translucent_color.blue * linear_translucent_map_color.blue * alpha + (1.0f - alpha);
}

real c_incident_radiosity_mixer::add(real_vector3d const *render_vector, real weight)
{
	real_vector3d normalized_render_vector = *render_vector;
	real length = normalize3d(&normalized_render_vector);
	real directedness = (length - k_minimum_incident_radiosity_length) / (1.0f - k_minimum_incident_radiosity_length);
	real adjusted_weight;
	real_vector3d adjusted_vector;

	directedness = PIN(directedness, 0.0f, 1.0f);
	adjusted_weight = pow(directedness, 2.0f) * weight;
	if (adjusted_weight < 0.0f)
	{
		wprintf(c_string_resource(3843).c_str());
	}

	scale_vector3d(&normalized_render_vector, adjusted_weight, &adjusted_vector);
	add_vectors3d(&m_vector, &adjusted_vector, &m_vector);
	m_length += length * adjusted_weight;
	m_weight += adjusted_weight;

	return adjusted_weight;
}

void c_incident_radiosity_mixer::get_mean(real_vector3d *mean, real_vector3d const *normal) const
{
	if (m_weight > _real_epsilon)
	{
		real mean_length = m_length / m_weight;

		*mean = m_vector;
		normalize3d(mean);
		scale_vector3d(mean, mean_length, mean);
	}
	else
	{
		scale_vector3d(normal, k_minimum_incident_radiosity_length, mean);
	}
}

/* nothing calls it: add_section repeats the test */
bool geometry_part_is_opaque(geometry_part const *part)
{
	bool opaque = false;

	if (part->type == _geometry_part_type_opaque_shadow_casting || part->type == _geometry_part_type_opaque_non_shadowing)
	{
		opaque = true;
	}

	return opaque;
}

static void material_get_bitmap_size(geometry_material const *material, real_vector2d *size)
{
	long bitmap_group_index = geometry_material_get_diffuse_map_index(material);

	set_real_vector2d(size, 128.0f, 128.0f);
	if (bitmap_group_index != NONE)
	{
		bitmap_group const *bitmap_group = bitmap_group_get(bitmap_group_index);

		if (bitmap_group->bitmaps.count > 0)
		{
			bitmap_data *bitmap = bitmap_group_try_and_get_bitmap(bitmap_group_index, 0);

			if (bitmap)
			{
				set_real_vector2d(size, bitmap->width, bitmap->height);
			}
		}
	}
}

/* The sky of the cluster on either side of the surface. */
static long sky_index_from_surface(long surface_index)
{
	structure_bsp *structure = global_structure_bsp_get();
	collision_bsp const *bsp = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2342, structure)->collision_bsp, 0, collision_bsp const);
	collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, collision_surface const);
	real_plane3d surface_plane;
	real_point3d centroid;
	long corner_count = 0;
	long edge_index = surface->first_edge_index;
	long sky_index = NONE;

	bsp3d_get_plane_from_designator(&bsp->bsp3d, surface->plane_designator, &surface_plane);
	set_real_point3d(&centroid, 0.0f, 0.0f, 0.0f);

	do
	{
		collision_edge const *edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, collision_edge const);
		bool side = edge->surface_indices[1] == surface_index;
		collision_vertex const *vertex = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[!side], collision_vertex const);

		add_vectors3d((real_vector3d const *)&centroid, (real_vector3d const *)&vertex->point, (real_vector3d *)&centroid);
		corner_count++;
		edge_index = edge->edge_indices[side];
	}
	while (edge_index != surface->first_edge_index);

	scale_vector3d((real_vector3d const *)&centroid, 1.0f / corner_count, (real_vector3d *)&centroid);

	for (long side_index = 0; side_index < 2; side_index++)
	{
		real_point3d test_point;
		long leaf_index = NONE;

		point_from_line3d(&centroid, &surface_plane.n, side_index ? 0.01f : -0.01f, &test_point);
		if (collision_bsp_find_leaf_for_sphere(bsp, &test_point, 0.01f, &leaf_index))
		{
			structure_leaf const *leaf = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2384, structure)->leaves, leaf_index, structure_leaf const);

			if (leaf->cluster_index != NONE)
			{
				structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2388, structure)->clusters, leaf->cluster_index, structure_cluster const);

				if (cluster->scenario_sky_palette_index != NONE)
				{
					sky_index = cluster->scenario_sky_palette_index;
					break;
				}
			}
		}
	}

	return sky_index;
}
