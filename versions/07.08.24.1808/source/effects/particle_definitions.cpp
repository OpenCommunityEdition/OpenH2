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
#ifdef _XBOX
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#endif
#include "render/render.h"
#include "render/render_submit.h"
#include "render/shader_extern_info.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess_definitions.h"

#ifdef TAG_BUILD
#include "cseries/cseries_errors.h"
#include "effects/material_effect_definitions.h"
#endif

/* ---------- constants */

/* How one particle shows its sprite. */
enum
{
	_particle_flip_u_bit = 0,
	_particle_flip_v_bit
};

#define THIS_FILE "..\\effects\\particle_definitions.cpp"

/* ---------- types */

struct s_particle_render_context
{
	c_particle_definition const *definition;
	bitmap_group const *bitmap_group;
	bitmap_group_sequence const *bitmap_sequence;
	real aspect_ratio;
};

/* ---------- globals */

#ifdef _XBOX
static shader_extern_info g_particle_extern_info;
#endif

#ifdef TAG_BUILD

extern tag_reference_definition global_shader_template_reference;
extern tag_block_definition global_shader_parameter_block;
extern tag_block_definition shader_postprocess_definition_new_block;
extern tag_block_definition effect_locations_block;
extern tag_block_definition particle_system_definition_block_new;
extern tag_struct_definition particle_property_scalar_struct_new;
extern tag_struct_definition particle_property_color_struct_new;

GLOBAL_TAG_FLAGS(particle_flags, 15)
{
	"spins",
	"random u mirror",
	"random v mirror",
	"frame animation one shot",
	"select random sequence",
	"disable frame blending",
	"can animate backwards",
	"receive lightmap lighting",
	"tint from diffuse texture",
	"dies at rest",
	"dies on structure collision",
	"dies in media",
	"dies in air",
	"bitmap authored vertically",
	"has sweetener"
};

GLOBAL_TAG_ENUM(particle_billboard_style_enum, 5)
{
	"screen facing",
	"parallel to direction",
	"perpendicular to direction",
	"vertical",
	"horizontal"
};

static unsigned long particle_effect_group_tags[] = { EFFECT_DEFINITION_TAG, SOUND_DEFINITION_TAG, MATERIAL_EFFECTS_DEFINITION_TAG, NONE };
static tag_reference_definition particle_effect_reference = { 0, NONE, particle_effect_group_tags };

TAG_BLOCK_WITH_FIELDS_FULL(static, particle_block, "particle", particle_block_fields, 1, sizeof(c_particle_definition), 0, NULL, NULL, c_particle_definition::construct, NULL, NULL);
TAG_GROUP_WITH_BLOCK(particle, PARTICLE_DEFINITION_TAG, 1, FLAG(_tag_group_can_be_reloaded_bit), NONE, c_particle_definition::postprocess, particle_block);
static tag_field particle_block_fields[] =
{
	{ _field_long_flags, "flags", &particle_flags },
	{ _field_enum, "particle billboard style", &particle_billboard_style_enum },
	FIELD_PAD(2),
	{ _field_short_integer, "first sequence index" },
	{ _field_short_integer, "sequence count" },
	FIELD_EXPLANATION("Shader Parameters", ""),
	{ _field_custom, "shader", (void *)PARTICLE_DEFINITION_TAG, 'tmpl' },
	FIELD_CUSTOM('hide'),
	{ _field_tag_reference, "shader template", &global_shader_template_reference },
	{ _field_block, "shader parameters", &global_shader_parameter_block },
	FIELD_CUSTOM('edih'),
	FIELD_EXPLANATION("Color",
		"controls how the color of the particle changes as\n"
		"a function of its input"),
	{ _field_struct, "color", &particle_property_color_struct_new },
	FIELD_EXPLANATION("Alpha",
		"seperate from color, controls how the particle fades\n"
		"as a function of its input"),
	{ _field_struct, "alpha", &particle_property_scalar_struct_new },
	FIELD_EXPLANATION("Scale",
		"controls how the size of a particle changes as\n"
		"a function of its input"),
	{ _field_struct, "scale", &particle_property_scalar_struct_new },
	FIELD_EXPLANATION("Rotation", "controls how the particle rotates. 0= 0 degrees, .5= 180 degrees, 1.0= 360 degrees"),
	{ _field_struct, "rotation", &particle_property_scalar_struct_new },
	FIELD_EXPLANATION("Frame index",
		"provides finer grain control over how the animation\n"
		"happens.  a output of 0.25 means that when that input\n"
		"is fed in, the particle will be 25% of the way through\n"
		"its animation."),
	{ _field_struct, "frame index", &particle_property_scalar_struct_new },
	FIELD_EXPLANATION("Spawned Effects", "collision occurs when particle physics has collision, death spawned when particle dies"),
	{ _field_tag_reference, "collision effect#effect, material effect or sound spawned when this particle collides with something", &particle_effect_reference },
	{ _field_tag_reference, "death effect#effect, material effect or sound spawned when this particle dies", &particle_effect_reference },
	FIELD_EXPLANATION("Attached Particle Systems",
		"Locations:\n"
		"up - particles shoot straight up\n"
		"gravity - particles shoot straight down\n"
		"NONE - opposite of particle direction"),
	{ _field_block, "locations", &effect_locations_block },
	{ _field_block, "attached particle systems", &particle_system_definition_block_new },
	{ _field_block, "", &shader_postprocess_definition_new_block },
	FIELD_PAD(8),
	FIELD_PAD(16),
	FIELD_PAD(16),
	FIELD_TERMINATOR
};

#endif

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
	return (effect_location_definition const *)tag_block_get_address(&m_definition->m_locations);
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
	if (!render_particles_enabled)
	{
		return;
	}

	bool valid = true;

	if (m_postprocess_definition.count > 0)
	{
#ifdef _XBOX
		initialize_default_shader_extern_info(&g_particle_extern_info);
		g_particle_extern_info.context_interface = c_particle_system::shader_context_function;
		g_particle_extern_info.context = (long)system;
		rasterizer_shader_signal_new_extern_info(&g_particle_extern_info);
#endif

		if (rasterizer_particle_group_begin(m_billboard_type, 0, shader_index, layer_index, pass_index, global_identity4x3))
		{
			s_particle_render_context callback_data;
			c_particle_state_list particle_states;
			s_shader_postprocess_definition_new const *postprocess_definition = get_postprocess_definition();
			long bitmap_group_index = NONE;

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
						callback_data.bitmap_sequence = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 252, callback_data.bitmap_group)->sequences, callback_data.definition->m_first_sequence_index % callback_data.bitmap_group->sequences.count, bitmap_group_sequence);
					}

					if (callback_data.bitmap_group->bitmaps.count > 0)
					{
						bitmap_data const *bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 257, callback_data.bitmap_group)->bitmaps, 0, bitmap_data);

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
	real_argb_color local_color;
	unsigned long particle_pixel;
	real_rectangle2d texture0_bounds;
	real_rectangle2d texture1_bounds;
	real_point2d registration_point;
	real next_frame_blend = 0.0f;

	/* The corner of each frame in the bitmap and its size, then the same of the sprite around the position. */
	real_vector4d texcoord0_expand;
	real_vector4d texcoord1_expand;
	real_vector4d corner_expand;
	real rotation = 0.0f;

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
	local_color.red = PIN(local_color.red, 0.0f, 1.0f);
	local_color.green = PIN(local_color.green, 0.0f, 1.0f);
	local_color.blue = PIN(local_color.blue, 0.0f, 1.0f);
	local_color.alpha = PIN(local_color.alpha, 0.0f, 1.0f);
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
				render_data->bitmap_sequence = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 370, render_data->bitmap_group)->sequences, sequence_index, bitmap_group_sequence);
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
					bitmap_group_sprite const *this_sprite = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 386, render_data->bitmap_sequence)->sprites, frame_index % render_data->bitmap_sequence->sprites.count, bitmap_group_sprite);
					bitmap_group_sprite const *next_sprite = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 387, render_data->bitmap_sequence)->sprites, next_frame_index % render_data->bitmap_sequence->sprites.count, bitmap_group_sprite);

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

#ifdef TAG_BUILD

void c_particle_definition::construct(
	c_particle_definition *definition)
{
	c_particle_definition *particle_def = definition;

	tag_reference_set(&particle_def->m_shader_template, SHADER_TEMPLATE_DEFINITION_TAG, "shaders\\shader_templates\\transparent\\particle_additive");

	particle_property_set_default(&particle_def->m_color, c_function_definition::_function_type_constant, c_particle_state::_particle_age, c_particle_state::_particle_random_seed_1, 0.0f, 1.0f);
	particle_def->m_color.get_function().set_color_graph_type(c_function_definition::_function_color_graph_type_two_color);
	particle_def->m_color.get_function().set_color(0, 0xffffffff);
	particle_def->m_color.get_function().set_color(1, 0xffffffff);
	particle_def->m_color.get_function().set_color(2, 0xffffffff);
	particle_def->m_color.get_function().set_color(3, 0xffffffff);
	particle_property_set_default(&particle_def->m_alpha, c_function_definition::_function_type_constant, c_particle_state::_particle_age, c_particle_state::_particle_random_seed_1, 1.0f, 1.0f);
	particle_property_set_default(&particle_def->m_scale, c_function_definition::_function_type_constant, c_particle_state::_particle_age, c_particle_state::_particle_random_seed_1, 1.0f, 1.0f);
	particle_property_set_default(&particle_def->m_rotation, c_function_definition::_function_type_identity, c_particle_state::_particle_rotation, c_particle_state::_particle_random_seed_1, 0.0f, 1.0f);
	particle_property_set_default(&particle_def->m_frame_index, c_function_definition::_function_type_identity, c_particle_state::_particle_age, c_particle_state::_particle_random_seed_1, 0.0f, 1.0f);
}

bool c_particle_definition::postprocess(
	long tag_index,
	bool for_editing)
{
	if (!for_editing)
	{
		bool success = true;
		c_particle_definition *particle_def = (c_particle_definition *)tag_get(PARTICLE_DEFINITION_TAG, tag_index);

		match_assert(THIS_FILE, 554, particle_def);

		if (particle_def->m_shader_template.index != NONE)
		{
			success = shader_postprocess(tag_index, particle_def->get_shader_parameters(), particle_def->m_shader_template.index, 0, &particle_def->m_postprocess_definition);
		}
		else
		{
			success = false;
			error(_error_silent, "###ERROR particle '%s' does not have a shader template", tag_get_name(tag_index));
		}

		if (success)
		{
			/* a particle that is never visible was not meant */
			if (realcmp(particle_def->m_alpha.get_function().get_clamp_range_min(), 0.0f) && realcmp(particle_def->m_alpha.get_function().get_clamp_range_max(), 0.0f))
			{
				particle_def->m_alpha.get_function().set_function_type(c_function_definition::_function_type_constant);
				particle_def->m_alpha.get_function().set_ranged(false);
				particle_def->m_alpha.get_function().set_clamp_range_min(1.0f);
				particle_def->m_alpha.get_function().set_clamp_range_max(1.0f);
			}

			particle_def->m_alpha.postprocess(true);
			particle_def->m_color.postprocess(false);
			particle_def->m_frame_index.postprocess(true);
			particle_def->m_rotation.postprocess(true);
			particle_def->m_scale.postprocess(true);
			particle_def->m_used_particle_states = 0;
			particle_def->m_unknown_flags = 0;
			particle_def->m_used_particle_states |= particle_def->m_alpha.get_used_particle_states();
			particle_def->m_used_particle_states |= particle_def->m_color.get_used_particle_states();
			particle_def->m_used_particle_states |= particle_def->m_frame_index.get_used_particle_states();
			particle_def->m_used_particle_states |= particle_def->m_rotation.get_used_particle_states();
			particle_def->m_used_particle_states |= particle_def->m_scale.get_used_particle_states();
			particle_def->calculate_runtime_sprite();
		}
		else
		{
			particle_def->m_used_particle_states = 0;
			particle_def->m_unknown_flags = 0;
		}

		return success && particle_def->m_postprocess_definition.count > 0;
	}
	else
	{
		return true;
	}
}

/* one vertex shader for each billboard style */
long c_particle_definition::get_vertex_shader_index(void) const
{
	switch (m_billboard_type)
	{
	case 0:
		return 7;
	case 1:
		return 8;
	case 2:
		return 9;
	case 3:
		return 10;
	case 4:
		return 11;
	default:
		return 7;
	}
}

/* When every particle shows the same sprite, its corners are calculated only once. */
void c_particle_definition::calculate_runtime_sprite(void)
{
	bool select_random_sequence = TEST_BIT(m_flags, _particle_select_random_sequence_bit);
	bool animated = !m_frame_index.get_function().is_constant() && m_frame_index.get_output_modifier_type() == c_particle_property::_output_modifier_none;
	s_shader_postprocess_definition_new const *postprocess_definition = get_postprocess_definition();
	long bitmap_group_index = postprocess_definition->get_bitmap_property(_shader_bitmap_property_diffuse_map)->bitmap_index;

	if (bitmap_group_index != NONE)
	{
		bitmap_group_index = postprocess_definition->get_bitmap(bitmap_group_index)->bitmap_group_index;

		if (bitmap_group_index != NONE)
		{
			bitmap_group *bitmap_group = (struct bitmap_group *)tag_get(BITMAP_GROUP_TAG, bitmap_group_index);

			match_assert(THIS_FILE, 629, bitmap_group);

			if (bitmap_group->sequences.count > 0)
			{
				long sequence_index = m_first_sequence_index % bitmap_group->sequences.count;
				bitmap_group_sequence const *sequence = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 634, bitmap_group)->sequences, sequence_index, bitmap_group_sequence);

				animated = animated && sequence->sprites.count > 1;
				select_random_sequence = select_random_sequence && bitmap_group->sequences.count > 1;
			}
			else
			{
				animated = false;
				select_random_sequence = false;
			}
		}
		else
		{
			animated = false;
			select_random_sequence = false;
		}
	}
	else
	{
		animated = false;
		select_random_sequence = false;
	}

	if (!animated && !select_random_sequence)
	{
		real frame = m_frame_index.get_function().evaluate_and_map_to_output_range(0.0f, 0.0f);
		real aspect_ratio = 1.0f;
		real_point2d registration_point;

		m_frame_index.get_function().dispose();
		SET_BIT(m_flags, _particle_runtime_single_sprite_bit, true);
		set_real_rectangle2d(&m_sprite_bounds, 0.0f, 1.0f, 0.0f, 1.0f);
		set_real_point2d(&registration_point, 0.5f, 0.5f);

		if (bitmap_group_index != NONE)
		{
			bitmap_group const *group = (bitmap_group const *)tag_get(BITMAP_GROUP_TAG, bitmap_group_index);

			if (group->bitmaps.count > 0)
			{
				bitmap_data const *bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 677, group)->bitmaps, 0, bitmap_data);

				if (bitmap->width != bitmap->height)
				{
					aspect_ratio = (real)bitmap->width / (real)bitmap->height;
				}
			}

			if (group->sequences.count > 0)
			{
				long sequence_index = m_first_sequence_index % group->sequences.count;
				bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 688, group)->sequences, sequence_index, bitmap_group_sequence);
				long sprite_count = sequence->sprites.count;

				if (TEST_BIT(m_flags, _particle_frame_animation_one_shot_bit))
				{
					sprite_count--;
				}

				if (sprite_count > 0)
				{
					real real_frame_index = sprite_count * frame;
					long frame_index = real_to_long_floor(real_frame_index);
					bitmap_group_sprite const *sprite = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 699, sequence)->sprites, frame_index % sequence->sprites.count, bitmap_group_sprite);

					m_sprite_bounds = sprite->bounds;
					registration_point = sprite->registration_point;
				}
			}
		}

		{
			real inverse_width = 1.0f / (m_sprite_bounds.x1 - m_sprite_bounds.x0);
			real inverse_height = 1.0f / (m_sprite_bounds.y1 - m_sprite_bounds.y0);
			real x_scale = 1.0f;
			real y_scale = 1.0f;

			if (m_sprite_bounds.x1 - m_sprite_bounds.x0 > m_sprite_bounds.y1 - m_sprite_bounds.y0)
			{
				y_scale = (m_sprite_bounds.y1 - m_sprite_bounds.y0) * inverse_width;
			}
			else
			{
				x_scale = (m_sprite_bounds.x1 - m_sprite_bounds.x0) * inverse_height;
			}

			x_scale *= aspect_ratio;

			{
				real local_x = registration_point.x * inverse_width * 2.0f - 1.0f;
				real local_y = registration_point.y * inverse_height * 2.0f - 1.0f;
				real x_min = (-1.0f - local_x) * x_scale;
				real x_max = (1.0f - local_x) * x_scale;
				real y_min = (-1.0f - local_y) * y_scale;
				real y_max = (1.0f - local_y) * y_scale;

				set_real_vector4d(&m_sprite_corner, x_min, y_min, x_max - x_min, y_max - y_min);
			}
		}
	}
	else
	{
		SET_BIT(m_flags, _particle_runtime_single_sprite_bit, false);
		set_real_rectangle2d(&m_sprite_bounds, 0.0f, 1.0f, 0.0f, 1.0f);
		set_real_vector4d(&m_sprite_corner, -0.5f, -0.5f, 0.5f, 0.5f);
	}
}

void c_particle_definition::set_shader_template(
	char const *name)
{
	tag_reference_set(&m_shader_template, SHADER_TEMPLATE_DEFINITION_TAG, name);
}

#endif
