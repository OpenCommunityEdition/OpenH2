/* ---------- headers */

#include "cseries/cseries.h"
#include "effects/material_effect_definitions.h"
#include "objects/damage_effect_definitions.h"
#include "physics/character_physics_definitions.h"
#include "tag_files/tag_groups.h"
#include "units/biped_definitions.h"
#include "units/biped_definitions_v1.h"
#include "units/bipeds.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\units\\biped_definitions_v1.cpp"

/* ---------- globals */

TAG_ENUM(biped_function_mode_enum, k_biped_function_mode_v1_count)
{
	"none",
	"flying velocity"
};

TAG_BLOCK(contact_point_block_v1, 3, sizeof(struct biped_contact_point_v1), NULL, NULL, NULL)
{
	FIELD_PAD(32),
	{ _field_old_string_id, "marker name^" },
	FIELD_TERMINATOR
};

tag_field biped_definition_tags_v1[] =
{
	FIELD_EXPLANATION("$$$ BIPED $$$", ""),
	{ _field_angle, "moving turning speed:degrees per second" },
	FIELD_SKIP(4),
	{ _field_angle, "stationary turning threshold" },
	FIELD_PAD(16),
	{ _field_enum, "old obsolete A in", &biped_function_mode_enum },
	{ _field_enum, "old obsolete B in", &biped_function_mode_enum },
	{ _field_enum, "old obsolete C in", &biped_function_mode_enum },
	{ _field_enum, "old obsolete D in", &biped_function_mode_enum },
	{ _field_tag_reference, "DON'T USE", &global_damage_reference },
	FIELD_EXPLANATION("flying", ""),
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
	FIELD_PAD(8),
	FIELD_EXPLANATION("movement", ""),
	{ _field_angle, "maximum slope angle:degrees" },
	{ _field_angle, "downhill falloff angle:degrees" },
	{ _field_angle, "downhill cutoff angle:degrees" },
	{ _field_real, "downhill velocity scale" },
	{ _field_angle, "uphill falloff angle:degrees" },
	{ _field_angle, "uphill cutoff angle:degrees" },
	{ _field_real, "uphill velocity scale" },
	FIELD_PAD(24),
	{ _field_tag_reference, "UNUSED*", &global_material_effects_reference },
	FIELD_PAD(24),
	FIELD_EXPLANATION("jumping and landing", ""),
	{ _field_real, "jump velocity:world units per second" },
	FIELD_PAD(28),
	{ _field_real, "maximum soft landing time:seconds#the longest amount of time the biped can take to recover from a soft landing" },
	{ _field_real, "maximum hard landing time:seconds#the longest amount of time the biped can take to recover from a hard landing" },
	{ _field_real, "minimum soft landing velocity:world units per second#below this velocity the biped does not react when landing" },
	{ _field_real, "minimum hard landing velocity:world units per second#below this velocity the biped will not do a soft landing when returning to the ground" },
	{ _field_real, "maximum hard landing velocity:world units per second#the velocity corresponding to the maximum landing time" },
	{ _field_real, "death hard landing velocity:world units per second#the maximum velocity with which a character can strike the ground and live" },
	FIELD_PAD(20),
	FIELD_EXPLANATION("camera, collision, and autoaim", ""),
	{ _field_real, "standing camera height:world units" },
	{ _field_real, "crouching camera height:world units" },
	{ _field_real, "crouch transition time:seconds" },
	{ _field_angle, "camera interpolation start:degrees#looking-downward angle that starts camera interpolation to fp position" },
	{ _field_angle, "camera interpolation end:degrees#looking-downward angle at which camera interpolation to fp position is complete" },
	{ _field_real, "camera forward movement scale#amount of fp camera movement forward and back (1.0 is full)" },
	{ _field_real, "camera side movement scale#amount of fp camera movement side-to-side (1.0 is full)" },
	{ _field_real, "camera vertical movement scale#amount of fp camera movement vertically (1.0 is full)" },
	{ _field_real, "camera exclusion distance:world units#fp camera must always be at least this far out from root node" },
	{ _field_real, "standing collision height:world units" },
	{ _field_real, "crouching collision height:world units" },
	{ _field_real, "collision radius:world units" },
	{ _field_real, "collision mass:world mass units" },
	{ _field_string_id, "collision global material name#collision material used when biped is alive" },
	FIELD_PAD(2),
	FIELD_PAD(2),
	{ _field_string_id, "dead collision global material name#collision material used when biped is dead" },
	FIELD_PAD(24),
	{ _field_real, "autoaim width:world units" },
	FIELD_PAD(140),
	{ _field_block, "contact points#these are the points where the biped touches the ground", &contact_point_block_v1 },
	{ _field_block, "pill shapes#No point editing these.  They get filled out at map load.", &pills_block },
	FIELD_TERMINATOR
};

/* ---------- public code */

bool convert_biped_definition_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	biped_definition_v1 const *old_definition = (biped_definition_v1 const *)old_elements;
	biped_definition *new_definition = (biped_definition *)new_elements;

	match_assert(THIS_FILE, 237, old_count==new_count);
	match_vassert(THIS_FILE, 238, old_count==1, "tag_groups can't have more than one instance");
	match_assert(THIS_FILE, 239, version == 0);
	match_assert(THIS_FILE, 240, old_element_size == sizeof(struct biped_definition_v1));
	match_assert(THIS_FILE, 241, new_element_size == sizeof(struct biped_definition));

	csmemcpy(&new_definition->object, &old_definition->object, sizeof(new_definition->object));
	csmemcpy(&new_definition->unit, &old_definition->unit, sizeof(new_definition->unit));

	new_definition->biped.flags.set(_biped_turns_without_animating_bit, TEST_FLAG(old_definition->biped.flags, _biped_v1_turns_without_animating_bit));
	new_definition->biped.flags.set(_biped_passes_through_bipeds_bit, TEST_FLAG(old_definition->biped.flags, _biped_v1_passes_through_bipeds_bit));
	new_definition->biped.flags.set(_biped_immune_to_falling_damage_bit, TEST_FLAG(old_definition->biped.flags, _biped_v1_immune_to_falling_damage_bit));
	new_definition->biped.flags.set(_biped_rotate_while_airborne_bit, TEST_FLAG(old_definition->biped.flags, _biped_v1_rotate_while_airborne_bit));
	new_definition->biped.flags.set(_biped_random_speed_increase_bit, TEST_FLAG(old_definition->biped.flags, _biped_v1_random_speed_increase_bit));
	new_definition->biped.moving_turning_speed = old_definition->biped.moving_turning_speed;
	new_definition->biped.stationary_turning_threshold = old_definition->biped.stationary_turning_threshold;
	new_definition->biped.jump_velocity = old_definition->biped.jump_velocity;
	new_definition->biped.maximum_soft_landing_time = old_definition->biped.maximum_soft_landing_time;
	new_definition->biped.maximum_hard_landing_time = old_definition->biped.maximum_hard_landing_time;
	new_definition->biped.minimum_soft_landing_velocity = old_definition->biped.minimum_soft_landing_velocity;
	new_definition->biped.minimum_hard_landing_velocity = old_definition->biped.minimum_hard_landing_velocity;
	new_definition->biped.maximum_hard_landing_velocity = old_definition->biped.maximum_hard_landing_velocity;
	new_definition->biped.death_hard_landing_velocity = old_definition->biped.death_hard_landing_velocity;
	new_definition->biped.standing_camera_height = old_definition->biped.standing_camera_height;
	new_definition->biped.crouching_camera_height = old_definition->biped.crouching_camera_height;
	new_definition->biped.crouch_transition_time = old_definition->biped.crouch_transition_time;
	new_definition->biped.fp_camera_interpolation_start_angle = old_definition->biped.fp_camera_interpolation_start_angle;
	new_definition->biped.fp_camera_interpolation_end_angle = old_definition->biped.fp_camera_interpolation_end_angle;
	new_definition->biped.fp_camera_forward_move_amount = old_definition->biped.fp_camera_forward_move_amount;
	new_definition->biped.fp_camera_side_move_amount = old_definition->biped.fp_camera_side_move_amount;
	new_definition->biped.fp_camera_vertical_move_amount = old_definition->biped.fp_camera_vertical_move_amount;
	new_definition->biped.fp_camera_exclusion_distance = old_definition->biped.fp_camera_exclusion_distance;
	new_definition->biped.autoaim_width = old_definition->biped.autoaim_width;
	new_definition->biped.contact_points = old_definition->biped.contact_points;

	if (old_definition->biped.material_effects.name_length && !old_definition->object.material_effects.name_length)
	{
		new_definition->object.material_effects = old_definition->biped.material_effects;
	}

	new_definition->biped.physics.flags.set(s_character_physics_definition::_centered_at_origin_bit, TEST_FLAG(old_definition->biped.flags, _biped_v1_pill_centered_at_origin_bit));
	new_definition->biped.physics.flags.set(s_character_physics_definition::_shape_spherical_bit, TEST_FLAG(old_definition->biped.flags, _biped_v1_spherical_bit));
	new_definition->biped.physics.flags.set(s_character_physics_definition::_use_player_physics_bit, TEST_FLAG(old_definition->biped.flags, _biped_v1_uses_player_physics_bit));
	new_definition->biped.physics.flags.set(s_character_physics_definition::_climb_any_surface_bit, TEST_FLAG(old_definition->biped.flags, _biped_v1_climbs_anything_bit));
	new_definition->biped.physics.flags.set(s_character_physics_definition::_flying_bit, TEST_FLAG(old_definition->biped.flags, _biped_v1_flying_bit));
	new_definition->biped.physics.collision_height_standing = old_definition->biped.collision_height_standing;
	new_definition->biped.physics.collision_height_crouching = old_definition->biped.collision_height_crouching;
	new_definition->biped.physics.collision_radius = old_definition->biped.collision_radius;
	new_definition->biped.physics.collision_mass = old_definition->biped.collision_mass;
	new_definition->biped.physics.collision_global_material_name = old_definition->biped.collision_global_material_name;
	new_definition->biped.physics.dead_collision_global_material_name = old_definition->biped.dead_collision_global_material_name;
	new_definition->biped.physics.ground.maximum_slope_angle = old_definition->biped.maximum_slope_angle;
	new_definition->biped.physics.ground.downhill_falloff_angle = old_definition->biped.downhill_falloff_angle;
	new_definition->biped.physics.ground.downhill_cutoff_angle = old_definition->biped.downhill_cutoff_angle;
	new_definition->biped.physics.ground.uphill_falloff_angle = old_definition->biped.uphill_falloff_angle;
	new_definition->biped.physics.ground.uphill_cutoff_angle = old_definition->biped.uphill_cutoff_angle;
	new_definition->biped.physics.ground.downhill_velocity_scale = old_definition->biped.downhill_velocity_scale;
	new_definition->biped.physics.ground.uphill_velocity_scale = old_definition->biped.uphill_velocity_scale;
	new_definition->biped.physics.flying.flying_bank_amount = old_definition->biped.bank_angle;
	new_definition->biped.physics.flying.flying_bank_apply_time = old_definition->biped.bank_apply_time;
	new_definition->biped.physics.flying.flying_bank_decay_time = old_definition->biped.bank_decay_time;
	new_definition->biped.physics.flying.flying_pitch_amount = old_definition->biped.pitch_ratio;
	new_definition->biped.physics.flying.flying_velocity = old_definition->biped.maximum_velocity;
	new_definition->biped.physics.flying.flying_sidestep_velocity = old_definition->biped.maximum_sidestep_velocity;
	new_definition->biped.physics.flying.flying_acceleration = old_definition->biped.acceleration;
	new_definition->biped.physics.flying.flying_deceleration = old_definition->biped.deceleration;
	new_definition->biped.physics.flying.flying_angular_velocity = old_definition->biped.angular_velocity_maximum;
	new_definition->biped.physics.flying.flying_angular_acceleration = old_definition->biped.angular_acceleration_maximum;
	new_definition->biped.physics.flying.flying_crouch_velocity_modifier = old_definition->biped.crouch_velocity_modifier;

	return true;
}
