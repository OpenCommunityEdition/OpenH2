/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/observer.h"
#include "effects/effects.h"
#include "effects/material_effects.h"
#include "game/game_globals.h"
#include "game/materials.h"
#include "game/players.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "physics/collisions.h"
#include "render/old_render_debug.h"
#include "sound/game_sound.h"

/* ---------- globals */

bool debug_material_effects = false;

/* ---------- code */

bool material_effect_visible(real_point3d const *origin)
{
	bool visible = false;

	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		if (players_user_is_active(user_index))
		{
			real const maximum_range = 10.0f;
			observer_result const *camera = observer_get_camera(user_index);

			if (distance_squared3d(&camera->position, origin) < maximum_range * maximum_range)
			{
				visible = true;
				break;
			}
		}
	}

	return visible;
}

void material_effect_new_from_point(long effects_definition_index, short effect_index, real_point3d const *origin, real scale)
{
	material_effects_definition const *definition = material_effects_definition_get(effects_definition_index);

	if (effect_index < definition->effects.count)
	{
		real_point3d contact_point_cast_origin;
		real_vector3d contact_point_cast;
		collision_result collision;
		real const contact_point_offset = 0.15f;

		contact_point_cast_origin = *origin;
		contact_point_cast_origin.z += contact_point_offset;
		scale_vector3d(global_down3d, 2.0f * contact_point_offset, &contact_point_cast);

		if (collision_test_vector(_collision_test_for_bipeds_passthrough_living_flags, &contact_point_cast_origin, &contact_point_cast, NONE, &collision))
		{
			short material_type;

			if (scenario_location_underwater(&collision.location, &collision.point, NULL))
			{
				material_type = _material_type_water;
			}
			else
			{
				material_type = global_material_index_get_old_material_type(collision.global_material_index);
			}

			material_effect_new(effects_definition_index, effect_index, material_type, &collision.point, &collision.plane.n, &collision.location, scale);
		}
		else if (debug_material_effects)
		{
			OLD_render_debug_sphere(false, origin, 0.05f, global_real_argb_red);
		}
	}
}

void material_effect_new(long effects_definition_index, short effect_index, short material_index, real_point3d const *origin, real_vector3d const *normal, location const *location, real scale)
{
	material_effects_definition const *definition = material_effects_definition_get(effects_definition_index);

	if (effect_index < definition->effects.count)
	{
		material_effect const *effect = TAG_BLOCK_GET_ELEMENT(&definition->effects, effect_index, material_effect const);

		if (material_index != NONE && material_index < effect->materials.count)
		{
			real_point3d offset_origin;
			material_effect_material const *material = TAG_BLOCK_GET_ELEMENT(&effect->materials, material_index, material_effect_material const);

			point_from_line3d(origin, normal, 0.01f, &offset_origin);

			if (material->effect.index != NONE)
			{
				effect_new_unattached_from_markers(material->effect.index, NONE, NULL, 1, NULL, &offset_origin, normal, scale, 0.0f, NULL, NULL, false);
			}

			if (material->sound.index != NONE)
			{
				sound_location sound_location;

				sound_location.position = offset_origin;
				sound_location.forward = *normal;
				sound_location.translational_velocity = *global_zero_vector3d;
				sound_location.game_location = *location;
				unattached_impulse_sound_new(material->sound.index, &sound_location, scale);
			}

			if (debug_material_effects)
			{
				OLD_render_debug_sphere(false, origin, 0.05f, global_real_argb_cyan);
			}
		}
	}
}
