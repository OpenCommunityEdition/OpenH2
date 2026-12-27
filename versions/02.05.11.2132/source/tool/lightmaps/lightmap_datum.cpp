/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_drawing.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmap_utilities.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/bitmaps_inlines.h"
#include "cseries/progress.h"
#include "geometry/geometry_definitions_new.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "models/render_model_definitions.h"
#include "objects/objects.h"
#include "objects/scenery.h"
#include "objects/scenery_definitions.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_lightmap_definitions.h"
#include "tag_files/tag_groups.h"
#include "tool/lightmaps/lightmap_datum.h"
#include "tool/lightmaps/lightmap_intermediate_geometry.h"
#include "tool/lightmaps/lightmap_light.h"
#include "tool/lightmaps/lightmaps.h"
#include "tool/lightmaps/NEUQUANT.h"
#include "tool/lightmaps/parametrized_geometry.h"
#include "tool/lightmaps/texture_atlas.h"

/* ---------- constants */

#define THIS_FILE "lightmaps\\lightmap_datum.cpp"

enum
{
	/* pixels without light: the palette's last color */
	k_lightmap_palette_empty_index = 255,

	/* NeuQuant needs at least that many pixels */
	k_minimum_quantizer_picture_size = 3 * 503
};

/* How the light of a scenery object is stored. */
enum
{
	_scenery_lighting_none = 0,
	_scenery_lighting_per_vertex,
	_scenery_lighting_per_pixel
};

/* ---------- prototypes */

static structure_lightmap_section *lightmap_datum_get_lightmap_section(c_lightmap_datum *datum, long lightmap_index);
static void find_glowy_surfaces_in_section(geometry_section const *section, tag_block const *materials, real_matrix4x3 const *transform);
static c_texture_atlas *build_atlas(c_parameterized_geometry *parameterized_geometry, long section_index, geometry_section const *section);

/* ---------- code */

bool c_lightmap_datum::has_texture()
{
	return false;
}

bool c_per_pixel_lightmap_datum::has_texture()
{
	return true;
}

bool c_per_pixel_lightmap_datum::get_bounds(real_rectangle3d *bounds)
{
	*bounds = *global_null_rectangle3d;

	return m_atlas->m_parameterized_geometry->m_intermediate_geometry->get_bounds(bounds);
}

bool c_per_vertex_lightmap_datum::get_bounds(real_rectangle3d *bounds)
{
	*bounds = *global_null_rectangle3d;

	return m_geometry->get_bounds(bounds);
}

static structure_lightmap_section *lightmap_datum_get_lightmap_section(c_lightmap_datum *datum, long lightmap_index)
{
	structure_lightmap *lightmap = structure_lightmap_definition_get(lightmap_index);
	structure_lightmap_group *lightmap_group = TAG_BLOCK_GET_ELEMENT(&lightmap->groups, 0, structure_lightmap_group);
	structure_lightmap_section *lightmap_section;

	switch (datum->m_type)
	{
	case _lightmap_datum_type_structure:
		lightmap_section = TAG_BLOCK_GET_ELEMENT(&lightmap_group->sections, datum->m_section_index, structure_lightmap_section);
		break;
	case _lightmap_datum_type_scenery_object:
	{
		structure_lightmap_scenery_object *scenery_object = TAG_BLOCK_GET_ELEMENT(&lightmap_group->scenery_objects, datum->m_scenery_object_index, structure_lightmap_scenery_object);

		lightmap_section = TAG_BLOCK_GET_ELEMENT(&scenery_object->sections, datum->m_section_index, structure_lightmap_section);
		break;
	}
	}

	return lightmap_section;
}

void c_per_pixel_lightmap_datum::rasterize(long *progress, long total_pixel_count)
{
	structure_lightmap_section *lightmap_section = lightmap_datum_get_lightmap_section(this, global_lightmap_control.structure_lightmap_index);

	m_atlas->rasterize_subcharts(progress, total_pixel_count);
	m_atlas->analyze_subcharts();
	m_atlas->pack(1);
	lightmap_section->bitmap_index = m_atlas->rasterize(global_lightmap_control.truecolor_bitmap_group_index);
	lightmap_section->type = _structure_lightmap_section_vertex_buffers;
	m_atlas->compute_per_vertex_info();
}

void c_per_pixel_lightmap_datum::write_to_tag()
{
	m_atlas->write_to_tag(m_section, lightmap_datum_get_lightmap_section(this, global_lightmap_control.structure_lightmap_index));
}

long c_per_pixel_lightmap_datum::compute_rasterized_pixel_count()
{
	long pixel_count = 0;
	long chart_count = m_atlas->m_charts.size();

	for (long chart_index = 0; chart_index < chart_count; chart_index++)
	{
		c_texture_chart *chart = &m_atlas->m_charts[chart_index];
		long subchart_count = chart->m_subcharts.size();

		for (long subchart_index = 0; subchart_index < subchart_count; subchart_index++)
		{
			c_texture_chart_subchart *subchart = &chart->m_subcharts[subchart_index];

			pixel_count += (subchart->m_bounds.x1 - subchart->m_bounds.x0) * (subchart->m_bounds.y1 - subchart->m_bounds.y0);
		}
	}

	return pixel_count;
}

long c_per_vertex_lightmap_datum::compute_rasterized_pixel_count()
{
	long section_vertex_count = 0;
	long vertex_count = m_geometry->m_vertices.size();

	for (long vertex_index = 0; vertex_index < vertex_count; vertex_index++)
	{
		if (m_geometry->m_vertices[vertex_index].m_section_index == m_section_index)
		{
			section_vertex_count++;
		}
	}

	return section_vertex_count;
}

void c_per_vertex_lightmap_datum::write_to_tag()
{
	structure_lightmap_section *lightmap_section = lightmap_datum_get_lightmap_section(this, global_lightmap_control.structure_lightmap_index);
	long vertex_count = m_vertices.size();

	lightmap_section->bitmap_index = NONE;
	lightmap_section->type = _structure_lightmap_section_vertex_buffers;
	lightmap_section->section_index = m_section_index;
	if (tag_block_resize(&lightmap_section->section_data, 1))
	{
		structure_lightmap_section_data *section_data = TAG_BLOCK_GET_ELEMENT(&lightmap_section->section_data, 0, structure_lightmap_section_data);

		if (tag_block_resize(&section_data->raw_vertex_colors, vertex_count) && tag_block_resize(&section_data->raw_incident_radiosity, vertex_count))
		{
			for (long vertex_index = 0; vertex_index < vertex_count; vertex_index++)
			{
				s_per_vertex_lightmap_data *vertex_data = &m_vertices[vertex_index];
				c_lightmap_intermediate_vertex *vertex = &m_geometry->m_vertices[vertex_data->vertex_index];
				pixel32 *vertex_color;
				unsigned long *incident_radiosity;
				real_vector3d incident_vector;

				match_assert(THIS_FILE, 342, vertex->m_section_vertex_index>=0 && vertex->m_section_vertex_index<vertex_count);
				vertex_color = &((pixel32 *)section_data->raw_vertex_colors.address)[vertex->m_section_vertex_index];
				incident_radiosity = &((unsigned long *)section_data->raw_incident_radiosity.address)[vertex->m_section_vertex_index];
				*vertex_color = real_rgb_color_to_pixel32(&vertex_data->color);
				scale_vector3d(&vertex_data->incident_direction, vertex_data->incident_intensity, &incident_vector);
				*incident_radiosity = compress_real_vector3d_to_int32_clamp(&incident_vector);
			}
		}
	}
}

c_per_vertex_lightmap_datum::~c_per_vertex_lightmap_datum()
{
}

void c_per_pixel_lightmap_datum::convert_texture(bitmap_group *source_bitmap_group, bitmap_group *destination_bitmap_group, long format)
{
	structure_lightmap_section *lightmap_section = lightmap_datum_get_lightmap_section(this, global_lightmap_control.structure_lightmap_index);
	long bitmap_index = lightmap_section->bitmap_index;
	bitmap_data *source_bitmap = TAG_BLOCK_GET_ELEMENT(&source_bitmap_group->bitmaps, bitmap_index, bitmap_data);
	bitmap_data *destination_bitmap = TAG_BLOCK_GET_ELEMENT(&destination_bitmap_group->bitmaps, bitmap_index, bitmap_data);

	if (format == _bitmap_format_dxt1)
	{
		bitmap_compress_to_mipmap(source_bitmap, destination_bitmap, 0, NULL);
	}
	else if (format == _bitmap_format_p8)
	{
		std::vector<byte> picture;
		std::vector<byte> palette;
		long x;
		long y;

		palette.resize(3 * k_structure_lightmap_section_palette_color_count, 0);
		for (y = 0; y < source_bitmap->height; y++)
		{
			for (x = 0; x < source_bitmap->width; x++)
			{
				pixel32 pixel = *(pixel32 *)bitmap_2d_address(source_bitmap, (short)x, (short)y, 0);

				if ((pixel & 0xFF000000) == 0xFF000000)
				{
					picture.push_back((byte)(pixel >> 16));
					picture.push_back((byte)(pixel >> 8));
					picture.push_back((byte)pixel);
				}
			}
		}

		/* a small picture has to be repeated */
		while (picture.size() < k_minimum_quantizer_picture_size)
		{
			picture.insert(picture.end(), picture.begin(), picture.end());
		}

		initnet(&picture[0], picture.size(), 1);
		learn();
		unbiasnet();
		writecolourmap(&palette[0]);
		if (tag_block_resize(&lightmap_section->section_palette, 1))
		{
			pixel32 *palette_color = ((structure_lightmap_section_palette *)lightmap_section->section_palette.address)->colors;

			for (long color_index = 0; color_index < k_structure_lightmap_section_palette_color_count; color_index++)
			{
				*palette_color++ = 0xFF000000 | (palette[3 * color_index] << 16) | (palette[3 * color_index + 1] << 8) | palette[3 * color_index + 2];
			}
		}
		inxbuild();
		for (y = 0; y < source_bitmap->height; y++)
		{
			for (x = 0; x < source_bitmap->width; x++)
			{
				pixel32 pixel = *(pixel32 *)bitmap_2d_address(source_bitmap, (short)x, (short)y, 0);
				byte *destination = (byte *)bitmap_2d_address(destination_bitmap, (short)x, (short)y, 0);

				if ((pixel & 0xFF000000) == 0xFF000000)
				{
					*destination = (byte)inxsearch((pixel >> 16) & 0xFF, (pixel >> 8) & 0xFF, pixel & 0xFF);
				}
				else
				{
					*destination = k_lightmap_palette_empty_index;
				}
			}
		}
	}
	else
	{
		bitmap_copy(destination_bitmap, NULL, NULL, source_bitmap, NULL, 0, 0);
	}
}

void c_per_vertex_lightmap_datum::rasterize(long *progress, long total_pixel_count)
{
	long vertex_count = m_geometry->m_vertices.size();

	for (long vertex_index = 0; vertex_index < vertex_count; vertex_index++)
	{
		c_lightmap_intermediate_vertex *vertex = &m_geometry->m_vertices[vertex_index];

		if (vertex->m_section_index == m_section_index)
		{
			s_per_vertex_lightmap_data vertex_data;

			vertex_data.vertex_index = vertex_index;
			compute_light_value(&vertex->m_position, &vertex->m_normal, &vertex->m_normal, &vertex_data.color);
			vertex_data.color.red = PIN(vertex_data.color.red, 0.0f, 1.0f);
			vertex_data.color.green = PIN(vertex_data.color.green, 0.0f, 1.0f);
			vertex_data.color.blue = PIN(vertex_data.color.blue, 0.0f, 1.0f);
			compute_incident_radiosity_at_point(&vertex->m_position, &vertex->m_normal, &vertex_data.incident_direction, &vertex_data.incident_intensity);
			m_vertices.push_back(vertex_data);
			progress_update(++*progress, total_pixel_count);
		}
	}
}

static void find_glowy_surfaces_in_section(geometry_section const *section, tag_block const *materials, real_matrix4x3 const *transform)
{
	match_assert(THIS_FILE, 612, section);
	match_assert(THIS_FILE, 613, materials);
	match_assert(THIS_FILE, 614, transform);

	if (!global_lightmap_control.disable_glowing_surfaces)
	{
		for (long part_index = 0; part_index < section->parts.count; part_index++)
		{
			geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&section->parts, part_index, geometry_part);
			geometry_material const *material = TAG_BLOCK_GET_ELEMENT(materials, part->material_index, geometry_material);
			word const *strip_indices = TAG_BLOCK_GET_ELEMENT(&section->strip_indices, part->strip_start_index, word);
			long emissive_map_index = geometry_material_get_lightmap_emissive_map_index(material);

			if (emissive_map_index != NONE)
			{
				c_lightmap_light_glowing_surface_builder *glowing_surface_light_builder = new c_lightmap_light_glowing_surface_builder;
				real_rgb_color emissive_color;

				match_assert(THIS_FILE, 636, glowing_surface_light_builder);
				geometry_material_get_lightmap_emissive_color(material, &emissive_color);
				glowing_surface_light_builder->begin_glowing_material(emissive_map_index, geometry_material_get_lightmap_emissive_power(material), &emissive_color);
				for (long strip_index = 0; strip_index < part->indices_length; strip_index++)
				{
					real_point3d position;
					real_vector3d normal;
					real_point2d texcoord;

					matrix4x3_transform_point(transform, &TAG_BLOCK_GET_ELEMENT(&section->raw_vertices, strip_indices[strip_index], geometry_vertex)->position, &position);
					matrix4x3_transform_vector(transform, &TAG_BLOCK_GET_ELEMENT(&section->raw_vertices, strip_indices[strip_index], geometry_vertex)->normal, &normal);
					texcoord = TAG_BLOCK_GET_ELEMENT(&section->raw_vertices, strip_indices[strip_index], geometry_vertex)->texcoord;
					glowing_surface_light_builder->add_vertex(strip_indices[strip_index], &position, &normal, &texcoord);
					if (strip_index >= 2)
					{
						word const *triangle = &strip_indices[strip_index - 2];

						if (triangle[0] != triangle[1] && triangle[1] != triangle[2] && triangle[2] != triangle[0])
						{
							bool reversed = (strip_index & 1) != 0;

							glowing_surface_light_builder->add_triangle(strip_index, reversed ? triangle[1] : triangle[0], reversed ? triangle[0] : triangle[1], triangle[2]);
						}
					}
				}
				glowing_surface_light_builder->end_glowing_material();
				glowing_surface_light_builder->build_lights();
				delete glowing_surface_light_builder;
			}
		}
	}
}

static c_texture_atlas *build_atlas(c_parameterized_geometry *parameterized_geometry, long section_index, geometry_section const *section)
{
	c_texture_atlas *atlas = NULL;
	std::vector<long> section_triangle_indices;

	match_assert(THIS_FILE, 729, parameterized_geometry);
	match_assert(THIS_FILE, 730, section);

	long object_index = parameterized_geometry->m_intermediate_geometry->m_object_index;
	long triangle_count = parameterized_geometry->m_intermediate_geometry->m_triangles.size();

	for (long triangle_index = 0; triangle_index < triangle_count; triangle_index++)
	{
		c_lightmap_intermediate_triangle const *triangle = &parameterized_geometry->m_intermediate_geometry->m_triangles[triangle_index];
		long parameterized_triangle_index = parameterized_geometry->m_intermediate_triangle_triangle_indices[triangle_index];
		long triangle_section_index = triangle->m_section_index;

		if (section_index == triangle_section_index)
		{
			section_triangle_indices.push_back(parameterized_triangle_index);
		}
	}

	if (section_triangle_indices.size() > 0)
	{
		long section_triangle_count = section_triangle_indices.size();

		atlas = new c_texture_atlas;

		long part_count = section->parts.count;

		atlas->m_section_index = section_index;
		atlas->m_parameterized_geometry = parameterized_geometry;
		atlas->m_object_index = object_index;
		for (long part_index = 0; part_index < part_count; part_index++)
		{
			std::vector<long> part_triangle_indices;
			geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&section->parts, part_index, geometry_part);

			for (long i = 0; i < section_triangle_count; i++)
			{
				long parameterized_triangle_index = section_triangle_indices[i];
				c_parameterized_triangle const *triangle = &parameterized_geometry->m_triangles[parameterized_triangle_index];
				c_lightmap_intermediate_triangle const *intermediate_triangle = &parameterized_geometry->m_intermediate_geometry->m_triangles[triangle->m_intermediate_triangle_index];
				long triangle_part_index = intermediate_triangle->m_part_index;

				if (triangle_part_index == part_index)
				{
					part_triangle_indices.push_back(parameterized_triangle_index);
				}
			}

			if (part_triangle_indices.size() > 0)
			{
				long part_triangle_count = part_triangle_indices.size();
				std::vector<long> chart_vertex_indices(parameterized_geometry->m_vertices.size(), NONE);
				c_texture_chart chart;

				chart.m_flattened_triangle_indices.resize(parameterized_geometry->m_triangles.size(), NONE);
				chart.m_material_index = part->material_index;
				chart.m_parameterized_geometry = parameterized_geometry;
				for (long part_triangle_index = 0; part_triangle_index < part_triangle_count; part_triangle_index++)
				{
					long parameterized_triangle_index = part_triangle_indices[part_triangle_index];
					c_parameterized_triangle *parameterized_triangle = &parameterized_geometry->m_triangles[parameterized_triangle_index];
					c_lightmap_intermediate_triangle *triangle = &parameterized_geometry->m_intermediate_geometry->m_triangles[parameterized_triangle->m_intermediate_triangle_index];
					c_texture_chart_triangle chart_triangle;
					long chart_triangle_index = chart.m_triangles.size();

					for (long i = 0; i < 3; i++)
					{
						long vertex_index = parameterized_triangle->m_vertex_indices[i];
						real_point2d const *point = &parameterized_geometry->m_vertices[vertex_index].m_point;

						if (chart_vertex_indices[vertex_index] == NONE)
						{
							long chart_vertex_index = chart.m_vertices.size();
							s_texture_chart_vertex chart_vertex;

							chart_vertex.m_point = *point;
							chart_vertex.m_parameterized_vertex_index = vertex_index;
							chart.m_vertices.push_back(chart_vertex);
							chart_vertex_indices[vertex_index] = chart_vertex_index;
						}
						chart_triangle.m_vertex_indices[i] = chart_vertex_indices[vertex_index];
					}
					chart_triangle.m_parameterized_triangle_index = parameterized_triangle_index;
					chart_triangle.m_strip_index = triangle->m_strip_index;
					chart_triangle.m_section_solid_triangle_index = triangle->m_section_solid_triangle_index;
					chart_triangle.m_plane = triangle->m_plane;
					chart.m_triangles.push_back(chart_triangle);
					chart.m_flattened_triangle_indices[parameterized_triangle_index] = chart_triangle_index;
				}
				atlas->m_charts.push_back(chart);
				atlas->m_charts[atlas->m_charts.size() - 1].build_subcharts();
			}
		}
	}

	return atlas;
}

void process_structure()
{
	c_lightmap_intermediate_geometry *geometry = new c_lightmap_intermediate_geometry;
	c_parameterized_geometry *parameterized_geometry = new c_parameterized_geometry;
	long cluster_count = global_structure_bsp_get()->clusters.count;
	long cluster_index;

	geometry->add_materials(&global_structure_bsp_get()->materials);
	progress_new("importing structure");
	for (cluster_index = 0; cluster_index < cluster_count; cluster_index++)
	{
		structure_bsp *structure = global_structure_bsp_get();
		structure_cluster_data const *cluster_data = structure_bsp_cluster_get_cached_data(TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster));

		geometry->add_section(&cluster_data->geometry, cluster_index, global_identity4x3);
		find_glowy_surfaces_in_section(&cluster_data->geometry, &structure->materials, global_identity4x3);
		progress_update(cluster_index, cluster_count);
	}
	progress_done();
	geometry->finish_building(NULL, NONE);
	parameterized_geometry->prepare(geometry);
	parameterized_geometry->parametrize();
	for (cluster_index = 0; cluster_index < cluster_count; cluster_index++)
	{
		structure_bsp *structure = global_structure_bsp_get();
		structure_cluster_data const *cluster_data = structure_bsp_cluster_get_cached_data(TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster));
		c_texture_atlas *atlas = build_atlas(parameterized_geometry, cluster_index, &cluster_data->geometry);
		structure_lightmap *lightmap = structure_lightmap_definition_get(global_lightmap_control.structure_lightmap_index);
		structure_lightmap_group *lightmap_group = TAG_BLOCK_GET_ELEMENT(&lightmap->groups, 0, structure_lightmap_group);
		long lightmap_section_index = tag_block_add_element(&lightmap_group->sections);
		structure_lightmap_section *lightmap_section = TAG_BLOCK_GET_ELEMENT(&lightmap_group->sections, lightmap_section_index, structure_lightmap_section);

		if (atlas)
		{
			c_per_pixel_lightmap_datum *datum = new c_per_pixel_lightmap_datum;

			datum->m_atlas = atlas;
			datum->m_section = &cluster_data->geometry;
			datum->m_section_index = lightmap_section_index;
			datum->m_type = _lightmap_datum_type_structure;
			global_lightmap_control.lightmap_data.push_back(datum);
		}
		else
		{
			lightmap_section->bitmap_index = NONE;
			lightmap_section->section_index = cluster_index;
		}
	}
}

void process_scenery_object(long scenario_scenery_index)
{
	structure_lightmap *lightmap = structure_lightmap_definition_get(global_lightmap_control.structure_lightmap_index);
	structure_lightmap_group *lightmap_group = TAG_BLOCK_GET_ELEMENT(&lightmap->groups, 0, structure_lightmap_group);
	long scenery_object_index = tag_block_add_element(&lightmap_group->scenery_objects);
	structure_lightmap_scenery_object *scenery_object = TAG_BLOCK_GET_ELEMENT(&lightmap_group->scenery_objects, scenery_object_index, structure_lightmap_scenery_object);
	scenario *scenario = global_scenario_get();
	s_scenario_scenery *scenario_scenery = TAG_BLOCK_GET_ELEMENT(&scenario->scenery, scenario_scenery_index, s_scenario_scenery);

	if (scenario_scenery->header.palette_entry_index >= 0
		&& scenario_scenery->header.palette_entry_index < scenario->scenery_palette.count
		&& scenario_scenery->scenery.object_index != NONE
		&& !TEST_FLAG(scenario_scenery->object.placement_flags, _scenario_object_placement_not_automatic_bit))
	{
		scenario_object_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->scenery_palette, scenario_scenery->header.palette_entry_index, scenario_object_palette_entry);
		scenery_definition *definition = scenery_definition_get(palette_entry->reference.index);
		long lighting = _scenery_lighting_none;

		if (scenario_scenery->scenery.lightmapping_policy == _scenario_scenery_lightmapping_per_vertex)
		{
			lighting = _scenery_lighting_per_vertex;
		}
		else if (scenario_scenery->scenery.lightmapping_policy == _scenario_scenery_lightmapping_per_pixel)
		{
			lighting = _scenery_lighting_per_pixel;
		}

		if (definition->object.model.index != NONE)
		{
			s_model_definition *model = model_definition_get(definition->object.model.index);

			if (model->render_model.index != NONE)
			{
				render_model_definition *render_model = render_model_definition_get(model->render_model.index);
				c_lightmap_intermediate_geometry *geometry = new c_lightmap_intermediate_geometry;
				c_parameterized_geometry *parameterized_geometry = new c_parameterized_geometry;
				bool valid = true;
				scenery_datum *scenery;
				real_vector3d forward;
				real_vector3d up;
				real_matrix4x3 transform;
				long section_index;

				geometry->add_materials(&render_model->materials);
				scenery_object->scenario_datum_index = scenario_scenery_index;
				scenery = scenery_get(scenario_scenery->scenery.object_index);
				scenery_object->checksum = get_real_point3d_checksum(&scenario_scenery->object.position) ^
					get_real_vector3d_checksum(&scenery->object.forward) ^
					get_real_vector3d_checksum(&scenery->object.up) ^
					render_model->runtime_import_info_checksum;
				vectors3d_from_euler_angles3d(&forward, &up, &scenario_scenery->object.rotation);
				matrix4x3_from_point_and_vectors(&transform, &scenario_scenery->object.position, &forward, &up);
				for (section_index = 0; section_index < render_model->sections.count; section_index++)
				{
					render_model_section *model_section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);

					if (model_section->section_data.count > 0)
					{
						render_model_section_data *section_data = TAG_BLOCK_GET_ELEMENT(&model_section->section_data, 0, render_model_section_data);

						valid = geometry->add_section(&section_data->geometry, section_index, &transform) && valid;
						find_glowy_surfaces_in_section(&section_data->geometry, &render_model->materials, &transform);
					}
				}

				if (valid)
				{
					geometry->finish_building(NULL, scenario_scenery_index);
					if (lighting == _scenery_lighting_per_pixel)
					{
						parameterized_geometry->prepare(geometry);
						parameterized_geometry->parametrize();
						for (section_index = 0; section_index < render_model->sections.count; section_index++)
						{
							render_model_section *model_section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);

							if (model_section->section_data.count > 0)
							{
								render_model_section_data *section_data = TAG_BLOCK_GET_ELEMENT(&model_section->section_data, 0, render_model_section_data);
								c_texture_atlas *atlas = build_atlas(parameterized_geometry, section_index, &section_data->geometry);

								if (atlas)
								{
									long lightmap_section_index = tag_block_add_element(&scenery_object->sections);
									structure_lightmap_section *lightmap_section = TAG_BLOCK_GET_ELEMENT(&scenery_object->sections, lightmap_section_index, structure_lightmap_section);
									c_per_pixel_lightmap_datum *datum = new c_per_pixel_lightmap_datum;

									datum->m_atlas = atlas;
									datum->m_section = &section_data->geometry;
									datum->m_section_index = lightmap_section_index;
									datum->m_scenery_object_index = scenery_object_index;
									datum->m_type = _lightmap_datum_type_scenery_object;
									global_lightmap_control.lightmap_data.push_back(datum);
								}
							}
						}
					}
					else if (lighting == _scenery_lighting_per_vertex)
					{
						for (section_index = 0; section_index < render_model->sections.count; section_index++)
						{
							render_model_section *model_section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);

							if (model_section->section_data.count > 0)
							{
								render_model_section_data *section_data = TAG_BLOCK_GET_ELEMENT(&model_section->section_data, 0, render_model_section_data);
								long lightmap_section_index = tag_block_add_element(&scenery_object->sections);
								structure_lightmap_section *lightmap_section = TAG_BLOCK_GET_ELEMENT(&scenery_object->sections, lightmap_section_index, structure_lightmap_section);
								c_per_vertex_lightmap_datum *datum = new c_per_vertex_lightmap_datum;

								datum->m_geometry = geometry;
								datum->m_section = &section_data->geometry;
								datum->m_section_index = lightmap_section_index;
								datum->m_scenery_object_index = scenery_object_index;
								datum->m_type = _lightmap_datum_type_scenery_object;
								global_lightmap_control.lightmap_data.push_back(datum);
							}
						}
					}
				}
			}
		}

		if (scenario_scenery->scenery.lightmapping_policy == _scenario_scenery_lightmapping_dynamic)
		{
			object_delete(scenario_scenery->scenery.object_index);
		}
	}
}

c_per_pixel_lightmap_datum::~c_per_pixel_lightmap_datum()
{
	delete m_atlas;
	m_atlas = NULL;
}
