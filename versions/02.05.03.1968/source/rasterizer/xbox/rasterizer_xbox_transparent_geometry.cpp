/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "geometry/geometry_definitions_new.h"
#include "math/color_math.h"
#include "math/periodic_functions.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_cinematics.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_shaders.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_transparent_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"
#include "rasterizer/xbox/shader_transparent_chicago_preprocessor.h"
#include "rasterizer/xbox/shader_transparent_generic_preprocessor.h"
#include "render/render.h"
#include "shaders/old_shader_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\rasterizer\\xbox\\rasterizer_xbox_transparent_geometry.cpp"

/* ---------- prototypes */

static void TACO_SALAD_set_vertex_shader(long type, geometry_section const *section, geometry_section_info const *section_info, geometry_part const *part);

/* ---------- public code */

bool rasterizer_transparent_geometry_BAGEL_DOG(geometry_section const *section, geometry_section_info const *section_info, geometry_part const *part, render_animation const *animation, long shader_index, long shader_depth)
{
	bool success = false;

	if (shader_index != NONE)
	{
		real vsh_constants__texanim[VSH_CONSTANTS__TEXANIM_COUNT][4] =
		{
			{ 1.0f, 0.0f, 0.0f, 0.0f },
			{ 0.0f, 1.0f, 0.0f, 0.0f },
			{ 1.0f, 0.0f, 0.0f, 0.0f },
			{ 0.0f, 1.0f, 0.0f, 0.0f },
			{ 1.0f, 0.0f, 0.0f, 0.0f },
			{ 0.0f, 1.0f, 0.0f, 0.0f },
			{ 1.0f, 0.0f, 0.0f, 0.0f },
			{ 0.0f, 1.0f, 0.0f, 0.0f }
		};

		rasterizer_submit_vertex_shader_constant(VSH_CONSTANTS__TEXANIM_OFFSET, vsh_constants__texanim, VSH_CONSTANTS__TEXANIM_COUNT);

		success = rasterizer_shader_draw_geometry(shader_index, 5, false, section_info->geometry_classification_OLD, section_info->transparent_maximum_nodes_per_vertex, NULL, NULL, 0);
		if (success)
		{
			TACO_SALAD_set_vertex_shader(_shader_transparent_generic_type_first_map_is_reflection_cube_map, section, section_info, part);
		}
	}

	return success;
}

static void TACO_SALAD_set_vertex_shader(long type, geometry_section const *section, geometry_section_info const *section_info, geometry_part const *part)
{
	long vertex_shader_index = NONE;

	match_assert(THIS_FILE, 34, type>=0 && type<NUMBER_OF_SHADER_TRANSPARENT_GENERIC_TYPES);

	switch (type)
	{
	case _shader_transparent_generic_type_2d_map:
		switch (section_info->geometry_classification_OLD)
		{
		case _geometry_classification_world:
			vertex_shader_index = _vertex_shader_transparent_generic_worldspace;
			break;
		case _geometry_classification_rigid:
			vertex_shader_index = _vertex_shader_transparent_generic_rigid;
			break;
		case _geometry_classification_rigid_boned:
			vertex_shader_index = _vertex_shader_transparent_generic_rigid_boned;
			break;
		case _geometry_classification_skinned:
			switch (section_info->opaque_maximum_nodes_per_vertex)
			{
			case 1:
				vertex_shader_index = _vertex_shader_transparent_generic_skinned_1_node;
				break;
			case 2:
				vertex_shader_index = _vertex_shader_transparent_generic_skinned_2_nodes;
				break;
			case 3:
				vertex_shader_index = _vertex_shader_transparent_generic_skinned_3_nodes;
				break;
			case 4:
				vertex_shader_index = _vertex_shader_transparent_generic_skinned_4_nodes;
				break;
			default:
				match_unreachable(THIS_FILE, 51);
			}
			break;
		default:
			match_unreachable(THIS_FILE, 55);
		}
		break;
	case _shader_transparent_generic_type_first_map_is_reflection_cube_map:
		switch (section_info->geometry_classification_OLD)
		{
		case _geometry_classification_world:
			vertex_shader_index = _vertex_shader_transparent_generic_reflection_worldspace;
			break;
		case _geometry_classification_rigid:
			vertex_shader_index = _vertex_shader_transparent_generic_reflection_rigid;
			break;
		case _geometry_classification_rigid_boned:
			vertex_shader_index = _vertex_shader_transparent_generic_reflection_rigid_boned;
			break;
		case _geometry_classification_skinned:
			switch (section_info->opaque_maximum_nodes_per_vertex)
			{
			case 1:
				vertex_shader_index = _vertex_shader_transparent_generic_reflection_skinned_1_node;
				break;
			case 2:
				vertex_shader_index = _vertex_shader_transparent_generic_reflection_skinned_2_nodes;
				break;
			case 3:
				vertex_shader_index = _vertex_shader_transparent_generic_reflection_skinned_3_nodes;
				break;
			case 4:
				vertex_shader_index = _vertex_shader_transparent_generic_reflection_skinned_4_nodes;
				break;
			default:
				match_unreachable(THIS_FILE, 71);
			}
			break;
		default:
			match_unreachable(THIS_FILE, 75);
		}
		break;
	case _shader_transparent_generic_type_first_map_is_object_centered_cube_map:
		switch (section_info->geometry_classification_OLD)
		{
		case _geometry_classification_world:
			vertex_shader_index = _vertex_shader_transparent_generic_object_centered_worldspace;
			break;
		case _geometry_classification_rigid:
			vertex_shader_index = _vertex_shader_transparent_generic_object_centered_rigid;
			break;
		case _geometry_classification_rigid_boned:
			vertex_shader_index = _vertex_shader_transparent_generic_object_centered_rigid_boned;
			break;
		case _geometry_classification_skinned:
			switch (section_info->opaque_maximum_nodes_per_vertex)
			{
			case 1:
				vertex_shader_index = _vertex_shader_transparent_generic_object_centered_skinned_1_node;
				break;
			case 2:
				vertex_shader_index = _vertex_shader_transparent_generic_object_centered_skinned_2_nodes;
				break;
			case 3:
				vertex_shader_index = _vertex_shader_transparent_generic_object_centered_skinned_3_nodes;
				break;
			case 4:
				vertex_shader_index = _vertex_shader_transparent_generic_object_centered_skinned_4_nodes;
				break;
			default:
				match_unreachable(THIS_FILE, 91);
			}
			break;
		default:
			match_unreachable(THIS_FILE, 95);
		}
	default:
		match_unreachable(THIS_FILE, 99);
	}

	rasterizer_submit_vertex_shader_code((short)vertex_shader_index);
	rasterizer_submit_vertex_buffer(&section->transparent_position_vertex_buffer);

	match_assert(THIS_FILE, 111, part->vertex_buffer_count==1);
	{
		rasterizer_vertex_buffer const *vertex_buffer = TAG_BLOCK_GET_ELEMENT(&section->vertex_buffers, part->vertex_buffer_indices[0], rasterizer_vertex_buffer const);

		rasterizer_submit_vertex_buffer(vertex_buffer);
	}
	rasterizer_submit_stream_and_declaration_flush();
}

void rasterizer_transparent_geometry_TIMBITS(geometry_section const *section, geometry_section_info const *section_info, geometry_part const *part, render_animation const *animation, long shader_index, long shader_depth)
{
	if (shader_index != NONE)
	{
		real vsh_constants__texanim[VSH_CONSTANTS__TEXANIM_COUNT][4] =
		{
			{ 1.0f, 0.0f, 0.0f, 0.0f },
			{ 0.0f, 1.0f, 0.0f, 0.0f },
			{ 1.0f, 0.0f, 0.0f, 0.0f },
			{ 0.0f, 1.0f, 0.0f, 0.0f },
			{ 1.0f, 0.0f, 0.0f, 0.0f },
			{ 0.0f, 1.0f, 0.0f, 0.0f },
			{ 1.0f, 0.0f, 0.0f, 0.0f },
			{ 0.0f, 1.0f, 0.0f, 0.0f }
		};

		rasterizer_submit_vertex_shader_constant(VSH_CONSTANTS__TEXANIM_OFFSET, vsh_constants__texanim, VSH_CONSTANTS__TEXANIM_COUNT);
		TACO_SALAD_set_vertex_shader(_shader_transparent_generic_type_first_map_is_reflection_cube_map, section, section_info, part);
	}
}

bool rasterizer_transparent_geometry_TACO_SALAD(geometry_section const *section, geometry_section_info const *section_info, geometry_part const *part, render_animation const *animation, long shader_index, long shader_depth)
{
	static char shader_name[32];
	bool success = true;

	if (shader_index == NONE)
	{
		return false;
	}

	shader const *base_shader = (shader const *)tag_get(OLD_SHADER_DEFINITION_TAG, shader_index);
	long layer_count = 0;
	long layer_shader_indices[4];
	long type;
	bool two_sided = false;
	bool alpha_tested = false;
	long framebuffer_blend_function = NONE;

	match_assert(THIS_FILE, 237, global_d3d_device);

	if (shader_depth > 0)
	{
		long const maximum_shader_depth = 32;

		if (shader_depth > maximum_shader_depth)
		{
			error(_error_silent, "### ERROR shader '%s' recursively calls over %d shaders", shader_name, maximum_shader_depth);
			success = false;
		}
	}
	else
	{
		csstrnzcpy(shader_name, tag_get_name(shader_index), sizeof(shader_name));
	}

	if (success)
	{
		if (base_shader->base.type == _shader_type_transparent_generic)
		{
			_shader_transparent_generic const *shader = &((shader_transparent_generic const *)shader_get_and_verify_type(base_shader, _shader_type_transparent_generic))->generic;

			for (layer_count = 0; layer_count < shader->extra_layers.count; layer_count++)
			{
				layer_shader_indices[layer_count] = TAG_BLOCK_GET_ELEMENT(&shader->extra_layers, layer_count, tag_reference)->index;
			}
			type = shader->type;
			two_sided = TEST_FLAG(shader->flags, _shader_transparent_generic_two_sided_bit);
			alpha_tested = TEST_FLAG(shader->flags, _shader_transparent_generic_alpha_tested_bit);
			framebuffer_blend_function = shader->framebuffer_blend_function;
			success = shader_transparent_generic_create(base_shader, &pixel_shader);
		}
		else if (base_shader->base.type == _shader_type_transparent_chicago)
		{
			_shader_transparent_chicago const *shader = &((shader_transparent_chicago const *)shader_get_and_verify_type(base_shader, _shader_type_transparent_chicago))->chicago;

			for (layer_count = 0; layer_count < shader->extra_layers.count; layer_count++)
			{
				layer_shader_indices[layer_count] = TAG_BLOCK_GET_ELEMENT(&shader->extra_layers, layer_count, tag_reference)->index;
			}
			type = shader->type;
			two_sided = TEST_FLAG(shader->flags, _shader_transparent_chicago_two_sided_bit);
			alpha_tested = TEST_FLAG(shader->flags, _shader_transparent_chicago_alpha_tested_bit);
			framebuffer_blend_function = shader->framebuffer_blend_function;
			success = shader_transparent_chicago_create(base_shader, &pixel_shader);
		}
		else
		{
			success = false;
		}
	}

	if (success)
	{
		real cinematic_layers[4];

		csmemset(cinematic_layers, 0, sizeof(cinematic_layers));

		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		rasterizer_submit_renderstate(D3DRS_CULLMODE, two_sided ? D3DCULL_NONE : _cull_front);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, alpha_tested ? true : false);
		rasterizer_submit_renderstate(D3DRS_ALPHAREF, 128);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
		rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
		rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
		rasterizer_set_framebuffer_blend_function((short)framebuffer_blend_function);
		rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);

		if (base_shader->base.type == _shader_type_transparent_generic)
		{
			_shader_transparent_generic const *shader = &((shader_transparent_generic const *)shader_get_and_verify_type(base_shader, _shader_type_transparent_generic))->generic;
			long map_index;

			match_assert(THIS_FILE, 340, shader->type>=0 && shader->type<NUMBER_OF_SHADER_TRANSPARENT_GENERIC_TYPES);

			for (map_index = 0; map_index < MAXIMUM_MAPS_PER_SHADER_TRANSPARENT_GENERIC; map_index++)
			{
				if (map_index < shader->maps.count)
				{
					shader_transparent_generic_map const *map = TAG_BLOCK_GET_ELEMENT(&shader->maps, map_index, shader_transparent_generic_map);
					long texture_types_table[NUMBER_OF_SHADER_TRANSPARENT_GENERIC_TYPES] =
					{
						_bitmap_type_2d,
						_bitmap_type_cube_map,
						_bitmap_type_cube_map
					};
					long address_modes_table[NUMBER_OF_SHADER_TRANSPARENT_GENERIC_TYPES] =
					{
						D3DTADDRESS_WRAP,
						D3DTADDRESS_CLAMP,
						D3DTADDRESS_CLAMP
					};
					long bitmap_type = map_index > 0 ? _bitmap_type_2d : texture_types_table[shader->type];
					long u_address;
					long v_address;

					rasterizer_set_texture((short)map_index, (short)bitmap_type, 0, map->map.index, 0, 0.0f);
					cinematic_layers[map_index] = rasterizer_get_cinematic_layer(map->cinematic_layer);

					if (bitmap_type == _bitmap_type_2d && TEST_FLAG(map->flags, _shader_transparent_generic_map_u_clamped_bit))
					{
						u_address = D3DTADDRESS_CLAMP;
					}
					else
					{
						u_address = map_index > 0 ? D3DTADDRESS_WRAP : address_modes_table[shader->type];
					}

					if (bitmap_type == _bitmap_type_2d && TEST_FLAG(map->flags, _shader_transparent_generic_map_v_clamped_bit))
					{
						v_address = D3DTADDRESS_CLAMP;
					}
					else
					{
						v_address = map_index > 0 ? D3DTADDRESS_WRAP : address_modes_table[shader->type];
					}

					rasterizer_submit_texture_stage_state(map_index, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE);
					rasterizer_submit_texture_stage_state(map_index, D3DTSS_ADDRESSU, u_address);
					rasterizer_submit_texture_stage_state(map_index, D3DTSS_ADDRESSV, v_address);
					rasterizer_submit_texture_stage_state(map_index, D3DTSS_ADDRESSW, map_index > 0 ? D3DTADDRESS_WRAP : address_modes_table[shader->type]);
					rasterizer_submit_texture_stage_state(map_index, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
					rasterizer_submit_texture_stage_state(map_index, D3DTSS_MINFILTER, TEST_FLAG(map->flags, _shader_transparent_generic_map_point_sampled_bit) ? D3DTEXF_POINT : D3DTEXF_LINEAR);
					rasterizer_submit_texture_stage_state(map_index, D3DTSS_MIPFILTER, TEST_FLAG(map->flags, _shader_transparent_generic_map_point_sampled_bit) ? D3DTEXF_POINT : D3DTEXF_LINEAR);
				}
			}
		}
		else if (base_shader->base.type == _shader_type_transparent_chicago)
		{
			_shader_transparent_chicago const *shader = &((shader_transparent_chicago const *)shader_get_and_verify_type(base_shader, _shader_type_transparent_chicago))->chicago;
			long map_index;

			match_assert(THIS_FILE, 408, shader->type>=0 && shader->type<NUMBER_OF_SHADER_TRANSPARENT_CHICAGO_TYPES);

			rasterizer_submit_renderstate(D3DRS_CULLMODE, TEST_FLAG(shader->flags, _shader_transparent_chicago_two_sided_bit) ? D3DCULL_NONE : D3DCULL_CCW);
			rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, TEST_FLAG(shader->flags, _shader_transparent_chicago_alpha_tested_bit) ? true : false);

			for (map_index = 0; map_index < MAXIMUM_MAPS_PER_SHADER_TRANSPARENT_CHICAGO; map_index++)
			{
				if (map_index < shader->maps.count)
				{
					shader_transparent_chicago_map const *map = TAG_BLOCK_GET_ELEMENT(&shader->maps, map_index, shader_transparent_chicago_map);
					long texture_types_table[NUMBER_OF_SHADER_TRANSPARENT_CHICAGO_TYPES] =
					{
						_bitmap_type_2d,
						_bitmap_type_cube_map,
						_bitmap_type_cube_map
					};
					long address_modes_table[NUMBER_OF_SHADER_TRANSPARENT_CHICAGO_TYPES] =
					{
						D3DTADDRESS_WRAP,
						D3DTADDRESS_CLAMP,
						D3DTADDRESS_CLAMP
					};
					long bitmap_type = map_index > 0 ? _bitmap_type_2d : texture_types_table[shader->type];
					long u_address;
					long v_address;

					rasterizer_set_texture((short)map_index, (short)bitmap_type, 0, map->map.index, 0, 0.0f);

					if (bitmap_type == _bitmap_type_2d && TEST_FLAG(map->flags, _shader_transparent_chicago_map_u_clamped_bit))
					{
						u_address = D3DTADDRESS_CLAMP;
					}
					else
					{
						u_address = map_index > 0 ? D3DTADDRESS_WRAP : address_modes_table[shader->type];
					}

					if (bitmap_type == _bitmap_type_2d && TEST_FLAG(map->flags, _shader_transparent_chicago_map_v_clamped_bit))
					{
						v_address = D3DTADDRESS_CLAMP;
					}
					else
					{
						v_address = map_index > 0 ? D3DTADDRESS_WRAP : address_modes_table[shader->type];
					}

					rasterizer_submit_texture_stage_state(map_index, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE);
					rasterizer_submit_texture_stage_state(map_index, D3DTSS_ADDRESSU, u_address);
					rasterizer_submit_texture_stage_state(map_index, D3DTSS_ADDRESSV, v_address);
					rasterizer_submit_texture_stage_state(map_index, D3DTSS_ADDRESSW, map_index > 0 ? D3DTADDRESS_WRAP : address_modes_table[shader->type]);
					rasterizer_submit_texture_stage_state(map_index, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
					rasterizer_submit_texture_stage_state(map_index, D3DTSS_MINFILTER, TEST_FLAG(map->flags, _shader_transparent_chicago_map_point_sampled_bit) ? D3DTEXF_POINT : D3DTEXF_LINEAR);
					rasterizer_submit_texture_stage_state(map_index, D3DTSS_MIPFILTER, TEST_FLAG(map->flags, _shader_transparent_chicago_map_point_sampled_bit) ? D3DTEXF_POINT : D3DTEXF_LINEAR);
				}
			}
		}

		TACO_SALAD_set_vertex_shader(type, section, section_info, part);

		{
			real vsh_constants__texanim[VSH_CONSTANTS__TEXANIM_COUNT][4] =
			{
				{ 1.0f, 0.0f, 0.0f, 0.0f },
				{ 0.0f, 1.0f, 0.0f, 0.0f },
				{ 1.0f, 0.0f, 0.0f, 0.0f },
				{ 0.0f, 1.0f, 0.0f, 0.0f },
				{ 1.0f, 0.0f, 0.0f, 0.0f },
				{ 0.0f, 1.0f, 0.0f, 0.0f },
				{ 1.0f, 0.0f, 0.0f, 0.0f },
				{ 0.0f, 1.0f, 0.0f, 0.0f }
			};

			if (base_shader->base.type == _shader_type_transparent_generic)
			{
				_shader_transparent_generic const *shader = &((shader_transparent_generic const *)shader_get_and_verify_type(base_shader, _shader_type_transparent_generic))->generic;
				long map_index;

				for (map_index = 0; map_index < shader->maps.count; map_index++)
				{
					shader_transparent_generic_map const *map = TAG_BLOCK_GET_ELEMENT(&shader->maps, map_index, shader_transparent_generic_map);

					vsh_constants__texanim[map_index * 2 + 0][0] = map->scale.i;
					vsh_constants__texanim[map_index * 2 + 1][1] = map->scale.j;
					vsh_constants__texanim[map_index * 2 + 0][3] = map->offset.i;
					vsh_constants__texanim[map_index * 2 + 1][3] = map->offset.j;
				}
			}
			else if (base_shader->base.type == _shader_type_transparent_chicago)
			{
				_shader_transparent_chicago const *shader = &((shader_transparent_chicago const *)shader_get_and_verify_type(base_shader, _shader_type_transparent_chicago))->chicago;
				long map_index;

				for (map_index = 0; map_index < shader->maps.count; map_index++)
				{
					shader_transparent_chicago_map const *map = TAG_BLOCK_GET_ELEMENT(&shader->maps, map_index, shader_transparent_chicago_map);

					vsh_constants__texanim[map_index * 2 + 0][0] = map->scale.i;
					vsh_constants__texanim[map_index * 2 + 1][1] = map->scale.j;
					vsh_constants__texanim[map_index * 2 + 0][3] = map->offset.i;
					vsh_constants__texanim[map_index * 2 + 1][3] = map->offset.j;
				}
			}

			rasterizer_submit_vertex_shader_constant(VSH_CONSTANTS__TEXANIM_OFFSET, vsh_constants__texanim, VSH_CONSTANTS__TEXANIM_COUNT);
		}

		if (base_shader->base.type == _shader_type_transparent_generic)
		{
			_shader_transparent_generic const *shader = &((shader_transparent_generic const *)shader_get_and_verify_type(base_shader, _shader_type_transparent_generic))->generic;
			long stage_index;

			for (stage_index = 0; stage_index < shader->stages.count; stage_index++)
			{
				shader_transparent_generic_stage const *stage = TAG_BLOCK_GET_ELEMENT(&shader->stages, stage_index, shader_transparent_generic_stage);

				if (TEST_FLAG(stage->flags, _shader_transparent_generic_stage_constants_from_cinematic_layers_bit))
				{
					real_argb_color constant_color0 = { cinematic_layers[0], 0.0f, 0.0f, cinematic_layers[2] };
					real_argb_color constant_color1 = { cinematic_layers[1], 0.0f, 0.0f, cinematic_layers[3] };

					pixel_shader.definition.PSConstant0[stage_index] = real_argb_color_to_pixel32(&constant_color0);
					pixel_shader.definition.PSConstant1[stage_index] = real_argb_color_to_pixel32(&constant_color1);
				}
				else
				{
					real_argb_color constant_color0;
					real_vector4d delta;
					real period = 1.0f;
					real time;

					if (stage->constant_color0_animation_period != 0.0f)
					{
						period = stage->constant_color0_animation_period;
					}

					if (animation && TEST_FLAG(stage->flags, _shader_transparent_generic_stage_a_out_controls_color0_animation_bit))
					{
						time = animation->values[0];
					}
					else
					{
						time = periodic_function_evaluate(stage->constant_color0_animation_function, global_frame_parameters.time / stage->constant_color0_animation_period);
					}

					subtract_vectors4d((real_vector4d const *)&stage->constant_color0_animation_upper_bound, (real_vector4d const *)&stage->constant_color0_animation_lower_bound, &delta);
					offset_vector4d((real_vector4d const *)&stage->constant_color0_animation_lower_bound, &delta, time, (real_vector4d *)&constant_color0);

					match_assert(THIS_FILE, 595, constant_color0.red  >=0.0f && constant_color0.red  <=1.0f);
					match_assert(THIS_FILE, 596, constant_color0.green>=0.0f && constant_color0.green<=1.0f);
					match_assert(THIS_FILE, 597, constant_color0.blue >=0.0f && constant_color0.blue <=1.0f);

					if (stage->constant_color0_source > 0 && stage->constant_color0_source < 5 && animation && animation->colors)
					{
						real_rgb_color const *external_color = &animation->colors[stage->constant_color0_source - 1];

						match_assert(THIS_FILE, 608, external_color->red  >=0.0f && external_color->red  <=1.0f);
						match_assert(THIS_FILE, 609, external_color->green>=0.0f && external_color->green<=1.0f);
						match_assert(THIS_FILE, 610, external_color->blue >=0.0f && external_color->blue <=1.0f);

						constant_color0.red *= external_color->red;
						constant_color0.green *= external_color->green;
						constant_color0.blue *= external_color->blue;
					}

					pixel_shader.definition.PSConstant0[stage_index] = real_argb_color_to_pixel32(&constant_color0);
				}
			}
		}

		rasterizer_submit_pixel_shader(&pixel_shader);
	}

	return success;
}

bool rasterizer_structure_transparent_geometry_draw(structure_cluster const *cluster, structure_cluster_data const *cluster_data, long shader_index, long part_index)
{
	bool success = false;
	geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&cluster_data->geometry.parts, part_index, geometry_part const);

	match_assert(THIS_FILE, 641, cluster);
	match_assert(THIS_FILE, 642, cluster_data);

	if (!rasterizer_transparent_geometry_BAGEL_DOG(&cluster_data->geometry, &cluster->section_info, part, NULL, shader_index, 0))
	{
		success = rasterizer_transparent_geometry_TACO_SALAD(&cluster_data->geometry, &cluster->section_info, part, NULL, shader_index, 0);
	}

	return success;
}
