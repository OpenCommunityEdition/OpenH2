/* ---------- headers */

#include "physics/havok_tag_shapes.h"
#include "physics/physics_model_shapes.h"

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "math/real_math.h"
#include "physics/character_physics_definitions.h"
#include "physics/havok.h"
#include "physics/havok_utilities.h"
#include "physics/physics_model_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\physics\\character_physics_definitions.cpp"

/* ---------- macros */

#define character_physics_definition_get_pill(character_physics_definition, pills_block_index) \
	TAG_BLOCK_GET_ELEMENT(&(character_physics_definition)->pills, pills_block_index, s_physics_model_pill)

#ifdef TAG_BUILD

/* ---------- forward declarations */

class c_material_string_editor;

/* ---------- globals */

extern c_material_string_editor g_material_string_editor;
extern tag_block_definition spheres_block;

TAG_STRUCT(character_physics_ground_struct, 'chgr', "character physics ground", sizeof(s_character_physics_ground_definition))
{
	{ _field_angle, "maximum slope angle:degrees" },
	{ _field_angle, "downhill falloff angle:degrees" },
	{ _field_angle, "downhill cutoff angle:degrees" },
	{ _field_angle, "uphill falloff angle:degrees" },
	{ _field_angle, "uphill cutoff angle:degrees" },
	FIELD_USELESS_PAD(16),
	{ _field_real, "downhill velocity scale" },
	{ _field_real, "uphill velocity scale" },
	FIELD_USELESS_PAD(8),
	FIELD_PAD(20),
	FIELD_USELESS_PAD(16),
	FIELD_TERMINATOR
};

TAG_STRUCT(character_physics_flying_struct, 'chfl', "character physics ground", sizeof(s_character_physics_flying_definition))
{
	{ _field_angle, "bank angle:degrees#angle at which we bank left/right when sidestepping or turning while moving forwards" },
	{ _field_real, "bank apply time:seconds#time it takes us to apply a bank" },
	{ _field_real, "bank decay time:seconds#time it takes us to recover from a bank" },
	{ _field_real, "pitch ratio#amount that we pitch up/down when moving up or down" },
	{ _field_real, "max velocity:world units per second#max velocity when not crouching" },
	{ _field_real, "max sidestep velocity:world units per second#max sideways or up/down velocity when not crouching" },
	{ _field_real, "acceleration:world units per second squared" },
	{ _field_real, "deceleration:world units per second squared" },
	{ _field_angle, "angular velocity maximum:degrees per second#turn rate" },
	{ _field_angle, "angular acceleration maximum:degrees per second squared#turn acceleration rate" },
	{ _field_real, "crouch velocity modifier:[0,1]#how much slower we fly if crouching (zero = same speed)" },
	FIELD_USELESS_PAD(16),
	FIELD_TERMINATOR
};

TAG_STRUCT(character_physics_dead_struct, 'chdd', "character physics dead", k_character_physics_dead_size)
{
	FIELD_USELESS_PAD(16),
	FIELD_TERMINATOR
};

TAG_STRUCT(character_physics_sentinel_struct, 'chsn', "character physics sentinel", k_character_physics_sentinel_size)
{
	FIELD_USELESS_PAD(16),
	FIELD_TERMINATOR
};

TAG_FLAGS(character_physics_flags, 7)
{
	"centered_at_origin",
	"shape spherical",
	"use player physics",
	"climb any surface",
	"flying",
	"not physical",
	"dead character collision group"
};

GLOBAL_TAG_STRUCT(character_physics_struct, 'chpy', "character physics", sizeof(s_character_physics_definition))
{
	{ _field_long_flags, "flags", &character_physics_flags },
	{ _field_real, "height standing" },
	{ _field_real, "height crouching" },
	{ _field_real, "radius" },
	{ _field_real, "mass" },
	{ _field_string_id, "living material name#collision material used when character is alive", &g_material_string_editor, 'sted' },
	{ _field_string_id, "dead material name#collision material used when character is dead", &g_material_string_editor, 'sted' },
	FIELD_USELESS_PAD(16),
	FIELD_PAD(4),
	FIELD_USELESS_PAD(20),
	{ _field_block, "dead sphere shapes*#don't be an asshole, edit something else!", &spheres_block },
	{ _field_block, "pill shapes*#don't be an asshole, edit something else!", &pills_block },
	{ _field_block, "sphere shapes*#don't be an asshole, edit something else!", &spheres_block },
	FIELD_EXPLANATION("ground", ""),
	{ _field_struct, "ground physics", &character_physics_ground_struct },
	FIELD_EXPLANATION("flying", ""),
	{ _field_struct, "flying physics", &character_physics_flying_struct },
	FIELD_EXPLANATION("dead", ""),
	{ _field_struct, "dead physics", &character_physics_dead_struct },
	FIELD_EXPLANATION("sentinel", ""),
	{ _field_struct, "sentinel physics", &character_physics_sentinel_struct },
	FIELD_TERMINATOR
};

#endif

/* ---------- public code */

#ifdef TAG_BUILD

bool character_physics_ground_definition_postprocess(long tag_index, s_character_physics_ground_definition *ground_definition, bool for_editing)
{
	if (!for_editing)
	{
		ground_definition->runtime_minimum_normal_k = cosine(ground_definition->maximum_slope_angle);
		ground_definition->runtime_downhill_k0 = sine(-ground_definition->downhill_falloff_angle);
		ground_definition->runtime_downhill_k1 = sine(-ground_definition->downhill_cutoff_angle);
		ground_definition->runtime_uphill_k0 = sine(ground_definition->uphill_falloff_angle);
		ground_definition->runtime_uphill_k1 = sine(ground_definition->uphill_cutoff_angle);
	}

	return true;
}

bool character_physics_definition_postprocess(long tag_index, s_character_physics_definition *character_physics_definition, bool for_editing)
{
	if (!for_editing)
	{
		real const k_default_radius = 0.1f;
		real const k_minimum_pill_length = 0.001f;
		real const k_dead_size_scale = 0.35f;
		real const k_minimum_mass = 30.0f;
		bool centered_at_origin = character_physics_definition->flags.test(s_character_physics_definition::_centered_at_origin_bit);
		bool shape_spherical = character_physics_definition->flags.test(s_character_physics_definition::_shape_spherical_bit);

		tag_block_resize(&character_physics_definition->pills, 0);
		tag_block_resize(&character_physics_definition->spheres, 0);

		if (character_physics_definition->collision_radius <= 0.0f)
		{
			character_physics_definition->collision_radius = k_default_radius;
		}
		character_physics_definition->collision_radius = FLOOR(character_physics_definition->collision_radius, get_havok_constants()->havok_collision_tolerance);

		real minimum_height = character_physics_definition->collision_radius + character_physics_definition->collision_radius + k_minimum_pill_length;
		character_physics_definition->collision_height_crouching = MAX(minimum_height, character_physics_definition->collision_height_crouching);
		character_physics_definition->collision_height_standing = MAX(minimum_height, character_physics_definition->collision_height_standing);

		tag_block_resize(&character_physics_definition->dead_spheres, s_character_physics_definition::k_dead_size_count);
		for (long dead_size_index = 0; dead_size_index < s_character_physics_definition::k_dead_size_count; dead_size_index++)
		{
			real radius = (dead_size_index * k_dead_size_scale + 1.0f) * character_physics_definition->collision_radius;
			s_physics_model_sphere *dead_sphere = TAG_BLOCK_GET_ELEMENT(&character_physics_definition->dead_spheres, dead_size_index, s_physics_model_sphere);

			new (&dead_sphere->sphere_shape) hkSphereShape(radius);
			new (&dead_sphere->transform_shape) hkTransformShape(&dead_sphere->sphere_shape);
			real offset = 0.0f;

			if (!centered_at_origin)
			{
				offset = radius;
			}
			hkRotation &rotation = dead_sphere->transform_shape.getTransform().getRotation();

			rotation.getColumn(0).set(1.0f, 0.0f, 0.0f);
			rotation.getColumn(1).set(0.0f, 1.0f, 0.0f);
			rotation.getColumn(2).set(0.0f, 0.0f, 1.0f);
			dead_sphere->transform_shape.getTransform().getTranslation().set(0.0f, 0.0f, offset);
		}

		if (shape_spherical)
		{
			tag_block_resize(&character_physics_definition->spheres, s_character_physics_definition::k_shape_type_count);
			for (long shape_type = 0; shape_type < s_character_physics_definition::k_shape_type_count; shape_type++)
			{
				s_physics_model_sphere *sphere = TAG_BLOCK_GET_ELEMENT(&character_physics_definition->spheres, shape_type, s_physics_model_sphere);

				new (&sphere->sphere_shape) hkSphereShape(character_physics_definition->collision_radius);
				new (&sphere->transform_shape) hkTransformShape(&sphere->sphere_shape);
				real offset = 0.0f;

				if (!centered_at_origin)
				{
					offset = character_physics_definition->collision_radius;
				}
				hkRotation &rotation = sphere->transform_shape.getTransform().getRotation();

				rotation.getColumn(0).set(1.0f, 0.0f, 0.0f);
				rotation.getColumn(1).set(0.0f, 1.0f, 0.0f);
				rotation.getColumn(2).set(0.0f, 0.0f, 1.0f);
				sphere->transform_shape.getTransform().getTranslation().set(0.0f, 0.0f, offset);
			}
		}
		else
		{
			tag_block_resize(&character_physics_definition->pills, s_character_physics_definition::k_shape_type_count);
			for (long shape_type = 0; shape_type < s_character_physics_definition::k_shape_type_count; shape_type++)
			{
				s_physics_model_pill *pill = character_physics_definition_get_pill(character_physics_definition, shape_type);
				real height = 0.0f;

				switch (shape_type)
				{
				case s_character_physics_definition::_shape_type_standing:
					height = character_physics_definition->collision_height_standing;
					break;
				case s_character_physics_definition::_shape_type_crouching:
					height = character_physics_definition->collision_height_crouching;
					break;
				default:
					match_unreachable(THIS_FILE, 240);
					break;
				}

				hkVector4 bottom(0.0f, 0.0f, character_physics_definition->collision_radius);
				hkVector4 top(0.0f, 0.0f, height - character_physics_definition->collision_radius);

				if (centered_at_origin)
				{
					real half_height = height * 0.5f;

					top(2) = top(2) - half_height;
					bottom(2) = bottom(2) - half_height;
				}

				new (&pill->pill_shape) c_capsule_shape(top, bottom, character_physics_definition->collision_radius);
			}
		}

		character_physics_definition->collision_mass = havok_compute_runtime_mass_from_definition_mass(FLOOR(character_physics_definition->collision_mass, k_minimum_mass));

		character_physics_definition->collision_global_material_type = c_global_material_type(character_physics_definition->collision_global_material_name);
		if (!character_physics_definition->collision_global_material_type.valid())
		{
			character_physics_definition->collision_global_material_type = k_global_material_type_default;
			error(_error_category_object_materials, _error_silent, "### character '%s' has no valid collision global material name set.  Using default material", tag_get_name(tag_index));
		}

		character_physics_definition->dead_collision_global_material_type = c_global_material_type(character_physics_definition->dead_collision_global_material_name);
		if (!character_physics_definition->dead_collision_global_material_type.valid())
		{
			character_physics_definition->dead_collision_global_material_type = k_global_material_type_default;
			error(_error_category_object_materials, _error_silent, "### character '%s' has no valid dead collision global material name set.  Using default material", tag_get_name(tag_index));
		}

		character_physics_ground_definition_postprocess(tag_index, &character_physics_definition->ground, false);

		character_physics_definition_fixup(character_physics_definition);
	}

	return true;
}

#endif

void character_physics_definition_fixup(s_character_physics_definition *character_physics_definition)
{
	for (long dead_physics_index = 0; dead_physics_index < character_physics_definition->dead_spheres.count; dead_physics_index++)
	{
		s_physics_model_sphere *dead_sphere = TAG_BLOCK_GET_ELEMENT(&character_physics_definition->dead_spheres, dead_physics_index, s_physics_model_sphere);

		new (&dead_sphere->sphere_shape) c_sphere_shape(true);
		new (&dead_sphere->transform_shape) c_transform_shape(true, NULL, &dead_sphere->sphere_shape);

		match_assert(THIS_FILE, 373, dead_sphere->sphere_shape.getReferenceCount()==k_minimum_physics_model_shape_reference_count);
		match_assert(THIS_FILE, 374, dead_sphere->transform_shape.getReferenceCount()==k_minimum_physics_model_shape_reference_count);
	}

	for (long pills_block_index = 0; pills_block_index < character_physics_definition->pills.count; pills_block_index++)
	{
		new (&character_physics_definition_get_pill(character_physics_definition, pills_block_index)->pill_shape) c_capsule_shape(true);

		match_assert(THIS_FILE, 382, character_physics_definition_get_pill(character_physics_definition, pills_block_index)->pill_shape.getReferenceCount()==k_minimum_physics_model_shape_reference_count);
	}

	for (long spheres_block_index = 0; spheres_block_index < character_physics_definition->spheres.count; spheres_block_index++)
	{
		s_physics_model_sphere *sphere = TAG_BLOCK_GET_ELEMENT(&character_physics_definition->spheres, spheres_block_index, s_physics_model_sphere);

		new (&sphere->sphere_shape) c_sphere_shape(true);
		new (&sphere->transform_shape) c_transform_shape(true, NULL, &sphere->sphere_shape);

		match_assert(THIS_FILE, 393, sphere->sphere_shape.getReferenceCount()==k_minimum_physics_model_shape_reference_count);
		match_assert(THIS_FILE, 394, sphere->transform_shape.getReferenceCount()==k_minimum_physics_model_shape_reference_count);
	}
}

hkShape const *character_physics_definition_get_shape(s_character_physics_definition const *character_physics_definition, s_character_physics_definition::e_shape_type type)
{
	hkShape const *shape = NULL;

	if (character_physics_definition->pills.count != 0)
	{
		shape = &character_physics_definition_get_pill(character_physics_definition, type)->pill_shape;
	}
	else
	{
		shape = &TAG_BLOCK_GET_ELEMENT(&character_physics_definition->spheres, type, s_physics_model_sphere)->transform_shape;
	}

	return shape;
}
