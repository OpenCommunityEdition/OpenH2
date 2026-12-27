/* ---------- headers */

#include "camera/director.h"
#include "cseries/cseries.h"
#include "cseries/profile.h"
#include "effects/old_particle_definitions.h"
#include "effects/particles.h"
#include "game/players.h"
#include "interface/first_person_weapons.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "render/render_sprite.h"
#include "render/render_visibility.h"
#include "scenario/scenario.h"
#include "units/unit_definitions.h"
#include "units/units.h"

#ifdef _XBOX
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include <xtl.h>
#endif // _XBOX

#include <stdlib.h>

/* ---------- constants */

enum
{
	MAXIMUM_PARTICLE_SPRITE_GROUPS = 512
};

/* ---------- types */

struct rendered_particle_datum
{
	short particle_index;
	short definition_index;
	short cluster_index;
	bool attached_to_first_person_weapon;
};

/* ---------- prototypes */

static int __cdecl compare_rendered_particles(void const *a, void const *b);
static bool user_is_first_person(long user_index);

/* ---------- public code */

void render_particles(void)
{
	static profile_section profile_section_render_particles = { "render_particles", NONE, true };

	rendered_particle_datum rendered_particles[MAXIMUM_PARTICLES_PER_MAP];
	short rendered_particles_count;

	profile_attribute_enter_private(_profile_system_render, _profile_render_subsystem_old_particles);

	rendered_particles_count = 0;

	profile_enter(profile_section_render_particles);

	if (render_particles_enabled)
	{
		long user_index;
		long particle_index;

		if (render.user_index != NONE && user_is_first_person(render.user_index))
		{
			user_index = render.user_index;
		}
		else
		{
			user_index = MAXIMUM_PLAYER_WINDOWS;
		}

		for (particle_index = data_next_index(old_particle_data, NONE); particle_index != NONE; particle_index = data_next_index(old_particle_data, particle_index))
		{
			old_particle_datum *particle = old_particle_get(particle_index);
			bool local_particle = particle->user_index == user_index;

			if (render_location_visible(&particle->location) &&
				(!TEST_FLAG(particle->flags, _particle_dont_draw_first_person_bit) || !local_particle) &&
				(!TEST_FLAG(particle->flags, _particle_dont_draw_third_person_bit) || local_particle))
			{
				rendered_particle_datum *rendered_particle = &rendered_particles[rendered_particles_count++];

				rendered_particle->particle_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(particle_index);
				rendered_particle->definition_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(particle->definition_index);
				rendered_particle->cluster_index = particle->location.cluster_index;
				rendered_particle->attached_to_first_person_weapon = local_particle && TEST_FLAG(particle->flags, _particle_dont_draw_third_person_bit);
			}
		}
	}

	if (rendered_particles_count > 0)
	{
		short sprite_groups[MAXIMUM_PARTICLE_SPRITE_GROUPS];
		short sprite_group_count = 0;

#ifdef _XBOX
		rasterizer_submit_renderstate(D3DRS_STIPPLEENABLE, FALSE);
#endif // _XBOX

		qsort(rendered_particles, rendered_particles_count, sizeof(rendered_particle_datum), compare_rendered_particles);

		{
			rendered_particle_datum *rendered_particle = rendered_particles;
			short definition_index = NONE;
			short cluster_index = NONE;
			bool attached_to_first_person_weapon = false;
			short *current_sprite_group;

			while (rendered_particles_count-- > 0)
			{
				if (rendered_particle->definition_index != definition_index ||
					rendered_particle->cluster_index != cluster_index ||
					rendered_particle->attached_to_first_person_weapon != attached_to_first_person_weapon)
				{
					if (sprite_group_count < MAXIMUM_PARTICLE_SPRITE_GROUPS)
					{
						current_sprite_group = &sprite_groups[sprite_group_count++];
						*current_sprite_group = 1;
						definition_index = rendered_particle->definition_index;
						cluster_index = rendered_particle->cluster_index;
						attached_to_first_person_weapon = rendered_particle->attached_to_first_person_weapon;
					}
					else
					{
						break;
					}
				}
				else
				{
					(*current_sprite_group)++;
				}

				rendered_particle++;
			}
		}

		{
			rendered_particle_datum *first_rendered_particle = rendered_particles;
			short sprite_group_index;

			for (sprite_group_index = 0; sprite_group_index < sprite_group_count; sprite_group_index++)
			{
				old_particle_definition *definition = old_particle_definition_get(first_rendered_particle->definition_index);
				build_sprite_data data;
				bool done = false;

				build_sprites_submission_begin(&data);

				while (!done)
				{
					rendered_particle_datum *current_particle = first_rendered_particle;
					short sprite_count = sprite_groups[sprite_group_index];

					build_sprites_begin(&data, sprite_count, definition->bitmap.index, &definition->shader, current_particle->attached_to_first_person_weapon ? FLAG(_build_sprites_screen_space_bit) : 0);

					while (sprite_count-- > 0)
					{
						old_particle_datum *particle = old_particle_get(current_particle->particle_index);
						real radius = particle_get_radius(current_particle->particle_index);
						real_point3d world_position;
						real_vector3d world_direction;
						real pixels;

						if (particle->object_index != NONE)
						{
							real_matrix4x3 const *node_matrix;

							if (TEST_FLAG(particle->flags, _particle_attached_to_local_player_bit))
							{
								node_matrix = first_person_weapon_get_node_matrix(render.user_index, particle->node_index);
							}
							else if (object_try_and_get_and_verify_type(particle->object_index, NONE))
							{
								node_matrix = object_get_node_matrix(particle->object_index, particle->node_index);
							}
							else
							{
								particle_delete(current_particle->particle_index);
								current_particle++;
								continue;
							}

							matrix4x3_transform_point(node_matrix, &particle->position, &world_position);
							matrix4x3_transform_normal(node_matrix, &particle->direction, &world_direction);
						}
						else
						{
							world_position = particle->position;
							world_direction = particle->direction;
							particle->object_index = NONE;
						}

						pixels = render_projection_sphere_diameter_in_pixels(&render.projection, &world_position, radius);

						if (pixels > definition->lod_cutoff)
						{
							real scale = (2.0f * radius) * definition->runtime_oo_width;
							real fade = 1.0f;
							real time_until_death = particle->life_span - particle->life_time;
							unsigned long flags = 0;

							if (pixels < definition->minimum_pixels)
							{
								scale *= definition->minimum_pixels / pixels;
							}

							if (definition->fade_in_time > 0.0f && particle->life_time < definition->fade_in_time)
							{
								fade *= particle->life_time / definition->fade_in_time;
							}

							if (definition->fade_out_time > 0.0f && time_until_death < definition->fade_out_time)
							{
								fade *= time_until_death / definition->fade_out_time;
							}

							SET_FLAG(flags, _build_sprite_u_mirror_bit, TEST_FLAG(particle->flags, _particle_u_mirror_bit));
							SET_FLAG(flags, _build_sprite_v_mirror_bit, TEST_FLAG(particle->flags, _particle_v_mirror_bit));

							build_sprite(&data, definition->sprite_orientation, particle->sequence_index, particle->frame_index, &world_position, &world_direction, particle->rotation, scale, &particle->color, fade, flags);

							particle->last_rendered_frame_index = render_globals.frame_index;
						}

						current_particle++;
					}

					build_sprites_end(&data);
					done = build_sprites_submission_get_done(&data);
				}

				first_rendered_particle += sprite_groups[sprite_group_index];
			}
		}
	}

	profile_exit(profile_section_render_particles);
	profile_attribute_exit_private(_profile_system_render, _profile_render_subsystem_old_particles);
}

/* ---------- private code */

static int __cdecl compare_rendered_particles(void const *a, void const *b)
{
	rendered_particle_datum const *particle0 = (rendered_particle_datum const *)a;
	rendered_particle_datum const *particle1 = (rendered_particle_datum const *)b;
	int result = particle0->definition_index - particle1->definition_index;

	if (result == 0)
	{
		result = particle0->cluster_index - particle1->cluster_index;

		if (result == 0)
		{
			result = particle0->attached_to_first_person_weapon - particle1->attached_to_first_person_weapon;
		}
	}

	return result;
}

static bool user_is_first_person(long user_index)
{
	bool first_person = false;

	if (director_get_perspective(user_index) == _director_perspective_first_person)
	{
		first_person = true;
	}
	else
	{
		long unit_index = players_user_is_active(user_index) ? player_get(player_index_from_user_index(user_index))->unit_index : NONE;

		if (unit_index != NONE)
		{
			unit_datum *unit = unit_get(unit_index);

			if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
			{
				unit_datum *parent = unit_get(unit->object.parent_object_index);
				unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&unit_definition_get(parent->definition_index)->unit.seats, unit->unit.parent_seat_index, unit_seat);

				if (TEST_FLAG(seat->flags, _unit_seat_is_gunner_bit))
				{
					first_person = true;
				}
			}
		}
	}

	return first_person;
}
