/* ---------- headers */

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
#define MAXIMUM_SHARED_EDGE_NORMAL_ANGLE degrees_to_radians(5.0f)

/* half a texel of a bitmap with 256 pixels */
#define SHARED_EDGE_TEXCOORD_TOLERANCE (1.0f / 512.0f)

#define INDIRECT_ILLUMINATION_ENTRY_OFFSET 0.0001f
#define INDIRECT_ILLUMINATION_SURFACE_OFFSET 0.001f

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
#define INDIRECT_ILLUMINATION_ROW_OFFSET(side_count, row_index) ((row_index) * (2 * (side_count) - (row_index) + 1) / 2)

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

/* ---------- globals */

static long shared_edge_report_index = NONE;

/* ---------- code */

static bool geometry_part_is_solid(geometry_part const *part)
{
	return part->type == _geometry_part_type_opaque_shadow_casting || part->type == _geometry_part_type_opaque_non_shadowing || part->type == _geometry_part_type_transparent;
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

inline real degrees_to_radians(real angle)
{
	return angle * 0.017453292f;
}

static inline bool points_match(real_point3d const *point0, real_point3d const *point1)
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
	real x0 = texcoord0->x - real_to_long_round(texcoord0->x);
	real y0 = texcoord0->y - real_to_long_round(texcoord0->y);
	real x1 = texcoord1->x - real_to_long_round(texcoord1->x);
	real y1 = texcoord1->y - real_to_long_round(texcoord1->y);
	bool match = fabs(fabs(x0) - fabs(x1)) < SHARED_EDGE_TEXCOORD_TOLERANCE && fabs(fabs(y0) - fabs(y1)) < SHARED_EDGE_TEXCOORD_TOLERANCE;

	return match;
}

bool c_lightmap_material::passes_alpha_test(real_point2d const *texcoord) const
{
	unsigned long pixel = 0xFFFFFFFF;

	if (m_alphatest_map)
	{
		pixel = bitmap_2d_get_pixel(m_alphatest_map, texcoord, 1.0f);
	}

	return (pixel & 0xFF000000) != 0;
}

real_linear_rgb_color *c_lightmap_material::get_transmission(real_point2d const *texcoord, real_linear_rgb_color *transmission) const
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

	real alpha = translucent_map_color.alpha * m_translucent_alpha;

	transmission->red = linear_translucent_map_color.red * m_translucent_color.red * alpha + (1.0f - alpha);
	transmission->green = linear_translucent_map_color.green * m_translucent_color.green * alpha + (1.0f - alpha);
	transmission->blue = linear_translucent_map_color.blue * m_translucent_color.blue * alpha + (1.0f - alpha);

	return transmission;
}

/* The sky of the cluster on either side of the surface. */
static long sky_index_from_surface(long surface_index)
{
	structure_bsp const *structure = global_structure_bsp_get();
	collision_bsp const *bsp = TAG_BLOCK_GET_ELEMENT(&structure->collision_bsp, 0, collision_bsp const);
	collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, collision_surface const);
	long sky_index = NONE;
	long corner_count = 0;
	long edge_index = surface->first_edge_index;
	real_plane3d surface_plane;
	real_point3d centroid;

	bsp3d_get_plane_from_designator(&bsp->bsp3d, surface->plane_designator, &surface_plane);
	set_real_point3d(&centroid, 0.0f, 0.0f, 0.0f);

	do
	{
		collision_edge const *edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, collision_edge const);
		bool side = edge->surface_indices[1] == surface_index;
		collision_vertex const *vertex = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[!side], collision_vertex const);

		centroid.x += vertex->point.x;
		centroid.y += vertex->point.y;
		centroid.z += vertex->point.z;
		corner_count++;
		edge_index = edge->edge_indices[side];
	}
	while (edge_index != surface->first_edge_index);

	double scale = 1.0f / corner_count;

	centroid.x *= scale;
	centroid.y *= scale;
	centroid.z *= scale;

	for (long side_index = 0; side_index < 2; side_index++)
	{
		long leaf_index = NONE;
		real_point3d test_point;

		point_from_line3d(&centroid, &surface_plane.n, side_index ? 0.01f : -0.01f, &test_point);
		if (collision_bsp_find_leaf_for_sphere(bsp, &test_point, 0.01f, &leaf_index))
		{
			short cluster_index = TAG_BLOCK_GET_ELEMENT(&structure->leaves, leaf_index, structure_leaf const)->cluster_index;

			if (cluster_index != NONE)
			{
				structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster const);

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

c_lightmap_intermediate_geometry::c_lightmap_intermediate_geometry()
{
	m_material_block = NULL;
	m_maximum_section_index = NONE;
}

bool c_lightmap_intermediate_geometry::add_materials(tag_block const *materials)
{
	m_material_block = materials;

	if (materials)
	{
		long material_count = materials->count;

		m_materials.reserve(material_count);
		for (long material_index = 0; material_index < material_count; material_index++)
		{
			geometry_material const *geometry_material = TAG_BLOCK_GET_ELEMENT(m_material_block, material_index, struct geometry_material const);
			c_lightmap_material material;
			long const property_names[] = {_lightmap_shader_property_diffuse_map, _lightmap_shader_property_alphatest_map, _lightmap_shader_property_translucent_map};
			bitmap_data const **property_targets[] = {&material.m_diffuse_map, &material.m_alphatest_map, &material.m_translucent_map};

			material.m_resolution_scale = geometry_material_get_lightmap_resolution_scale(geometry_material) * global_lightmap_control.luminels_per_world_unit;
			material.m_diffuse_scale = pow(geometry_material_get_lightmap_diffuse_scale(geometry_material) * global_lightmap_control.diffuse_map_scale, 2.2f);
			material.m_foliage_scale = geometry_material_get_lightmap_foliage_scale(geometry_material);
			material.m_ignored_by_lightmapper = false;

			for (unsigned long map_index = 0; map_index < NUMBEROF(property_targets); map_index++)
			{
				long bitmap_group_index = NONE;

				if (geometry_material->shader.index != NONE)
				{
					s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, geometry_material->shader.index);

					shader_get_property(&shader->parameters, shader->shader_template.index, _shader_parameter_type_bitmap, property_names[map_index], &bitmap_group_index);
				}

				if (bitmap_group_index != NONE)
				{
					bitmap_group const *texture_group = bitmap_group_get(bitmap_group_index);

					*property_targets[map_index] = TAG_BLOCK_GET_ELEMENT(&texture_group->bitmaps, 0, bitmap_data const);
				}
				else
				{
					*property_targets[map_index] = NULL;
				}
			}

			if (geometry_material->shader.index != NONE)
			{
				s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, geometry_material->shader.index);
				unsigned long available_layer_flags = shader_get_available_layers(geometry_material->shader.index, 0);
				real_rgb_color temp_translucent_color;

				set_real_rgb_color(&temp_translucent_color, 1.0f, 1.0f, 1.0f);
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

bool c_lightmap_intermediate_geometry::finish_building(tag_block *errors, long object_index)
{
	m_object_index = object_index;
	resolve_non_manifold_edges();
	find_shared_edges();
	construct_designators();
	compute_validity();
	compute_two_sided_triangles();
	compute_plucker_coordinates();

	return true;
}

bool c_lightmap_intermediate_geometry::has_triangles() const
{
	return m_triangles.size() > 0;
}

real c_lightmap_intermediate_geometry::get_triangle_lightmap_resolution_scale(long triangle_index) const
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

real c_lightmap_intermediate_geometry::get_triangle_lightmap_diffuse_scale(long triangle_index) const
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

bitmap_data const *c_lightmap_intermediate_geometry::get_triangle_diffuse_map(long triangle_index) const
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

bool c_lightmap_intermediate_geometry::triangle_dislikes_photons(long triangle_index) const
{
	bool dislikes_photons = false;

	if (triangle_index >= 0 && triangle_index < m_triangles.size())
	{
		c_lightmap_mesh_triangle const *triangle = &m_mesh_triangles[triangle_index];

		dislikes_photons = triangle->test_flag(c_lightmap_mesh_triangle::_dislikes_photons_bit);
	}

	return dislikes_photons;
}

bool c_lightmap_intermediate_geometry::vertices_match(long vertex_index0, long vertex_index1) const
{
	c_lightmap_mesh_vertex const *vertex0 = &m_vertices[vertex_index0];
	c_lightmap_mesh_vertex const *vertex1 = &m_vertices[vertex_index1];

	bool match = false;

	if (csmemcmp(&vertex0->m_position, &vertex1->m_position, sizeof(real_point3d)) == 0
		&& normals_match(&vertex1->m_normal, &vertex0->m_normal)
		&& texcoords_match(&vertex0->m_texcoord, &vertex1->m_texcoord))
	{
		match = true;
	}

	return match;
}

void c_lightmap_intermediate_geometry::resolve_non_manifold_edges()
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
			long paired_triangle_num = NONE;
			real_vector3d index0_normal = m_mesh_triangles[triangle_index].m_plane.n;

			for (long triangle_num = 0; triangle_num < edge->m_triangle_index_count; triangle_num++)
			{
				real_vector3d triangle_normal = m_mesh_triangles[edge->m_triangle_indices[triangle_num]].m_plane.n;

				if (dot_product3d(&triangle_normal, &index0_normal) > -1.1f)
				{
					paired_triangle_num = triangle_num;
				}
			}
			match_assert(THIS_FILE, 225, paired_triangle_num!=NONE);

			long paired_triangle_index = edge->remove_triangle_num(paired_triangle_num);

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
			c_lightmap_mesh_triangle const *triangle0 = &m_mesh_triangles[edge->m_triangle_indices[0]];
			c_lightmap_mesh_triangle const *triangle1 = &m_mesh_triangles[edge->m_triangle_indices[1]];
			bool edge_side0 = triangle0->get_edge_side(edge->m_vertex_indices[0], edge->m_vertex_indices[1]);
			bool edge_side1 = triangle1->get_edge_side(edge->m_vertex_indices[0], edge->m_vertex_indices[1]);

			if (edge_side0 == edge_side1)
			{
				long new_edge_index = m_edges.size();
				c_lightmap_intermediate_edge new_edge(edge->m_vertex_indices[0], edge->m_vertex_indices[1]);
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

void c_lightmap_intermediate_geometry::find_shared_edges()
{
	if (m_maximum_section_index != NONE)
	{
		long edge_count = m_edges.size();
		std::vector<long, c_lightmap_allocator<long> > edge_indices(edge_count);

		for (long unsorted_index = 0; unsorted_index < edge_count; unsorted_index++)
		{
			edge_indices[unsorted_index] = unsorted_index;
		}
		qsort_elements(&edge_indices[0], edge_count, sizeof(long), compare_edges, this);

		lightmap_progress_new("building shared edges");
		for (long index = 0; index < edge_count; index++)
		{
			long edge_index = edge_indices[index];
			c_lightmap_intermediate_edge *edge = &m_edges[edge_index];
			long material_index = m_mesh_triangles[edge->m_triangle_indices[0]].m_material_index;

			lightmap_progress_update(index, edge_count);
			long shared_edge_index = edge->m_shared_edge_index;

			if (shared_edge_index == NONE && edge->m_triangle_indices[1] == NONE)
			{
				long side = get_filled_triangle_side(edge_index, edge->m_triangle_indices[0]);

				for (long other_index = index + 1; other_index < edge_count; other_index++)
				{
					long other_edge_index = edge_indices[other_index];
					c_lightmap_intermediate_edge *other_edge = &m_edges[other_edge_index];
					long other_material_index = m_mesh_triangles[other_edge->m_triangle_indices[0]].m_material_index;

					if (compare_edges_full(edge_index, other_edge_index, this) != 0)
					{
						break;
					}

					if (material_index == other_material_index && other_edge->m_shared_edge_index == NONE && other_edge->m_triangle_indices[1] == NONE)
					{
						long other_side = get_filled_triangle_side(other_edge_index, other_edge->m_triangle_indices[0]);
						bool shared = false;

						bool match = points_match(&m_vertices[edge->m_vertex_indices[0]].m_position, &m_vertices[other_edge->m_vertex_indices[0]].m_position)
							&& points_match(&m_vertices[edge->m_vertex_indices[1]].m_position, &m_vertices[other_edge->m_vertex_indices[1]].m_position)
							&& normals_match(&m_vertices[edge->m_vertex_indices[0]].m_normal, &m_vertices[other_edge->m_vertex_indices[0]].m_normal)
							&& normals_match(&m_vertices[edge->m_vertex_indices[1]].m_normal, &m_vertices[other_edge->m_vertex_indices[1]].m_normal);

						if (match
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
							std::swap(other_edge->m_vertex_indices[0], other_edge->m_vertex_indices[1]);
							shared = true;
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

void c_lightmap_intermediate_geometry::construct_designators()
{
	long triangle_count = m_triangles.size();

	for (long triangle_index = 0; triangle_index < triangle_count; triangle_index++)
	{
		c_lightmap_mesh_triangle *mesh_triangle = &m_mesh_triangles[triangle_index];
		c_lightmap_intermediate_triangle *triangle = &m_triangles[triangle_index];

		for (long side_index = 0; side_index < k_vertices_per_triangle_count; side_index++)
		{
			long edge_index = triangle->m_edge_indices[side_index];
			match_assert(THIS_FILE, 504, edge_index!=NONE);

			c_lightmap_intermediate_edge *edge = &m_edges[edge_index];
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

			triangle->m_edge_designators[side_index] = TRIANGLE_EDGE_DESIGNATOR_BUILD(edge_index, edge_side);
			edge->add_triangle_designator(triangle_index, side_index, edge_side);
		}
	}
}

void c_lightmap_intermediate_geometry::compute_validity()
{
	long triangle_count = m_triangles.size();

	for (long triangle_index = 0; triangle_index < triangle_count; triangle_index++)
	{
		c_lightmap_intermediate_triangle *triangle = &m_triangles[triangle_index];
		c_lightmap_mesh_triangle *mesh_triangle = &m_mesh_triangles[triangle_index];

		for (long side_index = 0; side_index < k_vertices_per_triangle_count; side_index++)
		{
			long edge_index = triangle->m_edge_indices[side_index];
			match_assert(THIS_FILE, 546, edge_index!=NONE);

			c_lightmap_intermediate_edge *edge = &m_edges[edge_index];

			if (distance3d(&m_vertices[edge->m_vertex_indices[0]].m_position, &m_vertices[edge->m_vertex_indices[1]].m_position) == 0.0f)
			{
				SET_FLAG(mesh_triangle->m_flags, c_lightmap_mesh_triangle::_valid_bit, false);
				break;
			}
		}
	}
}

/* Finds the pairs of triangles that are the two faces of one sheet. */
void c_lightmap_intermediate_geometry::compute_two_sided_triangles(long first_triangle_index, long end_triangle_index)
{
	for (long triangle_index = first_triangle_index; triangle_index < end_triangle_index; triangle_index++)
	{
		c_lightmap_mesh_triangle *triangle = &m_mesh_triangles[triangle_index];

		if (triangle->test_flag(c_lightmap_mesh_triangle::_valid_bit))
		{
			for (long other_triangle_index = first_triangle_index; other_triangle_index < triangle_index; other_triangle_index++)
			{
				c_lightmap_mesh_triangle *other_triangle = &m_mesh_triangles[other_triangle_index];

				if (other_triangle->test_flag(c_lightmap_mesh_triangle::_valid_bit)
					&& other_triangle->m_two_sided_triangle_index == NONE
					&& dot_product3d(&triangle->m_plane.n, &other_triangle->m_plane.n) < -0.99f
					&& fabs(other_triangle->m_plane.d + triangle->m_plane.d) < 0.01f)
				{
					long other_corner;

					for (other_corner = 0; other_corner < k_vertices_per_triangle_count; other_corner++)
					{
						if (realpoint3dcmp(&m_vertices[triangle->m_vertex_indices[0]].m_position, &m_vertices[other_triangle->m_vertex_indices[other_corner]].m_position))
						{
							break;
						}
					}

					if (other_corner != k_vertices_per_triangle_count)
					{
						long corner;

						/* the other face goes around the other way */
						for (corner = 1; corner < k_vertices_per_triangle_count; corner++)
						{
							if (--other_corner == NONE)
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

void c_lightmap_intermediate_geometry::compute_two_sided_triangles()
{
	long material_index = NONE - 1;
	long triangle_count = m_triangles.size();
	long first_triangle_index = NONE;
	long triangle_index;

	lightmap_progress_new("computing two-sided triangles");
	for (triangle_index = 0; triangle_index < triangle_count; triangle_index++)
	{
		if (triangle_index % 10u == 0)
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

void c_lightmap_intermediate_geometry::compute_plucker_coordinates()
{
	long edge_count = m_edges.size();

	for (long edge_index = 0; edge_index < edge_count; edge_index++)
	{
		c_lightmap_intermediate_edge const *edge = &m_edges[edge_index];
		c_lightmap_mesh_vertex const *vertex0 = &m_vertices[edge->m_vertex_indices[0]];
		c_lightmap_mesh_vertex const *vertex1 = &m_vertices[edge->m_vertex_indices[1]];
		s_plucker_coordinates plucker_edge;

		plucker_coordinates_from_points(&vertex0->m_position, &vertex1->m_position, &plucker_edge);
		for (long edge_side = 0; edge_side < k_sides_per_edge_count; edge_side++)
		{
			long triangle_designator = edge->m_triangle_designators[edge_side];

			if (triangle_designator != NONE)
			{
				long triangle_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(triangle_designator);
				c_lightmap_mesh_triangle *mesh_triangle = &m_mesh_triangles[triangle_index];
				c_lightmap_intermediate_triangle const *triangle = &m_triangles[triangle_index];

				for (long side_index = 0; side_index < k_edges_per_triangle_count; side_index++)
				{
					long edge_designator = triangle->m_edge_designators[side_index];
					bool reversed = TRIANGLE_EDGE_DESIGNATOR_SIDE(edge_designator);

					if (TRIANGLE_EDGE_DESIGNATOR_INDEX(edge_designator) == edge_index)
					{
						mesh_triangle->m_side_plucker_coordinates[side_index] = plucker_edge;
						SET_FLAG(mesh_triangle->m_flags, c_lightmap_mesh_triangle::_first_side_reversed_bit + side_index, reversed);
						break;
					}
				}
			}
		}
	}
}

long c_lightmap_intermediate_geometry::get_filled_triangle_side(long edge_index, long triangle_index) const
{
	c_lightmap_intermediate_triangle const *triangle = &m_triangles[triangle_index];
	c_lightmap_mesh_triangle const *mesh_triangle = &m_mesh_triangles[triangle_index];
	long triangle_side = NONE;

	for (long side_index = 0; side_index < k_vertices_per_triangle_count; side_index++)
	{
		if (triangle->m_edge_indices[side_index] == edge_index)
		{
			match_assert(THIS_FILE, 736, edge_index!=NONE);

			c_lightmap_intermediate_edge const *edge = &m_edges[edge_index];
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

			triangle_side = edge_side ? 1 : 0;
			break;
		}
	}
	match_assert(THIS_FILE, 757, triangle_side!=NONE);

	return triangle_side;
}

/* Computes the indirect light at points that lie evenly on every triangle, about four world units apart. */
void c_lightmap_intermediate_geometry::compute_indirect_illumination_entries(i_nug_owner *proxy, c_indirect_illumination_entries *entries, real_matrix4x3 const *transform, char const *description, bool only_reserve)
{
	long triangle_count = m_triangles.size();
	char buff[1024];

	sprintf(buff, "computing ii entries for %s", description);
	lightmap_progress_new(buff);
	for (long triangle_index = 0; triangle_index < triangle_count; triangle_index++)
	{
		c_lightmap_intermediate_triangle *triangle = &m_triangles[triangle_index];
		c_lightmap_mesh_triangle const *mesh_triangle = &m_mesh_triangles[triangle_index];
		i_nug_owner *triangle_proxy = proxy;

		if (!triangle_proxy)
		{
			c_structure_proxy *structure_proxy = global_lightmap_control.world_proxy->m_structure_proxy;

			triangle_proxy = triangle->m_section_index < structure_proxy->m_sections.size() ? (i_nug_owner *)structure_proxy->m_sections[triangle->m_section_index] : structure_proxy;
		}

		if (triangle_index % 100 == 0)
		{
			lightmap_progress_update(triangle_index, triangle_count);
		}

		if (!mesh_triangle->test_flag(c_lightmap_mesh_triangle::_transparent_bit)
			&& mesh_triangle->test_flag(c_lightmap_mesh_triangle::_opaque_bit)
			&& !mesh_triangle->test_flag(c_lightmap_mesh_triangle::_unlit_bit))
		{
			real surface_offset = INDIRECT_ILLUMINATION_SURFACE_OFFSET;
			real average_length = (distance3d(&m_vertices[mesh_triangle->m_vertex_indices[0]].m_position, &m_vertices[mesh_triangle->m_vertex_indices[1]].m_position) + distance3d(&m_vertices[mesh_triangle->m_vertex_indices[2]].m_position, &m_vertices[mesh_triangle->m_vertex_indices[0]].m_position)) / 2.0f;
			real maximum_scale = 2.0f;
			real scale = MIN(maximum_scale, get_triangle_lightmap_resolution_scale(triangle_index) * 0.25f);
			real side_length = scale * average_length;
			long side_count = MAX((long)floor(side_length + 0.5f), 2);
			real step = 1.0f / ((side_count - 1) + side_count * 2.0f * INDIRECT_ILLUMINATION_ENTRY_OFFSET);
			long entry_count = (side_count + 1) * side_count / 2;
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

						/* Draws the sample. The program of August 2007 has this switched off block after push_back; that it stands here is inferred from the stack slots. */
						if (false)
						{
							static bool add_debug_report = true;
							static long debug_report_index;
							real_argb_color color;
							real_linear_rgb_color degamma_color;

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
					entries->push_back(entry);
				}
			}
		}
	}
	lightmap_progress_done();
}

/* Interpolates between the three entries around a point of the triangle. */
void c_lightmap_intermediate_geometry::get_indirect_illumination(c_indirect_illumination_entries *entries, long triangle_index, real u, real v, long unused, real_rgb_radiance *radiance) const
{
	c_lightmap_intermediate_triangle const *triangle = &m_triangles[triangle_index];
	c_lightmap_mesh_triangle const *mesh_triangle = &m_mesh_triangles[triangle_index];

	if (!mesh_triangle->test_flag(c_lightmap_mesh_triangle::_unlit_bit))
	{
		long side_count = triangle->m_indirect_illumination_side_count;
		long step_count = side_count - 1;
		real real_step_count = step_count;
		real step = 1.0f / real_step_count;

		u = PIN(u, 0.0f, 1.0f);
		v = PIN(v, 0.0f, 1.0f);

		long u_index = (long)floor(real_step_count * u);
		long v_index = (long)floor(real_step_count * v);

		while (u_index + v_index >= step_count)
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

		real u_fraction = (u - u_index * step) * real_step_count;
		real v_fraction = (v - v_index * step) * real_step_count;

		match_assert(THIS_FILE, 1207, u_index>=0 && v_index>=0);
		if (u_index + v_index + 2 < side_count && u_fraction + v_fraction >= 1.0f)
		{
			long bl_sample_offset = u_index + INDIRECT_ILLUMINATION_ROW_OFFSET(side_count, v_index + 1);
			long br_sample_offset = u_index + INDIRECT_ILLUMINATION_ROW_OFFSET(side_count, v_index + 1) + 1;
			long tr_sample_offset = INDIRECT_ILLUMINATION_ROW_OFFSET(side_count, v_index) + u_index + 1;

			match_assert(THIS_FILE, 1216, br_sample_offset<triangle->m_indirect_illumination_entry_count);
			match_assert(THIS_FILE, 1217, bl_sample_offset<triangle->m_indirect_illumination_entry_count);
			match_assert(THIS_FILE, 1218, tr_sample_offset<triangle->m_indirect_illumination_entry_count);
			long tr_entry_index = triangle->m_first_indirect_illumination_entry_index + tr_sample_offset;
			s_indirect_illumination_entry const *bl_entry = &(*entries)[triangle->m_first_indirect_illumination_entry_index + bl_sample_offset];
			long br_entry_index = triangle->m_first_indirect_illumination_entry_index + br_sample_offset;
			s_indirect_illumination_entry const *br_entry = &(*entries)[br_entry_index];

			shade_vector3d(
				(real_vector3d const *)&br_entry->radiance,
				(real_vector3d const *)&bl_entry->radiance,
				(real_vector3d const *)&(*entries)[tr_entry_index].radiance,
				1.0f - u_fraction,
				1.0f - v_fraction,
				(real_vector3d *)radiance);
		}
		else
		{
			long tl_sample_offset = u_index + INDIRECT_ILLUMINATION_ROW_OFFSET(side_count, v_index);
			long bl_sample_offset = u_index + INDIRECT_ILLUMINATION_ROW_OFFSET(side_count, v_index + 1);
			long tr_sample_offset = u_index + INDIRECT_ILLUMINATION_ROW_OFFSET(side_count, v_index) + 1;

			match_assert(THIS_FILE, 1236, tl_sample_offset<triangle->m_indirect_illumination_entry_count);
			match_assert(THIS_FILE, 1237, bl_sample_offset<triangle->m_indirect_illumination_entry_count);
			match_assert(THIS_FILE, 1238, tr_sample_offset<triangle->m_indirect_illumination_entry_count);
			long bl_entry_index = triangle->m_first_indirect_illumination_entry_index + bl_sample_offset;
			s_indirect_illumination_entry const *tr_entry = &(*entries)[triangle->m_first_indirect_illumination_entry_index + tr_sample_offset];
			long tl_entry_index = triangle->m_first_indirect_illumination_entry_index + tl_sample_offset;
			s_indirect_illumination_entry const *tl_entry = &(*entries)[tl_entry_index];

			shade_vector3d(
				(real_vector3d const *)&tl_entry->radiance,
				(real_vector3d const *)&tr_entry->radiance,
				(real_vector3d const *)&(*entries)[bl_entry_index].radiance,
				u_fraction,
				v_fraction,
				(real_vector3d *)radiance);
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

bool c_lightmap_intermediate_geometry::add_section(geometry_section const *section, long section_index, real_matrix4x3 const *transform, bool force_triangle_list, bool unlit, bool unrasterized)
{
	bool result = false;
	long solid_triangle_count = 0;
	long previous_part_triangles = 0;

	match_assert(THIS_FILE, 1401, m_material_block);
	match_assert(THIS_FILE, 1402, transform);

	m_maximum_section_index = MAX(section_index, m_maximum_section_index);
	m_transform = *transform;

	std::vector<bool, c_lightmap_allocator<bool> > section_vertices_referenced_bitvector(section->raw_vertices.count, false);

	for (long part_index = 0; part_index < section->parts.count; part_index++)
	{
		geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&section->parts, part_index, geometry_part const);
		long material_index = part->material_index;
		geometry_material const *material = TAG_BLOCK_GET_ELEMENT(m_material_block, material_index, geometry_material const);
		bool triangle_strip = false;

		if (!force_triangle_list)
		{
			triangle_strip = !TEST_FLAG(part->flags, _geometry_part_override_triangle_list_bit);
		}

		if (geometry_part_is_solid(part))
		{
			s_add_part_data data;
			word const *indices = TAG_BLOCK_GET_ELEMENT(&section->indices, part->indices_start_index, word const);
			real_vector2d material_size;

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
			data.dislikes_photons = TEST_FLAG(part->flags, _geometry_part_dislikes_photons_bit);
			data.alpha_tested = false;
			data.unlit = unlit;
			data.unrasterized = unrasterized;
			data.ignored_by_lightmapper = TEST_FLAG(part->flags, _geometry_part_ignored_by_lightmapper_bit);
			if (material_index != NONE)
			{
				bitmap_data const *alphatest_map = m_materials[material_index].m_alphatest_map;

				data.alpha_tested = alphatest_map != NULL;
				data.ignored_by_lightmapper = data.ignored_by_lightmapper || m_materials[material_index].m_ignored_by_lightmapper;
			}
			result = result || part->indices_length > 0;

			if (triangle_strip)
			{
				for (long strip_index = 0; strip_index < part->indices_length; strip_index++)
				{
					long vertex_index = indices[strip_index];

					add_section_vertex(&data, vertex_index);
					if (strip_index >= 2)
					{
						word const *triangle_indices = &indices[strip_index - 2];

						if (triangle_indices[0] != triangle_indices[1] && triangle_indices[1] != triangle_indices[2] && triangle_indices[2] != triangle_indices[0])
						{
							bool flip = (strip_index & 1) != 0;

							add_triangle(&data, strip_index, flip ? triangle_indices[1] : triangle_indices[0], flip ? triangle_indices[0] : triangle_indices[1], triangle_indices[2]);
						}
					}
				}
			}
			else
			{
				for (long strip_index = 0; strip_index < part->indices_length; strip_index += k_vertices_per_triangle_count)
				{
					for (long corner = 0; corner < k_vertices_per_triangle_count; corner++)
					{
						long vertex_index = indices[strip_index + corner];

						add_section_vertex(&data, vertex_index);
					}
					add_triangle(&data, strip_index, indices[strip_index], indices[strip_index + 1], indices[strip_index + 2]);
				}
			}

			long part_triangle_count = data.solid_triangle_count - solid_triangle_count;

			solid_triangle_count = data.solid_triangle_count;
			previous_part_triangles += triangle_strip ? part_triangle_count : part->indices_length / k_vertices_per_triangle_count;
		}
	}

	return result;
}

static void mark_lit_surfaces_recursive(tag_block const *bsp2d_nodes, unsigned long *surface_cluster_flags, long cluster_index, short node_index)
{
	while (!TEST_FLAG(node_index, 15))
	{
		bsp2d_node const *node = TAG_BLOCK_GET_ELEMENT(bsp2d_nodes, node_index & 0x7FFF, bsp2d_node const);

		mark_lit_surfaces_recursive(bsp2d_nodes, surface_cluster_flags, cluster_index, node->child_indices[0]);
		node_index = node->child_indices[1];
	}

	short surface_index = node_index & 0x7FFF;

	if (!lightmap_cluster_is_unlit(cluster_index))
	{
		match_assert(THIS_FILE, 1615, surface_index>=0 && surface_index<MAXIMUM_SURFACES_PER_COLLISION_BSP);
		BIT_VECTOR_SET_FLAG(surface_cluster_flags, surface_index, false);
	}
}

/* What remains are the surfaces that can be seen only from clusters that are left out of the lightmaps. */
void find_checkerboard_sky_surfaces(structure_bsp const *structure, unsigned long *surface_bit_vector)
{
	collision_bsp const *bsp = TAG_BLOCK_GET_ELEMENT(&structure->collision_bsp, 0, collision_bsp const);

	csmemset(surface_bit_vector, NONE, BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_SURFACES_PER_COLLISION_BSP) * sizeof(unsigned long));
	printf("finding checkerboard sky surfaces...");
	for (long leaf_index = 0; leaf_index < bsp->leaves.count; leaf_index++)
	{
		long cluster_index = TAG_BLOCK_GET_ELEMENT(&structure->leaves, leaf_index, structure_leaf const)->cluster_index;
		collision_leaf const *leaf = TAG_BLOCK_GET_ELEMENT(&bsp->leaves, leaf_index, collision_leaf const);

		for (long reference_index = leaf->first_bsp2d_reference_index; reference_index < leaf->first_bsp2d_reference_index + leaf->bsp2d_reference_count; reference_index++)
		{
			bsp2d_reference const *reference = TAG_BLOCK_GET_ELEMENT(&bsp->bsp2d_references, reference_index, bsp2d_reference const);

			mark_lit_surfaces_recursive(&bsp->bsp2d.nodes, surface_bit_vector, cluster_index, reference->root_index);
		}
	}
	printf("done\n");
}

/* The surfaces of the sky are only in the collision bsp. Those that are connected and have the same sky are a region. */
void c_lightmap_intermediate_geometry::add_sky_surfaces()
{
	structure_bsp const *structure = global_structure_bsp_get();
	collision_bsp const *bsp = TAG_BLOCK_GET_ELEMENT(&structure->collision_bsp, 0, collision_bsp const);
	s_add_part_data data;
	unsigned long surface_is_checkerboard_bitvector[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_SURFACES_PER_COLLISION_BSP)];
	unsigned long surface_is_sky_bitvector[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_SURFACES_PER_COLLISION_BSP)];
	unsigned long surface_is_visited_bitvector[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_SURFACES_PER_COLLISION_BSP)];
	long sky_region_count = 0;
	long surface_count = bsp->surfaces.count;

	csmemset(surface_is_sky_bitvector, 0, BIT_VECTOR_SIZE_IN_LONGS(surface_count) * sizeof(unsigned long));
	csmemset(surface_is_visited_bitvector, 0, BIT_VECTOR_SIZE_IN_LONGS(surface_count) * sizeof(unsigned long));
	match_assert(THIS_FILE, 1667, m_sky_region_to_sky_index.size()==0);
	find_checkerboard_sky_surfaces(structure, surface_is_checkerboard_bitvector);

	data.vertex_indices.resize(bsp->vertices.count, NONE);
	data.section = NULL;
	set_real_vector2d(&data.bitmap_size, 0.0f, 0.0f);
	data.material_index = NONE;
	data.part_index = NONE;
	data.section_index = NONE;
	data.solid_triangle_count = 0;
	data.transparent = false;
	data.opaque = false;
	data.alpha_tested = false;
	data.dislikes_photons = false;
	data.unlit = false;
	data.unrasterized = false;
	data.ignored_by_lightmapper = false;

	for (long surface_index = 0; surface_index < surface_count; surface_index++)
	{
		collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, collision_surface const);
		structure_collision_material const *material = surface->material_index == NONE ? NULL : TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->collision_materials, surface->material_index, structure_collision_material const);

		bool sky = !material || material->shader.index == NONE && material->old_shader.index == NONE;

		BIT_VECTOR_SET_FLAG(surface_is_sky_bitvector, surface_index, sky);
	}

	while (true)
	{
		long starting_surface_index = NONE;

		for (long surface_index = 0; surface_index < surface_count; surface_index++)
		{
			if (BIT_VECTOR_TEST_FLAG(surface_is_sky_bitvector, surface_index) && !BIT_VECTOR_TEST_FLAG(surface_is_visited_bitvector, surface_index))
			{
				starting_surface_index = surface_index;
				break;
			}
		}

		if (starting_surface_index == NONE)
		{
			break;
		}

		std::vector<long, c_lightmap_allocator<long> > sky_surfaces;
		std::stack<long> sky_surfaces_to_visit;
		long sky_index = NONE;
		bool checkerboard = true;
		char skies_found[MAXIMUM_LIGHTMAP_SKIES];

		csmemset(skies_found, 0, sizeof(skies_found));
		sky_surfaces_to_visit.push(starting_surface_index);
		while (!sky_surfaces_to_visit.empty())
		{
			long local_surface_index = sky_surfaces_to_visit.top();
			collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, local_surface_index, collision_surface const);

			sky_surfaces_to_visit.pop();
			if (!BIT_VECTOR_TEST_FLAG(surface_is_visited_bitvector, local_surface_index))
			{
				if (sky_index == NONE)
				{
					sky_index = sky_index_from_surface(local_surface_index);
					if (sky_index == NONE)
					{
						printf("warn: can't determine sky index for surface %d\n", local_surface_index);
					}
				}

				sky_surfaces.push_back(local_surface_index);
				BIT_VECTOR_SET_FLAG(surface_is_visited_bitvector, local_surface_index, true);
				if (!BIT_VECTOR_TEST_FLAG(surface_is_checkerboard_bitvector, local_surface_index))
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

					if (BIT_VECTOR_TEST_FLAG(surface_is_sky_bitvector, neighbor_surface_index) && !BIT_VECTOR_TEST_FLAG(surface_is_visited_bitvector, neighbor_surface_index))
					{
						sky_surfaces_to_visit.push(neighbor_surface_index);
					}
					edge_index = edge->edge_indices[side];
				}
				while (edge_index != surface->first_edge_index);
			}
		}

		long region_surface_count = sky_surfaces.size();

		data.sky_region_index = sky_region_count;
		m_sky_region_to_sky_index.push_back(sky_index);
		m_sky_region_is_checkerboard.push_back(checkerboard);
		sky_region_count++;

		for (long region_surface_num = 0; region_surface_num < region_surface_count; region_surface_num++)
		{
			long surface_index = sky_surfaces[region_surface_num];
			collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, collision_surface const);
			long edge_index = surface->first_edge_index;
			real_point3d corners[MAXIMUM_VERTICES_PER_COLLISION_SURFACE];
			long corner_indices[MAXIMUM_VERTICES_PER_COLLISION_SURFACE];
			long corner_count = 0;

			do
			{
				collision_edge const *edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, collision_edge const);
				bool side = edge->surface_indices[1] == surface_index;
				collision_vertex const *vertex = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[!side], collision_vertex const);

				match_assert(THIS_FILE, 1821, corner_count<MAXIMUM_VERTICES_PER_COLLISION_SURFACE);
				corner_indices[corner_count] = edge->vertex_indices[!side];
				corners[corner_count] = vertex->point;
				corner_count++;
				edge_index = edge->edge_indices[side];
			}
			while (edge_index != surface->first_edge_index);

			for (long corner = 0; corner < corner_count; corner++)
			{
				add_vertex(&data, corner_indices[corner], &corners[corner], global_up3d, global_origin2d);
				if (corner >= 2)
				{
					add_triangle(&data, surface_index, corner_indices[corner], corner_indices[0], corner_indices[corner - 1]);
				}
			}
		}
	}
}

void c_lightmap_intermediate_geometry::add_vertex(s_add_part_data *data, long vertex_index, real_point3d const *position, real_vector3d const *normal, real_point2d const *texcoord)
{
	if (data->vertex_indices[vertex_index] == NONE)
	{
		long intermediate_vertex_index = m_intermediate_vertices.size();
		c_lightmap_intermediate_vertex new_vertex;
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

void c_lightmap_intermediate_geometry::add_section_vertex(s_add_part_data *data, long raw_vertex_index)
{
	if (data->vertex_indices[raw_vertex_index] == NONE)
	{
		long intermediate_vertex_index = m_intermediate_vertices.size();
		c_lightmap_intermediate_vertex new_vertex;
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

inline real points_distance(real_point3d const *point0, real_point3d const *point1)
{
	real_vector3d v;
	real distance_squared;

	vector_from_points3d(point0, point1, &v);
	distance_squared = v.i * v.i;
	distance_squared += v.j * v.j + v.k * v.k;

	return square_root(distance_squared);
}

void c_lightmap_intermediate_geometry::add_triangle(s_add_part_data *data, long strip_index, long raw_vertex_index0, long raw_vertex_index1, long raw_vertex_index2)
{
	c_lightmap_intermediate_triangle new_triangle;
	c_lightmap_mesh_triangle new_mesh_triangle;
	long triangle_indices[k_vertices_per_triangle_count];

	triangle_indices[0] = data->vertex_indices[raw_vertex_index0];
	triangle_indices[1] = data->vertex_indices[raw_vertex_index1];
	triangle_indices[2] = data->vertex_indices[raw_vertex_index2];

	long triangle_index = m_triangles.size();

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

	plane3d_from_points(&new_mesh_triangle.m_plane, &m_vertices[triangle_indices[0]].m_position, &m_vertices[triangle_indices[1]].m_position, &m_vertices[triangle_indices[2]].m_position);
	if (fabs(new_mesh_triangle.m_plane.n.i) > fabs(new_mesh_triangle.m_plane.n.j))
	{
		new_mesh_triangle.m_projection = fabs(new_mesh_triangle.m_plane.n.i) > fabs(new_mesh_triangle.m_plane.n.k) ? _x : _z;
	}
	else
	{
		new_mesh_triangle.m_projection = fabs(new_mesh_triangle.m_plane.n.j) > fabs(new_mesh_triangle.m_plane.n.k) ? _y : _z;
	}

	switch (new_mesh_triangle.m_projection)
	{
	case _x:
	{
		long vertex_index0 = new_mesh_triangle.m_vertex_indices[0];
		long vertex_index1 = new_mesh_triangle.m_vertex_indices[1];
		long vertex_index2 = new_mesh_triangle.m_vertex_indices[2];

			new_mesh_triangle.m_projected_area = (m_vertices[vertex_index0].m_position.y - m_vertices[vertex_index1].m_position.y) * (m_vertices[vertex_index2].m_position.z - m_vertices[vertex_index1].m_position.z) - (m_vertices[vertex_index2].m_position.y - m_vertices[vertex_index1].m_position.y) * (m_vertices[vertex_index0].m_position.z - m_vertices[vertex_index1].m_position.z);
			break;
	}
	case _y:
	{
		long vertex_index0 = new_mesh_triangle.m_vertex_indices[0];
		long vertex_index1 = new_mesh_triangle.m_vertex_indices[1];
		long vertex_index2 = new_mesh_triangle.m_vertex_indices[2];

			new_mesh_triangle.m_projected_area = (m_vertices[vertex_index0].m_position.z - m_vertices[vertex_index1].m_position.z) * (m_vertices[vertex_index2].m_position.x - m_vertices[vertex_index1].m_position.x) - (m_vertices[vertex_index2].m_position.z - m_vertices[vertex_index1].m_position.z) * (m_vertices[vertex_index0].m_position.x - m_vertices[vertex_index1].m_position.x);
			break;
	}
	case _z:
	{
		long vertex_index0 = new_mesh_triangle.m_vertex_indices[0];
		long vertex_index1 = new_mesh_triangle.m_vertex_indices[1];
		long vertex_index2 = new_mesh_triangle.m_vertex_indices[2];

			new_mesh_triangle.m_projected_area = (m_vertices[vertex_index0].m_position.x - m_vertices[vertex_index1].m_position.x) * (m_vertices[vertex_index2].m_position.y - m_vertices[vertex_index1].m_position.y) - (m_vertices[vertex_index2].m_position.x - m_vertices[vertex_index1].m_position.x) * (m_vertices[vertex_index0].m_position.y - m_vertices[vertex_index1].m_position.y);
			break;
	}
	}

	for (long side_index = 0; side_index < k_vertices_per_triangle_count; side_index++)
	{
		long new_edge_index = m_edges.size();
		c_lightmap_intermediate_edge new_edge(triangle_indices[side_index], triangle_indices[(side_index + 1) % k_vertices_per_triangle_count]);

		new_edge.m_length = points_distance(&m_vertices[new_edge.m_vertex_indices[0]].m_position, &m_vertices[new_edge.m_vertex_indices[1]].m_position);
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

long c_lightmap_intermediate_geometry::other_triangle_index_from_edge(long edge_index, long triangle_index, bool triangle_side) const
{
	long input_triangle_side = triangle_side ? 1 : 0;
	long other_triangle_side = triangle_side ? 0 : 1;
	match_assert(THIS_FILE, 2090, edge_index>=0 && edge_index<m_edges.size());

	c_lightmap_intermediate_edge const *edge = &m_edges[edge_index];
	match_assert(THIS_FILE, 2093, EDGE_TRIANGLE_DESIGNATOR_INDEX(edge->m_triangle_designators[input_triangle_side])==triangle_index);

	long other_triangle_index;

	if (edge->m_shared_edge_index != NONE)
	{
		c_lightmap_intermediate_edge const *shared_edge = &m_edges[edge->m_shared_edge_index];
		long other_triangle_designator = shared_edge->m_triangle_designators[other_triangle_side];
		match_assert(THIS_FILE, 2100, other_triangle_designator!=NONE);

		other_triangle_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(other_triangle_designator);
	}
	else
	{
		long other_triangle_designator = edge->m_triangle_designators[other_triangle_side];

		other_triangle_index = other_triangle_designator != NONE ? EDGE_TRIANGLE_DESIGNATOR_INDEX(other_triangle_designator) : NONE;
	}

	return other_triangle_index;
}

void c_lightmap_intermediate_geometry::get_triangle_neighbors(long triangle_index, long *neighbor_indices) const
{
	c_lightmap_intermediate_triangle const *triangle = NULL;
	long side_index = 0;

	match_assert(THIS_FILE, 2123, triangle_index>=0 && triangle_index<m_triangles.size());

	triangle = &m_triangles[triangle_index];

	for (side_index = 0; side_index < k_vertices_per_triangle_count; side_index++)
	{
		long edge_designator = triangle->m_edge_designators[side_index];
		match_assert(THIS_FILE, 2133, edge_designator!=NONE);

		long edge_index = TRIANGLE_EDGE_DESIGNATOR_INDEX(edge_designator);
		bool edge_side = TRIANGLE_EDGE_DESIGNATOR_SIDE(edge_designator);

		neighbor_indices[side_index] = other_triangle_index_from_edge(edge_index, triangle_index, edge_side);
	}
}
