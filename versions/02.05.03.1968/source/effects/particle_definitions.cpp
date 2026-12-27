/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cseries/cseries_errors.h"
#include "effects/effect_definitions.h"
#include "effects/material_effect_definitions.h"
#include "effects/old_particle_definitions.h"
#include "effects/particle.h"
#include "effects/particle_definitions.h"
#include "effects/particle_event_definitions.h"
#include "effects/particle_system.h"
#include "effects/particle_variable_definitions.h"
#include "math/color_math.h"
#include "game/game_time.h"
#include "math/periodic_functions.h"
#include "math/real_math.h"
#include "objects/object_definitions.h"
#include "physics/point_physics.h"
#include "rasterizer/xbox/rasterizer_xbox_particles.h"
#include "render/render_sprite.h"
#include "render/render_submit.h"
#include "shaders/old_shader_definitions.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess.h"
#include "shaders/shader_postprocess_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\effects\\particle_definitions.cpp"

#ifdef TAG_BUILD
#define MAXIMUM_OLD_PARTICLE_FRAMES_PER_SECOND 90.0f
#endif

#ifdef TAG_BUILD
/* ---------- prototypes */

static bool old_particle_postprocess(long tag_index, bool for_editing);

/* ---------- globals */

static real const k_seconds_per_tick = 1.0f / TICKS_PER_SECOND;

TAG_FLAGS(particle_old_flags, NUMBER_OF_PARTICLE_DEFINITION_FLAGS)
{
	"can animate backwards",
	"animation stops at rest",
	"animation starts on random frame",
	"animate once per frame",
	"dies at rest",
	"dies on contact with structure",
	"tint from diffuse texture",
	"dies on contact with water",
	"dies on contact with air",
	"self-illuminated#don't cast world-lights onto this particle",
	"random horizontal mirroring",
	"random vertical mirroring"
};

static unsigned long particle_old_effect_group_tags[] =
{
	SOUND_DEFINITION_TAG,
	EFFECT_DEFINITION_TAG,
	NONE
};

static tag_reference_definition particle_old_effect_reference = { 0, NONE, particle_old_effect_group_tags };

TAG_GROUP(particle_old, OLD_PARTICLE_DEFINITION_TAG, 2, sizeof(old_particle_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, old_particle_postprocess)
{
	{ _field_long_flags, "flags", &particle_old_flags },
	{ _field_tag_reference, "bitmap", &global_bitmap_reference },
	{ _field_tag_reference, "physics", &global_point_physics_reference },
	{ _field_tag_reference, "marty traded his kids for this", &global_material_effects_reference },
	FIELD_PAD(4),
	{ _field_real_bounds, "lifespan:seconds" },
	{ _field_real, "fade in time" },
	{ _field_real, "fade out time" },
	{ _field_tag_reference, "collision effect", &particle_old_effect_reference },
	{ _field_tag_reference, "death effect", &particle_old_effect_reference },
	{ _field_real, "minimum size:pixels#in the distance, don't get any smaller than this size on the screen" },
	FIELD_PAD(8),
	{ _field_real_bounds, "radius animation#when created, the radius is multiplied by the first number. at the end of the lifetime, the radius is multiplied by the second number." },
	FIELD_PAD(4),
	{ _field_real_bounds, "animation rate:frames per second#rate at which the particle animates" },
	{ _field_real, "contact deterioration#the decrease in the frame rate caused by a collision" },
	{ _field_real, "fade start size:pixels#begin fading the particle out when it's smaller than this size on the screen" },
	{ _field_real, "fade end size:pixels#kill the particle when it's smaller than this size on the screen" },
	FIELD_PAD(4),
	{ _field_short_integer, "first sequence index#the index of the first sequence in the bitmap group used by this particle" },
	{ _field_short_integer, "initial sequence count" },
	{ _field_short_integer, "looping sequence count" },
	{ _field_short_integer, "final sequence count" },
	FIELD_PAD(12),
	{ _field_enum, "orientation", &global_sprite_render_orientations_enum },
	FIELD_PAD(2),
	SHADER_EFFECT_FIELDS,
	FIELD_TERMINATOR
};

TAG_FLAGS(particle_flags, k_particle_flag_count)
{
	"spins",
	"random u mirror",
	"random v mirror",
	"frame animation one shot",
	"select random sequence"
};

TAG_ENUM(particle_billboard_style_enum, NUMBER_OF_RASTERIZER_PARTICLE_BILLBOARD_TYPES)
{
	"screen facing",
	"parallel to direction",
	"perpendicular to direction"
};

TAG_GROUP(particle, PARTICLE_DEFINITION_TAG, 1, sizeof(c_particle_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, c_particle_definition::postprocess)
{
	{ _field_long_flags, "flags", &particle_flags },
	FIELD_PAD(32),
	{ _field_enum, "particle billboard style", &particle_billboard_style_enum },
	FIELD_PAD(2),
	FIELD_PAD(32),
	FIELD_EXPLANATION("Shader Parameters", "bernie's goodness"),
	{ _field_tag_reference, "shader template", &global_shader_template_reference },
	{ _field_block, "shader parameters", &global_shader_parameter_block },
	FIELD_PAD(32),
	FIELD_EXPLANATION("Animation Parameters",
		"Particles animate as follows:\n"
		" * the initial sequence plays\n"
		" * then the loop sequence plays (loop count) times\n"
		" * then the final sequence plays.\n"
		"\n"
		"the secondary parameters are optional for complex particles"),
	{ _field_short_integer, "initial sequence index" },
	{ _field_short_integer, "loop sequence index" },
	{ _field_short_integer, "loop count" },
	{ _field_short_integer, "final sequence index" },
	{ _field_short_integer, "secondary initial sequence index" },
	{ _field_short_integer, "secondary loop sequence index" },
	{ _field_short_integer, "secondary loop count" },
	{ _field_short_integer, "secondary final sequence index" },
	FIELD_PAD(20),
	{ _field_block, "variables", &particle_variable_block },
	FIELD_EXPLANATION("Lifetime", "controls how long the particle is going to live"),
	{ _field_struct, "lifetime", &particle_property_scalar_struct },
	FIELD_EXPLANATION("Frame index",
		"provides finer grain control over how the animation\n"
		"happens.  a output of 0.25 means that when that input\n"
		"is fed in, the particle will be 25% of the way through\n"
		"its animation."),
	{ _field_struct, "frame index", &particle_property_scalar_struct },
	FIELD_EXPLANATION("Rotation", "controls how the particle rotates"),
	{ _field_struct, "rotation", &particle_property_scalar_struct },
	FIELD_EXPLANATION("Scale", "controls how the size of a particle changes as\na function of its input"),
	{ _field_struct, "scale", &particle_property_scalar_struct },
	FIELD_EXPLANATION("Color", "controls how the color of the particle changes as\na function of its input"),
	{ _field_struct, "color", &particle_property_color_struct },
	FIELD_EXPLANATION("Alpha", "seperate from color, controls how the particle fades\nas a function of its input"),
	{ _field_struct, "alpha", &particle_property_scalar_struct },
	FIELD_PAD(128),
	{ _field_block, "events", &particle_event_block },
	{ _field_block, "particle systems", &particle_system_definition_block },
	{ _field_block, "postprocess lighting", &global_shader_postprocess_global_lighting_block },
	{ _field_block, "postprocess lighting lookup", &global_shader_postprocess_global_lighting_lookup_block },
	FIELD_TERMINATOR
};
#endif

/* ---------- public code */

void c_particle_definition::update_variables(c_particle_system const *system, c_particle const *particle, real *variables) const
{
	match_vassert(THIS_FILE, 36, variables != NULL, "c_particle_definition::update_variables() - invalid array passed in");
	match_vassert(THIS_FILE, 37, system != NULL, "c_particle_definition::update_variables() - NULL system passed in");
	match_vassert(THIS_FILE, 38, particle != NULL, "c_particle_definition::update_variables() - NULL particle passed in");

	if (m_variables.count > 0)
	{
		c_particle_variable_definition const *variable = TAG_BLOCK_GET_ELEMENT(&m_variables, 0, c_particle_variable_definition const);

		for (long variable_index = 0; variable_index < m_variables.count; variable_index++)
		{
			variables[variable_index] = variable->calculate(system, particle, variables, m_variables.count);
			variable++;
		}
	}
	else
	{
		variables[0] = particle->m_age;
	}
}

void c_particle_definition::render_particles(c_particle_system const *system, c_particle *particles, long shader_index, long layer_index, long pass_index, unsigned short first_particle_index, unsigned short particle_count, unsigned short max_particle_count) const
{
	long bitmap_index = NONE;
	real_matrix4x3 const *matrix = global_identity4x3;
	bitmap_group const *bitmap = NULL;
	bitmap_group_sequence const *sequence = NULL;
	byte center_x = 0;
	byte center_y = 0;

	render_submit_profile_increment(_render_submit_profile_type_visible, _render_submit_geometry_type_particles, _render_submit_attribute_count);
	render_submit_profile_increment(_render_submit_profile_type_visible, _render_submit_geometry_type_particles, _render_submit_attribute_primitives);
	render_submit_profile_increment(_render_submit_profile_type_visible, _render_submit_geometry_type_particles, _render_submit_attribute_calls);

	rasterizer_particle_group_begin(m_billboard_type, particle_count, shader_index, layer_index, pass_index, matrix);

	if (m_shader_parameters.count)
	{
		for (long parameter_index = 0; parameter_index < m_shader_parameters.count; parameter_index++)
		{
			s_shader_parameter const *parameter = TAG_BLOCK_GET_ELEMENT(&m_shader_parameters, parameter_index, s_shader_parameter const);

			if (parameter->bitmap.index != NONE)
			{
				bitmap_index = parameter->bitmap.index;
				break;
			}
		}
	}

	if (bitmap_index != NONE)
	{
		bitmap = bitmap_group_get(bitmap_index);

		if (bitmap->sequences.count > 0)
		{
			sequence = TAG_BLOCK_GET_ELEMENT(&bitmap->sequences, m_first_sequence_index % bitmap->sequences.count, bitmap_group_sequence const);

			if (sequence->sprites.count > 0)
			{
				bitmap_group_sprite const *sprite = TAG_BLOCK_GET_ELEMENT(&sequence->sprites, 0, bitmap_group_sprite const);
				real width = sprite->bounds.x1 - sprite->bounds.x0;
				real height = sprite->bounds.y1 - sprite->bounds.y0;
				real pad;

				if (width > height)
				{
					pad = 128.0f - height / width * 128.0f;
					center_y = (byte)real_to_long_round(pad);
				}
				else if (height > width)
				{
					pad = 128.0f - width / height * 128.0f;
					center_x = (byte)real_to_long_round(pad);
				}
			}
		}
	}

	while (particle_count > 0)
	{
		real_argb_color render_color = *global_real_argb_green;
		real next_frame_blend;
		unsigned long color;
		real_rectangle2d next_bounds;
		real_rectangle2d bounds;
		real variables[k_max_variables];
		unsigned long frame_seed2;
		unsigned long frame_seed1;
		unsigned long flip;
		c_particle const *particle;

		render_color.alpha = 0.5f;

		if (first_particle_index == max_particle_count)
		{
			first_particle_index = 0;
		}

		particle = &particles[first_particle_index];

		if (particle->m_age < 1.0f)
		{
			frame_seed1 = *(unsigned long const *)&particle->m_random_seeds[0];
			frame_seed2 = *(unsigned long const *)&particle->m_random_seeds[1];

			update_variables(system, particle, variables);
			color = m_color.evaluate_color(variables);
			color = (color & 0xFFFFFF) | (((unsigned long)(m_alpha.evaluate(variables) * 255.0f) & 0xFF) << 24);
			set_real_rectangle2d(&bounds, 0.0f, 1.0f, 0.0f, 1.0f);
			set_real_rectangle2d(&next_bounds, 0.0f, 1.0f, 0.0f, 1.0f);

			if (bitmap)
			{
				if (TEST_FLAG(m_flags, _particle_select_random_sequence_bit))
				{
					sequence = TAG_BLOCK_GET_ELEMENT(&bitmap->sequences, frame_seed1 % bitmap->sequences.count, bitmap_group_sequence const);
				}

				if (sequence)
				{
					long sprite_count = sequence->sprites.count;

					if (TEST_FLAG(m_flags, _particle_frame_animation_one_shot_bit))
					{
						sprite_count--;
					}

					if (sequence->sprites.count > 0)
					{
						real real_frame_index = sprite_count * m_frame_index.evaluate(variables);
						long frame_index = (long)floor(real_frame_index);
						long next_frame_index = frame_index + 1;
						bitmap_group_sprite const *this_sprite = TAG_BLOCK_GET_ELEMENT(&sequence->sprites, frame_index % sequence->sprites.count, bitmap_group_sprite const);
						bitmap_group_sprite const *next_sprite = TAG_BLOCK_GET_ELEMENT(&sequence->sprites, next_frame_index % sequence->sprites.count, bitmap_group_sprite const);

						next_frame_blend = real_frame_index - frame_index;
						bounds = this_sprite->bounds;
						next_bounds = next_sprite->bounds;
					}
				}
			}

			flip = 0;
			SET_FLAG(flip, _rasterizer_particle_mirror_x_bit, TEST_FLAG(m_flags, _particle_randomly_flip_u_bit) && TEST_FLAG(frame_seed1, 0));
			SET_FLAG(flip, _rasterizer_particle_mirror_y_bit, TEST_FLAG(m_flags, _particle_randomly_flip_v_bit) && TEST_FLAG(frame_seed2, 0));

			real_point3d current_position = particle->m_position;
			real_vector3d velocity = particle->m_velocity;

			if (system->get_coordinate_system() != c_particle_system_definition::_coordinate_system_world)
			{
				matrix4x3_transform_point(system->get_world_orientation(), &current_position, &current_position);
				matrix4x3_transform_vector(system->get_world_orientation(), &velocity, &velocity);
			}

			rasterizer_particle_group_add_directed(&current_position, &velocity, m_radius.evaluate(variables), m_rotation.evaluate(variables), color, next_frame_blend, flip, &bounds, &next_bounds, center_x, center_y);
			render_submit_profile_add(_render_submit_profile_type_visible, _render_submit_geometry_type_particles, _render_submit_attribute_indices, 4);
		}

		first_particle_index++;
		particle_count--;
	}

	rasterizer_particle_group_end();
}

real c_particle_definition::calc_lifespan(real const *variables) const
{
	match_vassert(THIS_FILE, 245, variables != NULL, "c_particle_definition::calc_lifespan() - invalid array passed in");

	return m_lifespan.evaluate(variables) * 30.0f;
}

void c_particle_definition::fire_event(c_particle_system *system, c_particle *particle, unsigned short event_index, c_particle_event_information const *information) const
{
	if (event_index < m_events.count)
	{
		c_particle_event_definition const *event = TAG_BLOCK_GET_ELEMENT(&m_events, event_index, c_particle_event_definition const);

		event->run(system, particle, information);
	}
}

tag_block *c_particle_definition::get_shader_parameters(void)
{
	return &m_shader_parameters;
}

tag_block const *c_particle_definition::get_shader_parameters(void) const
{
	return &m_shader_parameters;
}

tag_block *c_particle_definition::get_runtime_postprocess_layers(long index)
{
	s_shader_postprocess_global_lighting_model *postprocess = TAG_BLOCK_GET_ELEMENT(&m_runtime_postprocess, index, s_shader_postprocess_global_lighting_model);

	return &postprocess->layers;
}

tag_block const *c_particle_definition::get_runtime_postprocess_layers(long index) const
{
	s_shader_postprocess_global_lighting_model const *postprocess = TAG_BLOCK_GET_ELEMENT(&m_runtime_postprocess, index, s_shader_postprocess_global_lighting_model const);

	return &postprocess->layers;
}

long c_particle_definition::get_shader_template_index(void) const
{
	return m_shader_template.index;
}

long c_particle_definition::get_global_lighting_model_index(long index) const
{
	return *TAG_BLOCK_GET_ELEMENT(&m_runtime_global_lighting_models, index, long const);
}

#ifdef TAG_BUILD
static bool old_particle_postprocess(long tag_index, bool for_editing)
{
	old_particle_definition *definition = old_particle_definition_get(tag_index);

	if (!for_editing)
	{
		short maximum_final_frame_count = 0;
		short maximum_sprite_extent = 0;
		bitmap_group const *group = bitmap_group_get(definition->bitmap.index);
		real seconds_per_frame = TEST_FLAG(definition->flags, _particle_animates_at_frame_time_bit) ? k_seconds_per_tick : definition->frames_per_second_upper_bound;
		real final_duration;
		short sequence_offset;

		for (sequence_offset = 0; sequence_offset < definition->final_sequence_count; sequence_offset++)
		{
			short sequence_index = definition->first_sequence_index + definition->initial_sequence_count + definition->looping_sequence_count + sequence_offset;

			if (sequence_index >= 0 && sequence_index < group->sequences.count)
			{
				bitmap_group_sequence const *sequence = TAG_BLOCK_GET_ELEMENT(&group->sequences, sequence_index, bitmap_group_sequence);

				maximum_final_frame_count = (short)MAX(maximum_final_frame_count, sequence->sprites.count);
			}
		}

		for (sequence_offset = 0; sequence_offset < definition->initial_sequence_count + definition->looping_sequence_count + definition->final_sequence_count; sequence_offset++)
		{
			short sequence_index = definition->first_sequence_index + sequence_offset;

			if (sequence_index >= 0 && sequence_index < group->sequences.count)
			{
				bitmap_group_sequence const *sequence = TAG_BLOCK_GET_ELEMENT(&group->sequences, sequence_index, bitmap_group_sequence);

				for (short sprite_index = 0; sprite_index < sequence->sprites.count; sprite_index++)
				{
					bitmap_group_sprite const *sprite = TAG_BLOCK_GET_ELEMENT(&sequence->sprites, sprite_index, bitmap_group_sprite);
					bitmap_data const *bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, sprite->bitmap_index, bitmap_data);
					real width = (sprite->bounds.x1 - sprite->bounds.x0) * bitmap->width;
					real height = (sprite->bounds.y1 - sprite->bounds.y0) * bitmap->height;

					maximum_sprite_extent = (short)MAX(maximum_sprite_extent, MAX(width, height));
				}
			}
		}

		if (definition->initial_radius_modifier <= 0.0f)
		{
			definition->initial_radius_modifier = 1.0f;
		}

		if (definition->final_radius_modifier <= 0.0f)
		{
			definition->final_radius_modifier = 1.0f;
		}

		definition->frames_per_second_lower_bound = PIN(definition->frames_per_second_lower_bound, 0.0f, MAXIMUM_OLD_PARTICLE_FRAMES_PER_SECOND);
		definition->frames_per_second_upper_bound = PIN(definition->frames_per_second_upper_bound, definition->frames_per_second_lower_bound, MAXIMUM_OLD_PARTICLE_FRAMES_PER_SECOND);
		definition->frames_per_second_contact_deterioration = MAX(0.0f, definition->frames_per_second_contact_deterioration);

		final_duration = maximum_final_frame_count * seconds_per_frame;
		definition->life_span_lower_bound -= final_duration;
		definition->life_span_upper_bound -= final_duration;
		definition->runtime_oo_width = maximum_sprite_extent ? 1.0f / maximum_sprite_extent : 1.0f;

		if (definition->lod_cutoff <= 0.0f || definition->lod_falloff <= 0.0f)
		{
			definition->lod_falloff = 5.0f;
			definition->lod_cutoff = 4.0f;
		}

		definition->shader.shader.type = _shader_type_effect;
	}

	return true;
}

bool c_particle_definition::postprocess(long tag_index, bool for_editing)
{
	if (!for_editing)
	{
		bool success;
		c_particle_definition *particle_def = get_modifiable(tag_index);

		if (particle_def->m_shader_template.index != NONE)
		{
			success = shader_postprocess_build(
				&particle_def->m_shader_parameters,
				(s_shader_template_definition const *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, particle_def->m_shader_template.index),
				&particle_def->m_runtime_postprocess,
				&particle_def->m_runtime_global_lighting_models);
		}
		else
		{
			success = false;
			error(_error_silent, "###ERROR particle '%s' does not have a shader template", tag_get_name(tag_index));
		}

		return success;
	}

	return true;
}
#endif
