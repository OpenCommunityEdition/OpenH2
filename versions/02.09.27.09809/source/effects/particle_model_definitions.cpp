/* ---------- headers */

#include "cseries/cseries.h"
#include "effects/effect_definitions.h"
#include "effects/material_effect_definitions.h"
#include "effects/particle.h"
#include "effects/particle_definition_interface.h"
#include "effects/particle_definitions.h"
#include "effects/particle_model_definitions.h"
#include "effects/particle_states.h"
#include "effects/particle_system.h"
#include "effects/particle_system_definitions.h"
#include "geometry/geometry_definitions_new.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/rasterizer_vertex_shader_definitions.h"
#ifdef _XBOX
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#else
#include "rasterizer/dx8/rasterizer_dx8.h"
#endif
#include "render/shader_extern_info.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess_definitions.h"

#ifdef TAG_BUILD
#include "cache/geometry_cache.h"
#include "cseries/runtime_platform.h"
#include "geometry/geometry_block.h"
#endif

#ifdef _XBOX
#include "cseries/system_headers.h"
#endif

#ifndef _XBOX
#include <stdio.h>
#endif

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\effects\\particle_model_definitions.cpp"

enum
{
	/* The rows of the matrix that places a model. */
#ifdef _XBOX
	k_particle_model_transform_register = 12
#else
	k_particle_model_transform_register = 9,
	k_particle_model_vertex_shader_index = 16
#endif
};

/* ---------- types */

struct s_particle_model_render_context
{
	c_particle_model_definition const *definition;
	long color_register_index;
};

/* ---------- globals */

#ifdef _XBOX
static shader_extern_info g_particle_model_extern_info;
#endif

#ifdef TAG_BUILD

extern tag_reference_definition global_shader_reference;
extern flags_definition particle_flags;
extern enum_definition particle_billboard_style_enum;
extern tag_block_definition effect_locations_block;
extern tag_struct_definition global_geometry_block_info_struct;
extern tag_block_definition particle_system_definition_block_new;
extern tag_struct_definition particle_property_scalar_struct_new;

static unsigned long particle_model_effect_group_tags[] = { EFFECT_DEFINITION_TAG, SOUND_DEFINITION_TAG, MATERIAL_EFFECTS_DEFINITION_TAG, NONE };
static tag_reference_definition particle_model_effect_reference = { 0, NONE, particle_model_effect_group_tags };

TAG_BLOCK(particle_models_block, c_particle_model::k_maximum_count, sizeof(c_particle_model), NULL, c_particle_model::format, NULL)
{
	{ _field_string_id, "model name*" },
	{ _field_short_integer, "index start*" },
	{ _field_short_integer, "index count*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(particle_model_vertices_block, c_particle_model_definition::k_maximum_model_vertices, sizeof(s_particle_model_vertex), NULL, NULL, NULL)
{
	{ _field_real_point3d, "position*" },
	{ _field_real_vector3d, "normal*" },
	{ _field_real_vector3d, "tangent*" },
	{ _field_real_vector3d, "binormal*" },
	{ _field_real_point2d, "texcoord*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(particle_model_indices_block, c_particle_model_definition::k_maximum_model_indices, sizeof(word), NULL, NULL, NULL)
{
	{ _field_short_integer, "index*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(cached_data_block, 1, sizeof(c_particle_model_definition::s_cached_data), NULL, NULL, NULL)
{
	{ _field_vertex_buffer, "vertex buffer*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_WITH_FIELDS_FULL(static, particle_model_block, "particle_model", particle_model_block_fields, 1, sizeof(c_particle_model_definition), 0, NULL, NULL, c_particle_model_definition::construct, c_particle_model_definition::delete_element, NULL);
TAG_GROUP_WITH_BLOCK(particle_model, PARTICLE_MODEL_DEFINITION_TAG, 1, FLAG(_tag_group_can_be_reloaded_bit), NONE, c_particle_model_definition::postprocess, particle_model_block);
static tag_field particle_model_block_fields[] =
{
	{ _field_long_flags, "flags", &particle_flags },
	{ _field_long_enum, "orientation", &particle_billboard_style_enum },
	FIELD_PAD(16),
	{ _field_tag_reference, "shader", &global_shader_reference },
	FIELD_EXPLANATION("SCALE X", "scale of model on x axis"),
	{ _field_struct, "scale x", &particle_property_scalar_struct_new },
	FIELD_EXPLANATION("SCALE Y", "scale of model on y axis"),
	{ _field_struct, "scale y", &particle_property_scalar_struct_new },
	FIELD_EXPLANATION("SCALE Z", "scale of model on z axis"),
	{ _field_struct, "scale z", &particle_property_scalar_struct_new },
	FIELD_EXPLANATION("ROTATION", "rotation where 0=0 degrees, 0.5=180 degrees, 1.0=360 degrees"),
	{ _field_struct, "rotation", &particle_property_scalar_struct_new },
	FIELD_EXPLANATION("Spawned Effects", "collision occurs when particle physics has collision, death spawned when particle dies"),
	{ _field_tag_reference, "collision effect#effect, material effect or sound spawned when this particle collides with something", &particle_model_effect_reference },
	{ _field_tag_reference, "death effect#effect, material effect or sound spawned when this particle dies", &particle_model_effect_reference },
	FIELD_EXPLANATION("Attached Particle Systems",
		"Locations:\n"
		"up - particles shoot straight up\n"
		"gravity - particles shoot straight down\n"
		"NONE - opposite of particle direction"),
	{ _field_block, "locations", &effect_locations_block },
	{ _field_block, "attached particle systems", &particle_system_definition_block_new },
	{ _field_block, "models*", &particle_models_block },
	{ _field_block, "raw vertices*", &particle_model_vertices_block },
	{ _field_block, "indices*", &particle_model_indices_block },
	{ _field_block, "cached data", &cached_data_block },
	{ _field_struct, "geometry section info", &global_geometry_block_info_struct },
	FIELD_PAD(16),
	FIELD_PAD(8),
	FIELD_TERMINATOR
};

#endif

/* ---------- public code */

long c_particle_model_definition_interface::get_collision_effect_type(void) const
{
	return m_definition->m_collision_effect.group_tag;
}

long c_particle_model_definition_interface::get_collision_effect(void) const
{
	return m_definition->m_collision_effect.index;
}

long c_particle_model_definition_interface::get_death_effect_type(void) const
{
	return m_definition->m_death_effect.group_tag;
}

long c_particle_model_definition_interface::get_death_effect(void) const
{
	return m_definition->m_death_effect.index;
}

long c_particle_model_definition_interface::get_birth_effect_type(void) const
{
	return NONE;
}

long c_particle_model_definition_interface::get_birth_effect(void) const
{
	return NONE;
}

long c_particle_model_definition_interface::get_attached_system_count(void) const
{
	return m_definition->m_attached_particle_systems.count;
}

c_particle_system_definition const *c_particle_model_definition_interface::get_attached_system_definition(
	long index) const
{
	return TAG_BLOCK_GET_ELEMENT(&m_definition->m_attached_particle_systems, index, c_particle_system_definition const);
}

long c_particle_model_definition_interface::get_effect_location_count(void) const
{
	return m_definition->m_locations.count;
}

effect_location_definition const *c_particle_model_definition_interface::get_effect_locations(void) const
{
	return (effect_location_definition const *)m_definition->m_locations.address;
}

s_shader_postprocess_definition_new const *c_particle_model_definition_interface::get_postprocess_definition(void) const
{
	s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, m_definition->m_shader.index);

	return TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, 0, s_shader_postprocess_definition_new const);
}

void c_particle_model_definition_interface::render(
	c_particle_system const *system,
	c_particle_location const *location,
	long layer_index,
	long pass_index) const
{
	m_definition->render_particles(system, location, m_tag_index, layer_index, pass_index);
}

bool c_particle_model_definition_interface::get_has_sweetener(void) const
{
	return TEST_BIT(m_definition->m_flags, _particle_has_sweetener_bit);
}

bool c_particle_model_definition_interface::get_particle_dies_at_rest(void) const
{
	return TEST_BIT(m_definition->m_flags, _particle_dies_at_rest_bit);
}

bool c_particle_model_definition_interface::get_particle_dies_on_structure_collision(void) const
{
	return TEST_BIT(m_definition->m_flags, _particle_dies_on_structure_collision_bit);
}

bool c_particle_model_definition_interface::get_particle_dies_on_media_collision(void) const
{
	return TEST_BIT(m_definition->m_flags, _particle_dies_on_media_collision_bit);
}

bool c_particle_model_definition_interface::get_particle_dies_on_air_collision(void) const
{
	return TEST_BIT(m_definition->m_flags, _particle_dies_on_air_collision_bit);
}

bool c_particle_model_definition_interface::get_particle_lightmap_lit(void) const
{
	return TEST_BIT(m_definition->m_flags, _particle_lightmap_lit_bit);
}

bool c_particle_model_definition_interface::get_particle_tint_from_diffuse_texture(void) const
{
	return TEST_BIT(m_definition->m_flags, _particle_tint_from_diffuse_texture_bit);
}

real c_particle_model_definition_interface::get_max_particle_radius(void) const
{
	return 1.0f;
}

void c_particle_model_definition_interface::set_tag_index(
	long tag_index)
{
	c_particle_definition_interface::set_tag_index(tag_index);
	m_definition = c_particle_model_definition::get(tag_index);
}

#ifdef _XBOX

void c_particle_model_definition::render_particles(
	c_particle_system const *system,
	c_particle_location const *location,
	long shader_index,
	long layer_index,
	long pass_index) const
{
	long const shader_implementation_index = 1;
	s_shader_pass_postprocess_implementation_new const *pass_implementation = shader_get_pass_implementation(m_shader.index, 0, layer_index, pass_index, shader_implementation_index);
	c_vertex_shader_definition const *vertex_shader = c_vertex_shader_definition::get(pass_implementation->vertex_shader_index);
	c_vertex_shader_classification const *classification = vertex_shader->get_classification(_geometry_classification_rigid);
	c_particle_state_list particle_states;
	s_particle_model_render_context callback_data;

	if (loaded_in_cache())
	{
		rasterizer_submit_geometry_vertex_shader(pass_implementation->vertex_shader_index, _geometry_classification_rigid, 0);
		rasterizer_submit_vertex_buffer(get_vertex_buffer());
		rasterizer_submit_stream_and_declaration_flush();
		rasterizer_submit_geometry_decompression(0, NULL);

		initialize_default_shader_extern_info(&g_particle_model_extern_info);
		g_particle_model_extern_info.context_interface = c_particle_system::shader_context_function;
		g_particle_model_extern_info.context = (long)system;
		rasterizer_shader_signal_new_extern_info(&g_particle_model_extern_info);
		rasterizer_shader_submit(m_shader.index, 0, layer_index, pass_index, shader_implementation_index, 10000.0f);

		callback_data.definition = this;
		callback_data.color_register_index = classification->get_attribute_register_index(_rasterizer_vertex_attribute_color);

		particle_states.set_particle_system(system);
		particle_states.set_particle_location(location);
		particle_states.update_states(m_used_particle_states & (c_particle_state::k_all_states & ~c_particle_state::k_particle_states));
		::render_particles(system, location, &particle_states, render_callback, &callback_data);
	}
}

#else

void c_particle_model_definition::render_particles(
	c_particle_system const *system,
	c_particle_location const *location,
	long shader_index,
	long layer_index,
	long pass_index) const
{
	c_particle_state_list particle_states;

	if (loaded_in_cache())
	{
		rasterizer_vertex_buffer const *vertex_buffer = get_vertex_buffer();
		s_particle_model_render_context callback_data;

		rasterizer_set_vertex_shader(k_particle_model_vertex_shader_index);
		IDirect3DDevice8_SetStreamSource(global_d3d_device, 0, (IDirect3DVertexBuffer8 *)vertex_buffer->hardware_format, vertex_buffer->stride);
		IDirect3DDevice8_SetIndices(global_d3d_device, (IDirect3DIndexBuffer8 *)get_triangle_buffer()->hardware_format, 0);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, TRUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_TEXTUREFACTOR, 0x80808080);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDOP, D3DBLENDOP_ADD);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, FALSE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLORARG1, D3DTA_TFACTOR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAARG1, D3DTA_TFACTOR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_COLOROP, D3DTOP_DISABLE);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);

		callback_data.definition = this;

		particle_states.set_particle_system(system);
		particle_states.set_particle_location(location);
		particle_states.update_states(m_used_particle_states & (c_particle_state::k_all_states & ~c_particle_state::k_particle_states));
		::render_particles(system, location, &particle_states, render_callback, &callback_data);
	}
}

#endif

void c_particle_model_definition::render_callback(
	c_particle const *particle,
	c_particle_state_list *particle_states,
	real_point3d const &position,
	real_vector3d const &direction,
	real scale,
	real_argb_color const &tint_color,
	void *user_data)
{
	s_particle_model_render_context const *context = (s_particle_model_render_context const *)user_data;
	c_particle_model_definition const *definition = context->definition;
	c_particle_model const &model = definition->get_model(particle->m_random_seed[3] % definition->m_models.count);
	real rotation = 0.0f;
	real_matrix3x3 rotate;
	real_matrix3x3 orientation;
	real scale_x;
	real scale_y;
	real scale_z;
	real sine_theta;
	real cos_theta;
#ifdef _XBOX
	unsigned short const *indices;
#endif

	particle_states->update_states(definition->m_used_particle_states & c_particle_state::k_particle_states);
	rotation = definition->m_rotation.evaluate(particle_states) * (2.0f * _pi);
	sine_theta = sine(rotation);
	cos_theta = cosine(rotation);
	scale_x = definition->m_scale_x.evaluate(particle_states) * scale;
	scale_y = definition->m_scale_y.evaluate(particle_states) * scale;
	scale_z = definition->m_scale_z.evaluate(particle_states) * scale;

	switch (definition->m_orientation)
	{
	case _orientation_screen_facing:
	case _orientation_parallel_to_direction:
	case _orientation_vertical:
		matrix3x3_from_axis_and_angle(&rotate, global_left3d, sine_theta, cos_theta);
		break;
	case _orientation_perpendicular_to_direction:
	case _orientation_horizontal:
		matrix3x3_from_axis_and_angle(&rotate, global_up3d, sine_theta, cos_theta);
		break;
	default:
		match_unreachable(THIS_FILE, 309);
		break;
	}

	scale_vector3d(&rotate.forward, scale_x, &rotate.forward);
	scale_vector3d(&rotate.left, scale_y, &rotate.left);
	scale_vector3d(&rotate.up, scale_z, &rotate.up);

	switch (definition->m_orientation)
	{
	case _orientation_screen_facing:
		orientation.up = global_window_parameters.camera.up;
		negate_vector3d(&global_window_parameters.camera.forward, &orientation.forward);
		cross_product3d(&orientation.up, &orientation.forward, &orientation.left);
		break;
	case _orientation_parallel_to_direction:
	case _orientation_perpendicular_to_direction:
		orientation.up = direction;
		normalize3d(&orientation.up);
		perpendicular3d(&orientation.up, &orientation.forward);
		cross_product3d(&orientation.up, &orientation.forward, &orientation.left);
		break;
	case _orientation_vertical:
	case _orientation_horizontal:
		orientation.up = *global_up3d;
		cross_product3d(&orientation.up, &global_window_parameters.camera.forward, &orientation.left);
		cross_product3d(&orientation.left, &orientation.up, &orientation.forward);
		break;
	}

	matrix3x3_multiply(&orientation, &rotate, &rotate);

#ifdef _XBOX
	indices = definition->get_indices();
	D3DDevice::SetVertexData4f(k_particle_model_transform_register, rotate.forward.i, rotate.left.i, rotate.up.i, position.x);
	D3DDevice::SetVertexData4f(k_particle_model_transform_register + 1, rotate.forward.j, rotate.left.j, rotate.up.j, position.y);
	D3DDevice::SetVertexData4f(k_particle_model_transform_register + 2, rotate.forward.k, rotate.left.k, rotate.up.k, position.z);

	if (context->color_register_index != NONE)
	{
		D3DDevice::SetVertexData4f(context->color_register_index, tint_color.red, tint_color.green, tint_color.blue, tint_color.alpha);
	}

	rasterizer_submit_indices(D3DPT_TRIANGLELIST, indices + model.get_index_start(), model.get_index_count(), definition->m_shader.index);
#else
	{
		real matrix[3][4];

		matrix[0][0] = rotate.forward.i;
		matrix[0][1] = rotate.left.i;
		matrix[0][2] = rotate.up.i;
		matrix[0][3] = position.x;
		matrix[1][0] = rotate.forward.j;
		matrix[1][1] = rotate.left.j;
		matrix[1][2] = rotate.up.j;
		matrix[1][3] = position.y;
		matrix[2][0] = rotate.forward.k;
		matrix[2][1] = rotate.left.k;
		matrix[2][2] = rotate.up.k;
		matrix[2][3] = position.z;
		IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, k_particle_model_transform_register, matrix, NUMBEROF(matrix));
		IDirect3DDevice8_DrawIndexedPrimitive(global_d3d_device, D3DPT_TRIANGLELIST, 0, definition->get_vertex_count(), model.get_index_start(), model.get_index_count() / 3);
	}
#endif
}

bool c_particle_model_definition::loaded_in_cache(void) const
{
	return geometry_cache_block_load((geometry_block_info *)&m_geometry_block_info);
}

c_particle_model_definition::s_cached_data *c_particle_model_definition::get_cached_data(void) const
{
	return TAG_BLOCK_GET_ELEMENT(&m_cached_data, 0, s_cached_data);
}

#ifdef TAG_BUILD

void c_particle_model_definition::add_indices(
	word const *indices,
	long count)
{
	long first_index = m_indices.count;

	match_assert(THIS_FILE, 539, indices!=NULL);
	match_assert(THIS_FILE, 540, count>= 0);

	tag_block_resize(&m_indices, m_indices.count + count);
	if (count > 0)
	{
		word *new_indices = TAG_BLOCK_GET_ELEMENT(&m_indices, first_index, word);

		csmemcpy(new_indices, indices, count * sizeof(word));
	}
}

void c_particle_model_definition::add_vertices(
	s_particle_model_vertex const *vertices,
	long count)
{
	long first_vertex_index = m_vertices.count;

	match_assert(THIS_FILE, 556, vertices!=NULL);
	match_assert(THIS_FILE, 557, count>= 0);

	tag_block_resize(&m_vertices, m_vertices.count + count);
	if (count > 0)
	{
		s_particle_model_vertex *new_vertices = TAG_BLOCK_GET_ELEMENT(&m_vertices, first_vertex_index, s_particle_model_vertex);

		csmemcpy(new_vertices, vertices, count * sizeof(s_particle_model_vertex));
	}
}

void c_particle_model_definition::clear(void)
{
	tag_block_resize(&m_vertices, 0);
	tag_block_resize(&m_indices, 0);
	tag_block_resize(&m_models, 0);
}

long c_particle_model_definition::new_model(
	string_id name)
{
	long model_index = tag_block_add_element(&m_models);

	if (model_index != NONE)
	{
		c_particle_model &model = get_model(model_index);

		model.set_index_range((unsigned short)m_indices.count, 0);
		model.set_name(name);
	}

	return model_index;
}

void c_particle_model_definition::delete_model(
	long model_index)
{
	tag_block_delete_element(&m_models, model_index);
}

char *c_particle_model::format(
	long tag_index,
	tag_block *block,
	long element_index,
	char *string,
	long string_size)
{
	c_particle_model const *model = TAG_BLOCK_GET_ELEMENT(block, element_index, c_particle_model const);

	_snprintf(string, string_size, "%d: %s", element_index, string_id_get_string_const(model->m_name));

	return string;
}

void c_particle_model_definition::construct(
	c_particle_model_definition *definition)
{
	particle_property_set_default(&definition->m_scale_x, c_particle_state::_particle_age, c_particle_state::_particle_random_seed_1, c_function_definition::_function_type_constant, 1.0f, 1.0f);
	particle_property_set_default(&definition->m_scale_y, c_particle_state::_particle_age, c_particle_state::_particle_random_seed_1, c_function_definition::_function_type_constant, 1.0f, 1.0f);
	particle_property_set_default(&definition->m_scale_z, c_particle_state::_particle_age, c_particle_state::_particle_random_seed_1, c_function_definition::_function_type_constant, 1.0f, 1.0f);
	particle_property_set_default(&definition->m_rotation, c_particle_state::_particle_rotation, c_particle_state::_particle_random_seed_1, c_function_definition::_function_type_identity, 0.0f, 1.0f);
}

bool c_particle_model_definition::postprocess(
	long tag_index,
	bool for_editing)
{
	c_particle_model_definition *particle_model = (c_particle_model_definition *)tag_get(PARTICLE_MODEL_DEFINITION_TAG, tag_index);

	if (!for_editing)
	{
		geometry_vertex_buffer_interface const *vertex_buffer_interface = geometry_vertex_buffer_interface_get();
		rasterizer_vertex_declaration const *declaration = rasterizer_vertex_get_declaration(
			get_runtime_platform_type() == _runtime_platform_xbox ? _rasterizer_vertex_declaration_particle_model_compressed : _rasterizer_vertex_declaration_particle_model);
		s_cached_data *cached_data;

		tag_block_resize(&particle_model->m_cached_data, 0);
		tag_block_resize(&particle_model->m_cached_data, 1);
		cached_data = particle_model->get_cached_data();
		geometry_block_info_initialize(&particle_model->m_geometry_block_info);

		if (particle_model->m_vertices.count > 0 && !(vertex_buffer_interface->geometry_is_prebuilt && vertex_buffer_interface->geometry_is_prebuilt()))
		{
			if (vertex_buffer_interface->vertex_buffer_new(&cached_data->vertex_buffer, declaration, particle_model->m_vertices.count, 0, 0, false, NULL, 0, tag_index))
			{
				void *data = NULL;
				long buffer_size = 0;
				s_particle_model_vertex const *vertex = TAG_BLOCK_GET_ELEMENT(&particle_model->m_vertices, 0, s_particle_model_vertex const);

				if (vertex_buffer_interface->vertex_buffer_lock(&cached_data->vertex_buffer, 0, particle_model->m_vertices.count, &data, &buffer_size))
				{
					for (long vertex_index = 0; vertex_index < particle_model->m_vertices.count; vertex_index++, vertex++)
					{
						for (unsigned long register_index = 0; register_index < NUMBEROF(declaration->register_mappings); register_index++)
						{
							rasterizer_vertex_register_mapping const *register_mapping = &declaration->register_mappings[register_index];

							if (register_mapping->attribute >= 0)
							{
								switch (register_mapping->attribute)
								{
								case _rasterizer_vertex_attribute_position:
									rasterizer_vertex_write_real_point3d(register_mapping, &vertex->position, &data);
									break;
								case _rasterizer_vertex_attribute_texcoord:
									rasterizer_vertex_write_real_point2d(register_mapping, &vertex->texcoord, &data);
									break;
								case _rasterizer_vertex_attribute_normal:
									rasterizer_vertex_write_real_vector3d(register_mapping, &vertex->normal, &data);
									break;
								case _rasterizer_vertex_attribute_binormal:
									rasterizer_vertex_write_real_vector3d(register_mapping, &vertex->binormal, &data);
									break;
								case _rasterizer_vertex_attribute_tangent:
									rasterizer_vertex_write_real_vector3d(register_mapping, &vertex->tangent, &data);
									break;
								default:
									match_unreachable(THIS_FILE, 442);
									break;
								}
							}
							else if (register_mapping->attribute == _rasterizer_vertex_attribute_skip_bytes)
							{
								match_assert(THIS_FILE, 447, register_mapping->format>0);
								csmemset(data, 0, register_mapping->format);
								data = (byte *)data + register_mapping->format;
							}
							else if (register_mapping->attribute == _rasterizer_vertex_attribute_terminator)
							{
								break;
							}
						}
					}

					vertex_buffer_interface->vertex_buffer_unlock(&cached_data->vertex_buffer);
				}
			}

			if (get_runtime_platform_type() == _runtime_platform_not_xbox)
			{
				rasterizer_triangle_buffer_new(&particle_model->m_triangle_buffer, 0, particle_model->m_indices.count / 3, particle_model->m_indices.address);
			}
		}

		if (get_runtime_platform_type() == _runtime_platform_xbox)
		{
			geometry_section_build_block_info(tag_index, &particle_model->m_cached_data, &particle_model->m_geometry_block_info);
			geometry_section_prepare_for_cache(tag_index, particle_model, sizeof(c_particle_model_definition), &particle_model->m_cached_data, &particle_model->m_geometry_block_info, _tag_file_cache_invalid, NULL);
		}

		particle_model->m_scale_x.postprocess(true);
		particle_model->m_scale_y.postprocess(true);
		particle_model->m_scale_z.postprocess(true);
		particle_model->m_rotation.postprocess(true);
		particle_model->m_used_particle_states = 0;
		particle_model->m_unknown_flags = 0;
		particle_model->m_used_particle_states |= particle_model->m_scale_x.get_used_particle_states();
		particle_model->m_used_particle_states |= particle_model->m_scale_y.get_used_particle_states();
		particle_model->m_used_particle_states |= particle_model->m_scale_z.get_used_particle_states();
		particle_model->m_used_particle_states |= particle_model->m_rotation.get_used_particle_states();
	}
	else
	{
		if (particle_model->m_cached_data.count > 0)
		{
			particle_model->get_cached_data()->vertex_buffer.hardware_format = NULL;
		}
		particle_model->m_triangle_buffer.hardware_format = NULL;
	}

	return true;
}

void c_particle_model_definition::delete_element(
	tag_block *block,
	long element_index)
{
	c_particle_model_definition *definition = TAG_BLOCK_GET_ELEMENT(block, element_index, c_particle_model_definition);

	geometry_cache_block_delete(&definition->m_geometry_block_info);

	if (definition->m_cached_data.count > 0)
	{
		geometry_vertex_buffer_interface const *vertex_buffer_interface = geometry_vertex_buffer_interface_get();
		s_cached_data *cached_data = definition->get_cached_data();

		vertex_buffer_interface->vertex_buffer_delete(&cached_data->vertex_buffer);
		cached_data->vertex_buffer.hardware_format = NULL;
	}

	if (get_runtime_platform_type() == _runtime_platform_not_xbox)
	{
		rasterizer_triangle_buffer_delete(&definition->m_triangle_buffer);
	}

	definition->m_triangle_buffer.hardware_format = NULL;
}

#endif
