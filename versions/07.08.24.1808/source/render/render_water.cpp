/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "cache/geometry_cache.h"
#include "cache/texture_cache.h"
#include "geometry/geometry_definitions_new.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_occlusion.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/render.h"
#include "render/render_layers.h"
#include "render/render_sky.h"
#include "render/render_water.h"
#include "scenario/scenario.h"
#include "shell/shell.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"


#ifdef TAG_BUILD
#include "geometry/geometry_block.h"

#include <math.h>
#endif

/* ---------- constants */

#define THIS_FILE "..\\render\\render_water.cpp"

enum
{
	k_water_reflection_width = 512,
	k_water_reflection_height = 256,

	/* its place in the list of rasterizer_dx9_vertex_shaders.h, where it has no name yet */
	k_water_corner_vertex_shader_index = 2
};

#ifdef TAG_BUILD
/* The water is a grid that is fine near the horizon of the camera. */
enum
{
	k_water_vertices_per_row = 29,
	k_water_maximum_vertex_count = 5000,
	k_max_index_buffer_size = 10000
};
#endif

/* Registers of the water's vertex shader. */
enum
{
	_water_vertex_constant_scale = 21,
	_water_vertex_constant_center_and_extents,
	_water_vertex_constant_sun_direction,
	_water_vertex_constant_fog,
	_water_vertex_constant_sun_spot_color
};

/* Registers of the water's pixel shader. */
enum
{
	_water_pixel_constant_bump_matrices = 0,
	_water_pixel_constant_fog_color = 3
};

/* ---------- types */

#ifdef TAG_BUILD

struct water_geometry_data
{
	geometry_section section;
};

#endif // TAG_BUILD

/* The vertex of a water's corner when its visibility is tested. */
struct s_water_corner_vertex
{
	real_vector4d position;
	pixel32 color;
};

/* ---------- prototypes */

inline void matrix4x3_rotation_from_vectors_up_forward(real_matrix4x3 *matrix, real_vector3d const *forward, real_vector3d const *up);
inline void real_matrix4x3_to_s_model_skinning_matrix_scale_xy(s_model_skinning_matrix *skinning_matrix, real_matrix4x3 const *matrix, real scale_x, real scale_y);

/* ---------- globals */

#ifdef TAG_BUILD

extern tag_reference_definition global_shader_reference;
extern tag_struct_definition global_geometry_block_info_struct;
extern tag_struct_definition global_geometry_section_struct;

TAG_BLOCK(water_geometry_section_block, 1, sizeof(struct water_geometry_data), NULL, NULL, NULL)
{
	{ _field_struct, "section*", &global_geometry_section_struct },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(global_water_definitions_block, 1, sizeof(struct s_water_definition), water_definition_postprocess, NULL, water_definition_delete)
{
	{ _field_tag_reference, "shader", &global_shader_reference },
	{ _field_block, "section", &water_geometry_section_block },
	{ _field_struct, "geometry block info*", &global_geometry_block_info_struct },
	{ _field_real_rgb_color, "sun spot color" },
	{ _field_real_rgb_color, "reflection tint" },
	{ _field_real_rgb_color, "refraction tint" },
	{ _field_real_rgb_color, "horizon color" },
	{ _field_real, "sun specular power" },
	{ _field_real, "reflection bump scale" },
	{ _field_real, "refraction bump scale" },
	{ _field_real, "fresnel scale" },
	{ _field_real, "sun dir heading" },
	{ _field_real, "sun dir pitch" },
	{ _field_real, "fov" },
	{ _field_real, "aspect" },
	{ _field_real, "height" },
	{ _field_real, "farz" },
	{ _field_real, "rotate_offset" },
	{ _field_real_vector2d, "center" },
	{ _field_real_vector2d, "extents" },
	{ _field_real, "fog near" },
	{ _field_real, "fog far" },
	{ _field_real, "dynamic_height_bias" },
	FIELD_TERMINATOR
};

#endif // TAG_BUILD

bool c_water_renderer::m_render_water_enable = true;
shader_extern_info c_water_renderer::m_shader_extern_info;
real_point3d c_water_renderer::m_corner_points[k_water_corner_point_count];
s_model_skinning_matrix c_water_renderer::m_water_skinning_matrix;
real_matrix4x3 c_water_renderer::m_water_world_matrix;
real_matrix4x3 c_water_renderer::m_mat_bump;
bool c_water_renderer::m_refraction_rendered;

/* ---------- public code */

#ifdef TAG_BUILD
void water_definition_delete(tag_block *block, long element_index)
{
	if (block->count > 0)
	{
		s_water_definition *water_definition = TAG_BLOCK_GET_ELEMENT(block, element_index, s_water_definition);

		geometry_cache_block_delete(&water_definition->block_info);

		if (water_definition->section.count > 0)
		{
			geometry_section *section = TAG_BLOCK_GET_ELEMENT(&water_definition->section, 0, geometry_section);

			if (section)
			{
				if (section->vertex_buffers.count > 0)
				{
					rasterizer_vertex_buffer *vertex_buffer = TAG_BLOCK_GET_ELEMENT(&section->vertex_buffers, 0, rasterizer_vertex_buffer);

					geometry_vertex_buffer_interface_get()->vertex_buffer_delete(vertex_buffer);
				}

				if (shell_application_type() != _shell_application_tool && section->indices.count > 0 && section->index_buffer)
				{
					rasterizer_index_buffer_delete(section->index_buffer->hardware_index_buffer);
					geometry_section_index_buffer_delete(&section->index_buffer);
				}
			}
		}
	}
}

bool water_definition_postprocess(long tag_index, s_water_definition *water_definition, bool for_editing)
{
	if (!for_editing && water_definition->field_of_view != 0.0f)
	{
		bool success = true;

		if (!water_definition->block_info.flags.test(_geometry_block_cached_bit))
		{
			tag_block_resize(&water_definition->section, 1);
			geometry_section *section = TAG_BLOCK_GET_ELEMENT(&water_definition->section, 0, geometry_section);

			geometry_block_info_initialize(&water_definition->block_info);
			water_definition->block_info.flags.set(_geometry_block_is_not_section_bit, true);
			tag_block_resize(&section->vertex_buffers, 1);

			rasterizer_vertex_buffer *vertex_buffer = TAG_BLOCK_GET_ELEMENT(&section->vertex_buffers, 0, rasterizer_vertex_buffer);
			rasterizer_vertex_declaration const *declaration = rasterizer_vertex_get_declaration(_rasterizer_vertex_declaration_rigid);
			word row_count = 0;
			geometry_vertex_buffer_interface const *vertex_buffer_interface = geometry_vertex_buffer_interface_get();

			if (!vertex_buffer_interface->geometry_is_prebuilt || !vertex_buffer_interface->geometry_is_prebuilt())
			{
				if (vertex_buffer_interface->vertex_buffer_new(vertex_buffer, declaration, k_water_maximum_vertex_count, 0, 0, true, NULL, 0, tag_index))
				{
					real_point3d *vertices;
					real field_of_view = water_definition->field_of_view == 0.0f ? 1.0f : water_definition->field_of_view;
					real aspect = water_definition->aspect == 0.0f ? 4.0f / 3.0f : water_definition->aspect;
					real far_z = water_definition->far_z == 0.0f ? 256.0f : water_definition->far_z;
					real angle_step = field_of_view / 25.0f;
					long vertices_per_row = k_water_vertices_per_row;
					real near_angle = angle_step * 12.0f;
					real half_height = tanf(field_of_view / 2.0f);
					real half_width = half_height * aspect;
					real side_length = sqrtf(half_width * half_width + 1.0f);
					long expected_buffer_size;

					if (vertex_buffer_interface->vertex_buffer_lock(vertex_buffer, 0, k_water_maximum_vertex_count, (void **)&vertices, &expected_buffer_size))
					{
						real y;
						real x = 0.0f;
						real angle;
						long bytes_written = 0;

						for (angle = -near_angle; angle < k_pi / 2.0f - angle_step / 3.0f; angle += angle_step)
						{
							row_count++;
							x = tanf(angle);
							y = sqrtf((half_width * half_width) / (side_length * side_length - half_width * half_width) * (x * x + 1.0f));

							for (word column = 0; column < vertices_per_row; column++)
							{
								vertices->x = x;
								vertices->y = -(-y + y / (real)(vertices_per_row >> 1) * column);
								vertices->z = 0.0f;
								vertices++;
								bytes_written += sizeof(real_point3d);
							}
						}

						/* the last row lies at the far plane */
						if (x < far_z)
						{
							x = far_z;
							row_count++;
							y = sqrtf((half_width * half_width) / (side_length * side_length - half_width * half_width) * (x * x + 1.0f));

							for (word column = 0; column < vertices_per_row; column++)
							{
								vertices->x = x;
								vertices->y = -(-y + y / (real)(vertices_per_row >> 1) * column);
								vertices->z = 0.0f;
								vertices++;
								bytes_written += sizeof(real_point3d);
							}
						}

						vertex_buffer_interface->vertex_buffer_unlock(vertex_buffer);
						match_assert(THIS_FILE, 262, bytes_written<= expected_buffer_size);
					}

					long num_indices = (row_count - 1) * (vertices_per_row - 1) * 6;
					match_assert(THIS_FILE, 268, num_indices < k_max_index_buffer_size);

					tag_block_resize(&section->indices, num_indices);
					word *indices = (word *)tag_block_get_address(&section->indices);

					for (word row = 0; row < row_count - 1; row++)
					{
						word row_start = (word)(row * vertices_per_row);
						word next_row_start = (word)(row_start + vertices_per_row);

						for (word column = 0; column < vertices_per_row - 1; column++)
						{
							*indices++ = row_start + column;
							*indices++ = next_row_start + column;
							*indices++ = row_start + column + 1;
							*indices++ = row_start + column + 1;
							*indices++ = next_row_start + column;
							*indices++ = next_row_start + column + 1;
						}
					}
				}
				else
				{
					success = false;
				}

				success = success && geometry_section_build_block_info(tag_index, &water_definition->section, &water_definition->block_info);

				geometry_section *built_section = TAG_BLOCK_GET_ELEMENT(&water_definition->section, 0, geometry_section);
				geometry_section *geometry = built_section;

				if (shell_application_type() != _shell_application_tool && built_section->indices.count > 0)
				{
					if (geometry->indices.count)
					{
						word const *indices = (word const *)tag_block_get_address(&geometry->indices);

						geometry_section_index_buffer_new(geometry);
						rasterizer_index_buffer_new(geometry->indices.count, indices, &geometry->index_buffer->hardware_index_buffer);
					}
					else
					{
						geometry->index_buffer = NULL;
					}
				}
			}
			else
			{
				success = success && geometry_section_verify_block_info(tag_index, &water_definition->section, &water_definition->block_info);
			}
		}

		return success;
	}
	else
	{
		return true;
	}
}

#endif

bool c_water_renderer::render_reflection(real height, unsigned long clear_color)
{
	long save_target = global_rasterizer_state.rasterizer_target;

	rasterizer_shader_submit_reset();
	global_rasterizer_state.rasterizer_target = _rasterizer_target_water_reflection;

	render_projection projection_saved = global_window_parameters.projection;
	render_projection temp_projection = projection_saved;
	render_camera camera_saved = global_window_parameters.camera;
	render_camera temp_camera = camera_saved;

	rasterizer_set_target(_rasterizer_target_water_reflection, 0, false);
	rasterizer_clear(FLAG(_rasterizer_clear_target_bit), clear_color, 1.0f, 0);

	temp_camera.viewport_bounds.x0 = 0;
	temp_camera.viewport_bounds.x1 = k_water_reflection_width;
	temp_camera.viewport_bounds.y0 = 0;
	temp_camera.viewport_bounds.y1 = k_water_reflection_height;

	/* Mirrors the view in the plane of the water. */
	negate_vector3d(&temp_projection.world_to_view.up, &temp_projection.world_to_view.up);
	temp_projection.world_to_view.position.z = -temp_projection.world_to_view.position.z + 2.0f * height;
	matrix4x3_inverse(&temp_projection.world_to_view, &temp_projection.view_to_world);

	rasterizer_setup_windows_vertex_shader_constants(false, temp_camera, temp_projection, _rasterizer_target_water_reflection);
	render_sky();

	rasterizer_set_target((short)save_target, 0, true);
	global_rasterizer_state.rasterizer_target = save_target;
	global_window_parameters.camera = camera_saved;
	global_window_parameters.projection = projection_saved;
	rasterizer_setup_windows_vertex_shader_constants(false, camera_saved, projection_saved, save_target);

	return true;
}

bool c_water_renderer::render_refraction()
{
	if (!m_refraction_rendered)
	{
		rasterizer_profile_begin(_rasterizer_profile_water_refraction);
		rasterizer_profile_insert_section_begin("water refraction", NULL);
		rasterizer_shader_submit_reset();

		structure_bsp *bsp = global_structure_bsp_get();
		if (bsp->water_definitions.count > 0)
		{
			global_d3d_device->StretchRect(rasterizer_get_target_surface((short)global_rasterizer_state.rasterizer_target, 0), NULL, rasterizer_target_get_d3d_surface(_rasterizer_target_water_refraction), NULL, D3DTEXF_LINEAR);
		}

		m_refraction_rendered = true;
		rasterizer_shader_submit_reset();
		rasterizer_profile_insert_section_end();
		rasterizer_profile_end(_rasterizer_profile_water_refraction);
	}

	return true;
}

bool c_water_renderer::set_water_shader_constants(s_water_definition const *water_definition)
{
	match_assert(THIS_FILE, 513, water_definition);

	update_bump_matrices(water_definition);
	set_water_constants(water_definition);

	return true;
}

long c_water_renderer::submit_visibility_NEW(void const *occlusion_data, void *user_data)
{
	s_water_corner_vertex vertices[k_water_corner_point_count];

	rasterizer_shader_submit_reset();
	rasterizer_set_target(global_window_parameters.rasterizer_target, 0, true);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, 0);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_TRUE);
	rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
	rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
	global_d3d_device->SetPixelShader(NULL);
	rasterizer_submit_global_vertex_shader(k_water_corner_vertex_shader_index);
	rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_interpolators_0);
	rasterizer_submit_stream_and_declaration_flush();

	for (long index = 0; index < k_water_corner_point_count; index++)
	{
		csmemcpy(&vertices[index], &m_corner_points[index], sizeof(m_corner_points[index]));
		vertices[index].position.l = 1.0f;
		vertices[index].color = 0xFFFFFFFF;
	}

	rasterizer_submit_primitive_up(D3DPT_TRIANGLEFAN, k_water_corner_point_count - 2, vertices, sizeof(vertices[0]));

	return 1;
}

bool c_water_renderer::render_visibility_NEW(s_water_definition const *water)
{
	bool is_visible = true;

	return is_visible;
}

bool c_water_renderer::render_water(bool enable, bool clear_alpha)
{
	if (!m_render_water_enable)
	{
		return true;
	}

	bool result = true;
	structure_bsp *bsp = global_structure_bsp_get();

	rasterizer_profile_begin(_rasterizer_profile_water);
	rasterizer_profile_insert_section_begin("water", NULL);

	if (bsp->water_definitions.count > 0)
	{
		s_water_definition *water = TAG_BLOCK_GET_ELEMENT(&bsp->water_definitions, 0, s_water_definition);

		if (water->field_of_view != 0.0f && enable)
		{
			update_world_matrices(water);

			bool visible = render_visibility_NEW(water);
			if (visible && geometry_cache_block_load(&water->block_info) && water->shader.index != NONE)
			{
				long shader_index = water->shader.index;
				s_shader_pass_postprocess_implementation_new const *postprocess_implementation = shader_get_pass_implementation(shader_index, 0, _render_layer_lightmap_indirect, 0, 0);
				long vertex_shader_index = postprocess_implementation->vertex_shader_index;
				bool has_refraction = BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 655, postprocess_implementation->required_texture_externs), _shader_pass_implementation_refraction_bit);
				bool has_reflection = BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 656, postprocess_implementation->required_texture_externs), _shader_pass_implementation_reflection_bit);

				if (has_refraction)
				{
					render_refraction();
				}

				if (has_reflection)
				{
					render_reflection(water->height, real_rgb_color_to_pixel32(&water->horizon_color));
				}

				if (clear_alpha)
				{
					rasterizer_clear(FLAG(_rasterizer_clear_target_alpha_bit), 0x00FFFFFF, 0.0f, 0);
				}

				geometry_section *geometry = TAG_BLOCK_GET_ELEMENT(&water->section, 0, geometry_section);

				if (!geometry->index_buffer)
				{
					word const *indices = (word const *)tag_block_get_address(&geometry->indices);

					geometry_section_index_buffer_new(geometry);
					rasterizer_index_buffer_new(geometry->indices.count, indices, &geometry->index_buffer->hardware_index_buffer);
				}

				rasterizer_submit_geometry_vertex_shader(vertex_shader_index, _geometry_classification_rigid, true);
				rasterizer_set_rigid_node_matrix(&m_water_skinning_matrix);

				rasterizer_vertex_buffer *buffer = TAG_BLOCK_GET_ELEMENT(&geometry->vertex_buffers, 0, rasterizer_vertex_buffer);

				rasterizer_submit_vertex_buffer(buffer);
				rasterizer_submit_stream_and_declaration_flush();

				csmemset(&m_shader_extern_info, 0, sizeof(m_shader_extern_info));
				rasterizer_shader_signal_new_extern_info(&m_shader_extern_info);
				rasterizer_submit_geometry_decompression(0, NULL);
				rasterizer_shader_submit(shader_index, 0, _render_layer_lightmap_indirect, 0, 0, 100000.0f);
				rasterizer_setup_viewproj_xform(false, true, NULL, NULL);
				set_water_shader_constants(water);
				rasterizer_submit_indices(D3DPT_TRIANGLELIST, geometry->index_buffer->hardware_index_buffer, 0, geometry->indices.count, 0, buffer->count - 1, shader_index);
			}

			long shader_index = water->shader.index;
			if (shader_index != NONE)
			{
				s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_index);
				s_shader_postprocess_definition_new const *postprocess = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, 0, s_shader_postprocess_definition_new);

				for (long bitmap_index = 0; bitmap_index < postprocess->bitmaps.count; bitmap_index++)
				{
					s_shader_postprocess_bitmap_new const *bitmap = postprocess->get_bitmap(bitmap_index);

					if (bitmap->bitmap_group_index != NONE)
					{
						bitmap_group const *bitmap_group = (struct bitmap_group const *)tag_get(BITMAP_GROUP_TAG, bitmap->bitmap_group_index);

						for (long group_bitmap_index = 0; group_bitmap_index < bitmap_group->bitmaps.count; group_bitmap_index++)
						{
							bitmap_data *data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 762, bitmap_group)->bitmaps, group_bitmap_index, bitmap_data);

							if (data)
							{
								texture_cache_bitmap_high_resolution_important_precache(data);
							}
						}
					}
				}
			}
		}
	}

	rasterizer_profile_insert_section_end();
	rasterizer_profile_end(_rasterizer_profile_water);

	return result;
}

void c_water_renderer::update_bump_matrices(s_water_definition const *water)
{
	match_assert(THIS_FILE, 784, water);

	real_vector3d dir = render.camera.forward;
	real angle = atan2f(dir.i, dir.j);

	angle += water->rotate_offset;
	matrix4x3_rotation_from_axis_and_angle(&m_mat_bump, global_up3d, sinf(angle), cosf(angle));

	real texbem_matrix[3 * 4];

	texbem_matrix[0] = m_mat_bump.forward.i * water->reflection_bump_scale;
	texbem_matrix[1] = m_mat_bump.forward.j * water->reflection_bump_scale;
	texbem_matrix[2] = m_mat_bump.left.i * water->reflection_bump_scale;
	texbem_matrix[3] = m_mat_bump.left.j * water->reflection_bump_scale;

	texbem_matrix[4] = -m_mat_bump.forward.i * water->refraction_bump_scale;
	texbem_matrix[5] = -m_mat_bump.forward.j * water->refraction_bump_scale;
	texbem_matrix[6] = -m_mat_bump.left.i * water->refraction_bump_scale;
	texbem_matrix[7] = -m_mat_bump.left.j * water->refraction_bump_scale;

	texbem_matrix[8] = m_mat_bump.forward.i * water->fresnel_scale;
	texbem_matrix[9] = m_mat_bump.forward.j * water->fresnel_scale;
	texbem_matrix[10] = m_mat_bump.left.i * water->fresnel_scale;
	texbem_matrix[11] = m_mat_bump.left.j * water->fresnel_scale;

	rasterizer_submit_pixel_shader_constants(_water_pixel_constant_bump_matrices, texbem_matrix, 3, true);
}

void c_water_renderer::update_world_matrices(s_water_definition const *water)
{
	match_assert(THIS_FILE, 854, water);

	if (water->field_of_view != 0.0f)
	{
		real bias = water->dynamic_height_bias;
		real water_height = water->height;
		real_point3d camera_pos = global_window_parameters.camera.position;
		real scale = camera_pos.z - water_height;

		if (scale < 0.0f)
		{
			scale = -scale;
		}

		if (scale < k_real_epsilon)
		{
			scale = k_real_epsilon;
		}

		water_height = water_height - (bias * scale);

		matrix4x3_rotation_from_vectors_up_forward(&m_water_world_matrix, &render.camera.forward, global_up3d);
		m_water_world_matrix.position.x = camera_pos.x;
		m_water_world_matrix.position.y = camera_pos.y;
		m_water_world_matrix.position.z = water_height;
		m_water_world_matrix.scale = scale;

		real water_half_width = tanf(water->field_of_view / 2.0f) * water->aspect;
		real camera_aspect = ((real)global_window_parameters.camera.viewport_bounds.x1 - (real)global_window_parameters.camera.viewport_bounds.x0) /
			(global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0);

		if (rasterizer_get_is_widescreen())
		{
			camera_aspect *= 1.5f;
		}

		real screen_half_width = (tanf(global_window_parameters.camera.vertical_field_of_view / 2.0f < k_half_pi * 0.497f ?
			global_window_parameters.camera.vertical_field_of_view / 2.0f :
			k_half_pi * 0.497f) * camera_aspect);
		real width_scale = MAX(screen_half_width / water_half_width, 1.0f);

		if (width_scale > 1.0f)
		{
			width_scale *= 1.13f;
		}

		real_matrix4x3_to_s_model_skinning_matrix_scale_xy(&m_water_skinning_matrix, &m_water_world_matrix, scale, scale * width_scale);

		/* The corners of the water in its own space: the near edge is behind the camera, the far edge at the far plane. */
		real offset_angle = -(water->field_of_view / 25.0f) * 12.0f;
		real distance = tanf(offset_angle);
		real half_width = tanf(water->field_of_view / 2.0f) * water->aspect;
		real y = sqrtf(1.0f + distance * distance) * half_width;

		m_corner_points[0].x = distance;
		m_corner_points[0].y = -y;
		m_corner_points[0].z = 0.0f;
		m_corner_points[1].x = distance;
		m_corner_points[1].y = y;
		m_corner_points[1].z = 0.0f;

		distance = water->far_z;
		y = sqrtf(1.0f + distance * distance) * half_width;

		m_corner_points[3].x = distance;
		m_corner_points[3].y = -y;
		m_corner_points[3].z = 0.0f;
		m_corner_points[2].x = distance;
		m_corner_points[2].y = y;
		m_corner_points[2].z = 0.0f;

		real_point3d temp[k_water_corner_point_count];

		temp[0].x = (dot_product3d((real_vector3d const *)&m_corner_points[0], (real_vector3d const *)&m_water_skinning_matrix.x) + m_water_skinning_matrix.x.l);
		temp[1].x = dot_product3d((real_vector3d const *)&m_corner_points[1], (real_vector3d const *)&m_water_skinning_matrix.x) + m_water_skinning_matrix.x.l;
		temp[2].x = dot_product3d((real_vector3d const *)&m_corner_points[2], (real_vector3d const *)&m_water_skinning_matrix.x) + m_water_skinning_matrix.x.l;
		temp[3].x = dot_product3d((real_vector3d const *)&m_corner_points[3], (real_vector3d const *)&m_water_skinning_matrix.x) + m_water_skinning_matrix.x.l;

		temp[0].y = (dot_product3d((real_vector3d const *)&m_corner_points[0], (real_vector3d const *)&m_water_skinning_matrix.y) + m_water_skinning_matrix.y.l);
		temp[1].y = dot_product3d((real_vector3d const *)&m_corner_points[1], (real_vector3d const *)&m_water_skinning_matrix.y) + m_water_skinning_matrix.y.l;
		temp[2].y = dot_product3d((real_vector3d const *)&m_corner_points[2], (real_vector3d const *)&m_water_skinning_matrix.y) + m_water_skinning_matrix.y.l;
		temp[3].y = dot_product3d((real_vector3d const *)&m_corner_points[3], (real_vector3d const *)&m_water_skinning_matrix.y) + m_water_skinning_matrix.y.l;

		temp[0].z = dot_product3d((real_vector3d const *)&m_corner_points[0], (real_vector3d const *)&m_water_skinning_matrix.z) + m_water_skinning_matrix.z.l;
		temp[1].z = (dot_product3d((real_vector3d const *)&m_corner_points[1], (real_vector3d const *)&m_water_skinning_matrix.z) + m_water_skinning_matrix.z.l);
		temp[2].z = dot_product3d((real_vector3d const *)&m_corner_points[2], (real_vector3d const *)&m_water_skinning_matrix.z) + m_water_skinning_matrix.z.l;
		temp[3].z = dot_product3d((real_vector3d const *)&m_corner_points[3], (real_vector3d const *)&m_water_skinning_matrix.z) + m_water_skinning_matrix.z.l;

		csmemcpy(m_corner_points, temp, sizeof(m_corner_points));
	}
}

inline void matrix4x3_rotation_from_vectors_up_forward(real_matrix4x3 *matrix, real_vector3d const *forward, real_vector3d const *up)
{
	matrix->scale = 1.0f;
	matrix->up = *up;
	cross_product3d(up, forward, &matrix->left);
	normalize3d(&matrix->left);
	cross_product3d(&matrix->left, up, &matrix->forward);
	normalize3d(&matrix->forward);
	set_real_point3d(&matrix->position, 0.0f, 0.0f, 0.0f);
}

inline void real_matrix4x3_to_s_model_skinning_matrix_scale_xy(s_model_skinning_matrix *skinning_matrix, real_matrix4x3 const *matrix, real scale_x, real scale_y)
{
	skinning_matrix->x.i = matrix->forward.i * scale_x;
	skinning_matrix->x.j = matrix->left.i * scale_y;
	skinning_matrix->x.k = matrix->up.i;
	skinning_matrix->x.l = matrix->position.x;
	skinning_matrix->y.i = matrix->forward.j * scale_x;
	skinning_matrix->y.j = matrix->left.j * scale_y;
	skinning_matrix->y.k = matrix->up.j;
	skinning_matrix->y.l = matrix->position.y;
	skinning_matrix->z.i = matrix->forward.k * scale_x;
	skinning_matrix->z.j = matrix->left.k * scale_y;
	skinning_matrix->z.k = matrix->up.k;
	skinning_matrix->z.l = matrix->position.z;
}

void c_water_renderer::set_water_constants(s_water_definition const *water)
{
	real_vector4d temp_constant;

	temp_constant.i = 1.0f;
	temp_constant.j = -1.0f;
	temp_constant.k = -1.0f;
	temp_constant.l = 0.5f;
	rasterizer_submit_vertex_shader_constants(_water_vertex_constant_scale, &temp_constant, 1, true);

	real sin_theta = sinf(water->sun_direction_heading);
	real cos_theta = cosf(water->sun_direction_heading);
	real sin_phi = sinf(water->sun_direction_pitch);
	real cos_phi = cosf(water->sun_direction_pitch);

	temp_constant.i = cos_theta * sin_phi;
	temp_constant.j = sin_theta * sin_phi;
	temp_constant.k = cos_phi;
	temp_constant.l = water->sun_specular_power;

	real_vector4d right_handed;

	right_handed.i = -temp_constant.j;
	right_handed.j = temp_constant.k;
	right_handed.k = temp_constant.i;

	right_handed.i = -right_handed.i;
	real swap = right_handed.j;
	right_handed.j = right_handed.k;
	right_handed.k = swap;

	right_handed.i = temp_constant.i * 0.5f + 0.5f;
	right_handed.j = temp_constant.j * 0.5f + 0.5f;
	right_handed.k = temp_constant.k * 0.5f + 0.5f;
	right_handed.l = 0.497f;
	rasterizer_submit_vertex_shader_constants(_water_vertex_constant_sun_direction, &right_handed, 1, true);

	if (water->far_z > k_real_epsilon &&
		water->fog_near > k_real_epsilon &&
		water->fog_far > k_real_epsilon &&
		water->fog_far - water->fog_near > k_real_epsilon)
	{
		real scale = 1.0f / MAX(0.0001f, water->fog_far - water->fog_near);

		temp_constant.i = scale;
		temp_constant.j = -(scale * water->fog_near) / global_window_parameters.camera.z_far;
		temp_constant.k = 0.0f;
		temp_constant.l = 0.0f;
		rasterizer_submit_vertex_shader_constants(_water_vertex_constant_fog, &temp_constant, 1, true);
	}
	else
	{
		temp_constant.i = 0.0f;
		temp_constant.j = 0.0f;
		temp_constant.k = 0.0f;
		temp_constant.l = 0.0f;
		rasterizer_submit_vertex_shader_constants(_water_vertex_constant_fog, &temp_constant, 1, true);
	}

	pixel32 fog_color = real_rgb_color_to_pixel32(&water->horizon_color);
	rasterizer_submit_renderstate(D3DRS_FOGCOLOR, fog_color);

	real_rgba_constant ps_color(water->horizon_color, 1.0f);
	rasterizer_submit_pixel_shader_constants(_water_pixel_constant_fog_color, &ps_color, 1, true);

	real_vector4d temp;

	temp = water->center_and_extents;
	if (temp.k > k_real_epsilon)
	{
		temp.k = 1.0f / temp.k;
	}
	if (temp.l > k_real_epsilon)
	{
		temp.l = 1.0f / temp.l;
	}
	temp.j = -water->center_and_extents.j;
	rasterizer_submit_vertex_shader_constants(_water_vertex_constant_center_and_extents, &temp, 1, true);

	temp.i = water->sun_spot_color.red;
	temp.j = water->sun_spot_color.green;
	temp.k = water->sun_spot_color.blue;
	temp.l = 1.0f;
	rasterizer_submit_vertex_shader_constants(_water_vertex_constant_sun_spot_color, &temp, 1, true);
}
