/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "effects/effect_definitions.h"
#include "effects/particle.h"
#include "effects/particle_definition_interface.h"
#include "effects/particle_definitions.h"
#include "effects/particle_states.h"
#include "effects/particle_system.h"
#include "effects/particle_system_definitions.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/xbox/rasterizer_xbox_particles.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "render/render_submit.h"
#include "render/shader_extern_info.h"
#include "shaders/shader_definitions.h"

/* ---------- constants */

/* How one particle shows its sprite. */
enum
{
	_particle_flip_u_bit = 0,
	_particle_flip_v_bit
};

/* ---------- types */

struct s_particle_render_context
{
	c_particle_definition const *definition;
	struct bitmap_group const *bitmap_group;
	bitmap_group_sequence const *bitmap_sequence;
	real aspect_ratio;
};

/* ---------- globals */

static shader_extern_info g_particle_extern_info;

/* ---------- public code */

long c_particle_sprite_definition_interface::get_collision_effect_type(void) const
{
	return m_definition->m_collision_effect.group_tag;
}

long c_particle_sprite_definition_interface::get_collision_effect(void) const
{
	return m_definition->m_collision_effect.index;
}

long c_particle_sprite_definition_interface::get_death_effect_type(void) const
{
	return m_definition->m_death_effect.group_tag;
}

long c_particle_sprite_definition_interface::get_death_effect(void) const
{
	return m_definition->m_death_effect.index;
}

long c_particle_sprite_definition_interface::get_birth_effect_type(void) const
{
	return NONE;
}

long c_particle_sprite_definition_interface::get_birth_effect(void) const
{
	return NONE;
}

long c_particle_sprite_definition_interface::get_attached_system_count(void) const
{
	return m_definition->m_attached_particle_systems.count;
}

c_particle_system_definition const *c_particle_sprite_definition_interface::get_attached_system_definition(
	long index) const
{
	return TAG_BLOCK_GET_ELEMENT(&m_definition->m_attached_particle_systems, index, c_particle_system_definition const);
}

long c_particle_sprite_definition_interface::get_effect_location_count(void) const
{
	return m_definition->m_locations.count;
}

effect_location_definition const *c_particle_sprite_definition_interface::get_effect_locations(void) const
{
	return (effect_location_definition const *)m_definition->m_locations.address;
}

s_shader_postprocess_definition_new const *c_particle_sprite_definition_interface::get_postprocess_definition(void) const
{
	return m_definition->get_postprocess_definition();
}

void c_particle_sprite_definition_interface::render(
	c_particle_system const *system,
	c_particle_location const *location,
	long layer_index,
	long pass_index) const
{
	m_definition->render_particles(system, location, m_tag_index, layer_index, pass_index);
}

bool c_particle_sprite_definition_interface::get_has_sweetener(void) const
{
	return TEST_BIT(m_definition->m_flags, _particle_has_sweetener_bit);
}

bool c_particle_sprite_definition_interface::get_particle_dies_at_rest(void) const
{
	return TEST_BIT(m_definition->m_flags, _particle_dies_at_rest_bit);
}

bool c_particle_sprite_definition_interface::get_particle_dies_on_structure_collision(void) const
{
	return TEST_BIT(m_definition->m_flags, _particle_dies_on_structure_collision_bit);
}

bool c_particle_sprite_definition_interface::get_particle_dies_on_media_collision(void) const
{
	return TEST_BIT(m_definition->m_flags, _particle_dies_on_media_collision_bit);
}

bool c_particle_sprite_definition_interface::get_particle_dies_on_air_collision(void) const
{
	return TEST_BIT(m_definition->m_flags, _particle_dies_on_air_collision_bit);
}

bool c_particle_sprite_definition_interface::get_particle_lightmap_lit(void) const
{
	return TEST_BIT(m_definition->m_flags, _particle_lightmap_lit_bit);
}

bool c_particle_sprite_definition_interface::get_particle_tint_from_diffuse_texture(void) const
{
	return TEST_BIT(m_definition->m_flags, _particle_tint_from_diffuse_texture_bit);
}

real c_particle_sprite_definition_interface::get_max_particle_radius(void) const
{
	c_function_definition const &definition = m_definition->m_scale.get_function();
	real range_min = definition.get_clamp_range_min();
	real range_max = definition.get_clamp_range_max();

	return MAX(range_min, range_max);
}

void c_particle_sprite_definition_interface::set_tag_index(
	long tag_index)
{
	c_particle_definition_interface::set_tag_index(tag_index);
	m_definition = c_particle_definition::get(tag_index);
}

void c_particle_definition::render_particles(
	c_particle_system const *system,
	c_particle_location const *location,
	long shader_index,
	long layer_index,
	long pass_index) const
{
	bool valid = true;

	if (m_postprocess_definition.count > 0)
	{
		initialize_default_shader_extern_info(&g_particle_extern_info);
		g_particle_extern_info.context_interface = c_particle_system::shader_context_function;
		g_particle_extern_info.context = (long)system;
		rasterizer_shader_signal_new_extern_info(&g_particle_extern_info);

		if (rasterizer_particle_group_begin(m_billboard_type, 0, shader_index, layer_index, pass_index, global_identity4x3))
		{
			c_particle_state_list particle_states;
			s_shader_postprocess_definition_new const *postprocess_definition = get_postprocess_definition();
			long bitmap_group_index = NONE;
			s_particle_render_context callback_data;

			render_submit_profile_increment(_render_submit_profile_type_visible, _render_submit_geometry_type_particles, _render_submit_attribute_count);
			render_submit_profile_increment(_render_submit_profile_type_visible, _render_submit_geometry_type_particles, _render_submit_attribute_primitives);
			render_submit_profile_increment(_render_submit_profile_type_visible, _render_submit_geometry_type_particles, _render_submit_attribute_calls);

			callback_data.definition = this;
			callback_data.aspect_ratio = 1.0f;
			callback_data.bitmap_group = NULL;
			callback_data.bitmap_sequence = NULL;

			bitmap_group_index = postprocess_definition->get_bitmap_property(_shader_bitmap_property_diffuse_map)->bitmap_index;

			if (bitmap_group_index != NONE)
			{
				bitmap_group_index = postprocess_definition->get_bitmap(bitmap_group_index)->bitmap_group_index;

				if (bitmap_group_index != NONE)
				{
					callback_data.bitmap_group = bitmap_group_get(bitmap_group_index);

					if (callback_data.bitmap_group->sequences.count > 0)
					{
						callback_data.bitmap_sequence = TAG_BLOCK_GET_ELEMENT(&callback_data.bitmap_group->sequences, callback_data.definition->m_first_sequence_index % callback_data.bitmap_group->sequences.count, bitmap_group_sequence);
					}

					if (callback_data.bitmap_group->bitmaps.count > 0)
					{
						bitmap_data const *bitmap = TAG_BLOCK_GET_ELEMENT(&callback_data.bitmap_group->bitmaps, 0, bitmap_data);

						if (bitmap->width != bitmap->height)
						{
							callback_data.aspect_ratio = (real)bitmap->width / (real)bitmap->height;
						}
					}
					else
					{
						valid = false;
					}
				}
			}

			if (valid)
			{
				particle_states.set_particle_system(system);
				particle_states.set_particle_location(location);
				particle_states.update_states(m_used_particle_states & (c_particle_state::k_all_states & ~c_particle_state::k_particle_states));
				::render_particles(system, location, &particle_states, render_callback, &callback_data);
			}

			rasterizer_particle_group_end();
		}
	}
}

void c_particle_definition::render_callback(
	c_particle const *particle,
	c_particle_state_list *particle_states,
	real_point3d const &position,
	real_vector3d const &direction,
	real scale,
	real_argb_color const &tint_color,
	void *user_data)
{
	s_particle_render_context *render_data = (s_particle_render_context *)user_data;
	c_particle_definition const *definition = render_data->definition;
	unsigned long particle_pixel;
	real next_frame_blend = 0.0f;
	real rotation = 0.0f;
	real_argb_color local_color;
	real_rectangle2d texture0_bounds;
	real_rectangle2d texture1_bounds;
	real_point2d registration_point;

	/* The corner of each frame in the bitmap and its size, then the same of the sprite around the position. */
	real_vector4d texcoord0_expand;
	real_vector4d texcoord1_expand;
	real_vector4d corner_expand;

	particle_states->update_states(definition->m_used_particle_states & c_particle_state::k_particle_states);
	rotation = definition->m_rotation.evaluate(particle_states) * (2.0f * _pi);
	definition->m_color.evaluate_color(particle_states, &local_color.rgb);
	local_color.alpha = definition->m_alpha.evaluate(particle_states) * tint_color.alpha;

	if (definition->m_flags & (FLAG(_particle_lightmap_lit_bit) | FLAG(_particle_tint_from_diffuse_texture_bit)))
	{
		real_rgb_color emitter_tint;

		pixel32_to_real_rgb_color(particle->m_tint_color, &emitter_tint);
		local_color.red = emitter_tint.red * 2.0f * local_color.red;
		local_color.green = emitter_tint.green * 2.0f * local_color.green;
		local_color.blue = emitter_tint.blue * 2.0f * local_color.blue;
	}

	local_color.red *= tint_color.red;
	local_color.green *= tint_color.green;
	local_color.blue *= tint_color.blue;
	local_color.alpha = PIN(local_color.alpha, 0.0f, 1.0f);
	local_color.red = PIN(local_color.red, 0.0f, 1.0f);
	local_color.green = PIN(local_color.green, 0.0f, 1.0f);
	local_color.blue = PIN(local_color.blue, 0.0f, 1.0f);
	particle_pixel = real_argb_color_to_pixel32(&local_color);

	if (TEST_BIT(definition->m_flags, _particle_runtime_single_sprite_bit))
	{
		unsigned long flags = 0;

		texture0_bounds = definition->m_sprite_bounds;
		texture1_bounds = texture0_bounds;
		corner_expand = definition->m_sprite_corner;
		SET_BIT(flags, _particle_flip_u_bit, TEST_BIT(definition->m_flags, _particle_randomly_flip_u_bit) && TEST_BIT(particle->m_random_seed[0], 0));
		SET_BIT(flags, _particle_flip_v_bit, TEST_BIT(definition->m_flags, _particle_randomly_flip_v_bit) && TEST_BIT(particle->m_random_seed[1], 0));
		set_real_vector4d(&texcoord0_expand,
			TEST_BIT(flags, _particle_flip_u_bit) ? texture0_bounds.x1 : texture0_bounds.x0,
			TEST_BIT(flags, _particle_flip_v_bit) ? texture0_bounds.y1 : texture0_bounds.y0,
			TEST_BIT(flags, _particle_flip_u_bit) ? texture0_bounds.x0 - texture0_bounds.x1 : texture0_bounds.x1 - texture0_bounds.x0,
			TEST_BIT(flags, _particle_flip_v_bit) ? texture0_bounds.y0 - texture0_bounds.y1 : texture0_bounds.y1 - texture0_bounds.y0);
		texcoord1_expand = texcoord0_expand;
	}
	else
	{
		set_real_rectangle2d(&texture0_bounds, 0.0f, 1.0f, 0.0f, 1.0f);
		set_real_rectangle2d(&texture1_bounds, 0.0f, 1.0f, 0.0f, 1.0f);
		set_real_point2d(&registration_point, 0.5f, 0.5f);

		if (render_data->bitmap_group && render_data->bitmap_group->type == _bitmap_group_type_sprites)
		{
			if (TEST_BIT(definition->m_flags, _particle_select_random_sequence_bit))
			{
				long sequence_index = definition->m_first_sequence_index + particle->m_random_seed[1] % FLOOR(definition->m_sequence_count, 1);

				sequence_index = PIN(sequence_index, 0, render_data->bitmap_group->sequences.count - 1);
				render_data->bitmap_sequence = TAG_BLOCK_GET_ELEMENT(&render_data->bitmap_group->sequences, sequence_index, bitmap_group_sequence);
			}

			if (render_data->bitmap_sequence)
			{
				long sprite_count = render_data->bitmap_sequence->sprites.count;

				if (TEST_BIT(definition->m_flags, _particle_frame_animation_one_shot_bit))
				{
					sprite_count--;
				}

				if (render_data->bitmap_sequence->sprites.count > 0)
				{
					real real_frame_index = sprite_count * definition->m_frame_index.evaluate(particle_states);
					long frame_index = real_to_long_floor(real_frame_index);
					long next_frame_index = frame_index + 1;
					bitmap_group_sprite const *this_sprite = TAG_BLOCK_GET_ELEMENT(&render_data->bitmap_sequence->sprites, frame_index % render_data->bitmap_sequence->sprites.count, bitmap_group_sprite);
					bitmap_group_sprite const *next_sprite = TAG_BLOCK_GET_ELEMENT(&render_data->bitmap_sequence->sprites, next_frame_index % render_data->bitmap_sequence->sprites.count, bitmap_group_sprite);

					if (!TEST_BIT(definition->m_flags, _particle_disable_frame_blending_bit))
					{
						next_frame_blend = real_frame_index - (real)frame_index;
					}

					texture0_bounds = this_sprite->bounds;
					texture1_bounds = next_sprite->bounds;
					registration_point.x = (1.0f - next_frame_blend) * this_sprite->registration_point.x + next_frame_blend * next_sprite->registration_point.x;
					registration_point.y = (1.0f - next_frame_blend) * this_sprite->registration_point.y + next_frame_blend * next_sprite->registration_point.y;
				}
			}
		}

		{
			unsigned long flags = 0;
			real inverse_bounds_u = 1.0f / (texture0_bounds.x1 - texture0_bounds.x0);
			real inverse_bounds_v = 1.0f / (texture0_bounds.y1 - texture0_bounds.y0);
			real inverse_next_bounds_u = 1.0f / (texture1_bounds.x1 - texture1_bounds.x0);
			real inverse_next_bounds_v = 1.0f / (texture1_bounds.y1 - texture1_bounds.y0);
			real x_scale = 1.0f;
			real y_scale = 1.0f;

			SET_BIT(flags, _particle_flip_u_bit, TEST_BIT(definition->m_flags, _particle_randomly_flip_u_bit) && TEST_BIT(particle->m_random_seed[0], 0));
			SET_BIT(flags, _particle_flip_v_bit, TEST_BIT(definition->m_flags, _particle_randomly_flip_v_bit) && TEST_BIT(particle->m_random_seed[1], 0));

			if (texture0_bounds.x1 - texture0_bounds.x0 > texture0_bounds.y1 - texture0_bounds.y0)
			{
				y_scale = (texture0_bounds.y1 - texture0_bounds.y0) * inverse_bounds_u;
			}
			else
			{
				x_scale = (texture0_bounds.x1 - texture0_bounds.x0) * inverse_bounds_v;
			}

			if (texture1_bounds.x1 - texture1_bounds.x0 > texture1_bounds.y1 - texture1_bounds.y0)
			{
				y_scale = (1.0f - next_frame_blend) * y_scale + (texture1_bounds.y1 - texture1_bounds.y0) * next_frame_blend * inverse_next_bounds_u;
			}
			else
			{
				x_scale = (1.0f - next_frame_blend) * x_scale + (texture1_bounds.x1 - texture1_bounds.x0) * next_frame_blend * inverse_next_bounds_v;
			}

			inverse_bounds_u = (1.0f - next_frame_blend) * inverse_bounds_u + next_frame_blend * inverse_next_bounds_u;
			inverse_bounds_v = (1.0f - next_frame_blend) * inverse_bounds_v + next_frame_blend * inverse_next_bounds_v;
			x_scale *= render_data->aspect_ratio;

			set_real_vector4d(&texcoord0_expand,
				TEST_BIT(flags, _particle_flip_u_bit) ? texture0_bounds.x1 : texture0_bounds.x0,
				TEST_BIT(flags, _particle_flip_v_bit) ? texture0_bounds.y1 : texture0_bounds.y0,
				TEST_BIT(flags, _particle_flip_u_bit) ? texture0_bounds.x0 - texture0_bounds.x1 : texture0_bounds.x1 - texture0_bounds.x0,
				TEST_BIT(flags, _particle_flip_v_bit) ? texture0_bounds.y0 - texture0_bounds.y1 : texture0_bounds.y1 - texture0_bounds.y0);
			set_real_vector4d(&texcoord1_expand,
				TEST_BIT(flags, _particle_flip_u_bit) ? texture1_bounds.x1 : texture1_bounds.x0,
				TEST_BIT(flags, _particle_flip_v_bit) ? texture1_bounds.y1 : texture1_bounds.y0,
				TEST_BIT(flags, _particle_flip_u_bit) ? texture1_bounds.x0 - texture1_bounds.x1 : texture1_bounds.x1 - texture1_bounds.x0,
				TEST_BIT(flags, _particle_flip_v_bit) ? texture1_bounds.y0 - texture1_bounds.y1 : texture1_bounds.y1 - texture1_bounds.y0);

			{
				/* The registration point and the edges of the sprite, from -1 to 1. */
				real local_x = registration_point.x * inverse_bounds_u * 2.0f - 1.0f;
				real local_y = registration_point.y * inverse_bounds_v * 2.0f - 1.0f;
				real x_min = (-1.0f - local_x) * x_scale;
				real x_max = (1.0f - local_x) * x_scale;
				real y_min = (-1.0f - local_y) * y_scale;
				real y_max = (1.0f - local_y) * y_scale;

				set_real_vector4d(&corner_expand, x_min, y_min, x_max - x_min, y_max - y_min);
			}
		}
	}

	if (TEST_BIT(definition->m_flags, _particle_source_bitmap_vertical_bit))
	{
		rotation += k_half_pi;
	}

	rasterizer_particle_group_add_directed(&position, &direction, definition->m_scale.evaluate(particle_states) * scale, rotation, particle_pixel,
		next_frame_blend, 0, &texcoord0_expand, &texcoord1_expand, &corner_expand);
}

tag_block *c_particle_definition::get_shader_parameters(void)
{
	return &m_shader_parameters;
}

tag_block const *c_particle_definition::get_shader_parameters(void) const
{
	return &m_shader_parameters;
}

s_shader_postprocess_definition_new const *c_particle_definition::get_postprocess_definition(void) const
{
	return TAG_BLOCK_GET_ELEMENT(&m_postprocess_definition, 0, s_shader_postprocess_definition_new const);
}
