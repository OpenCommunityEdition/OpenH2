/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/observer.h"
#include "tag_files/tag_groups.h"
#include "units/unit_definitions.h"

#ifdef TAG_BUILD
#include "cseries/cseries_errors.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "units/dialogue_definitions.h"
#include "units/units.h"
#include "architect/h2alang/h2alang.h"
#endif

/* ---------- constants */

#define THIS_FILE "..\\units\\unit_definitions.cpp"

#ifdef TAG_BUILD

static real const k_maximum_unit_aiming_rate = 100000.0f * k_degrees_to_radians;
#define k_maximum_camera_field_of_view (0.99f * _pi / 2.0f)
#define k_minimum_camera_field_of_view (0.01f * _pi / 2.0f)

/* ---------- structures */

/* label and marker_name are copied as structures of four bytes in unit_seat_convert; the name of this type is a guess */
struct unit_seat_string_id
{
	string_id value;
};

/* the seats of older files */
struct unit_seat_v1
{
	unsigned long flags;
	unit_seat_string_id label;
	unit_seat_string_id marker_name;
	byte pad0C[32];
	real_vector3d acceleration_scale;
	real scariness;
	short ai_seat_type;
	short boarding_seat;
	real listener_interpolation_fraction;
	real yaw_rate;
	real pitch_rate;
	s_unit_camera camera;
	tag_block new_hud_interfaces;
	byte pad78[4];
	short hud_text_message_index;
	byte pad7E[2];
	real yaw_minimum;
	real yaw_maximum;
	tag_reference built_in_actor_reference;
	byte pad98[20];
};

struct unit_seat_v2
{
	unsigned long flags;
	unit_seat_string_id label;
	unit_seat_string_id marker_name;
	byte pad0C[32];
	real_vector3d acceleration_scale;
	real scariness;
	short ai_seat_type;
	short boarding_seat;
	real listener_interpolation_fraction;
	real yaw_rate_min_speed;
	real yaw_rate_max_speed;
	real pitch_rate_min_speed;
	real pitch_rate_max_speed;
	real max_speed_reference;
	real speed_exponent;
	s_unit_camera camera;
	tag_block new_hud_interfaces;
	byte pad88[4];
	short hud_text_message_index;
	byte pad8E[2];
	real yaw_minimum;
	real yaw_maximum;
	tag_reference built_in_actor_reference;
	byte padA8[20];
};

struct unit_seat_v3
{
	unsigned long flags;
	unit_seat_string_id label;
	unit_seat_string_id marker_name;
	string_id entry_marker;
	string_id boarding_grenade_marker;
	byte pad14[20];
	real turnover_time;
	real_vector3d acceleration_scale;
	real scariness;
	short ai_seat_type;
	short boarding_seat;
	real listener_interpolation_fraction;
	real yaw_rate_min_speed;
	real yaw_rate_max_speed;
	real pitch_rate_min_speed;
	real pitch_rate_max_speed;
	real min_speed_reference;
	real max_speed_reference;
	real speed_exponent;
	byte pad60[12];
	s_unit_camera camera;
	tag_block new_hud_interfaces;
	byte pad98[4];
	short hud_text_message_index;
	byte pad9E[2];
	real yaw_minimum;
	real yaw_maximum;
	tag_reference built_in_actor_reference;
	byte padB8[20];
	real entry_radius;
	real entry_marker_cone_angle;
	real entry_marker_facing_angle;
	real entry_maximum_relative_velocity;
	byte padDC[20];
};

/* ---------- prototypes */

static wchar_t *format_unit_hud_reference(long tag_index, tag_block *block, long hud_index, wchar_t *string, long string_size);
static wchar_t *format_unit_camera_track(long tag_index, tag_block *block, long camera_track_index, wchar_t *string, long string_size);
void unit_seat_acceleration_postprocess(unit_seat_acceleration *acceleration);
void unit_seat_acceleration_convert(unit_seat_acceleration *acceleration, real_vector3d const *old_acceleration_scale);
static bool unit_seat_postprocess(long tag_index, void *element, bool for_editing);
static bool unit_seat_convert(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static wchar_t *format_powered_seat(long tag_index, tag_block *block, long powered_seat_index, wchar_t *string, long string_size);
static wchar_t *format_dialogue_variant(long tag_index, tag_block *block, long dialogue_variant_index, wchar_t *string, long string_size);
static bool unit_postprocess(long tag_index, bool for_editing);

/* ---------- globals */

extern tag_reference_definition global_camera_track_reference;
extern tag_reference_definition global_damage_reference;
extern tag_reference_definition global_effect_reference;
extern tag_reference_definition global_new_hud_definition_reference;
extern enum_definition ai_sound_volume_enum;
extern enum_definition global_grenade_type_enum;
extern enum_definition global_hud_blip_type_definition;

static char const *unit_camera_track_names[MAXIMUM_NUMBER_OF_UNIT_CAMERA_TRACKS] =
{
	"loose",
	"tight"
};

static char const *powered_seat_names[k_powered_seats_count] =
{
	"driver",
	"gunner"
};

static TAG_REFERENCE_DEFINITION(built_in_gunner_reference, CHARACTER_DEFINITION_TAG);

TAG_BLOCK(unit_hud_reference_block, NUMBER_OF_UNIT_HUD_TYPES, sizeof(struct unit_hud_reference), NULL, format_unit_hud_reference, NULL)
{
	FIELD_USELESS_PAD(16),
	{ _field_tag_reference, "new unit hud interface", &global_new_hud_definition_reference },
	FIELD_USELESS_PAD(16),
	FIELD_TERMINATOR
};

TAG_BLOCK(unit_camera_track_block, MAXIMUM_NUMBER_OF_UNIT_CAMERA_TRACKS, sizeof(s_unit_camera_track), NULL, format_unit_camera_track, NULL)
{
	{ _field_tag_reference, "track", &global_camera_track_reference },
	FIELD_USELESS_PAD(12),
	FIELD_TERMINATOR
};

TAG_STRUCT_HEADERLESS(static, unit_camera_struct, 'uncs', "unit camera", 0x58, sizeof(s_unit_camera))
{
	{ _field_old_string_id, "camera marker name" },
	{ _field_old_string_id, "camera submerged marker name" },
	{ _field_angle, "pitch auto-level" },
	{ _field_angle_bounds, "pitch range" },
	{ _field_block, "camera tracks", &unit_camera_track_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(unit_postures_block, MAXIMUM_POSTURES_PER_UNIT, sizeof(s_posture_definition), NULL, NULL, NULL)
{
	{ _field_string_id, "name^" },
	FIELD_USELESS_PAD(24),
	{ _field_real_vector3d, "pill offset" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_ENUM(global_ai_seat_type_enum, k_unit_ai_seat_type_count)
{
	"NONE",
	"passenger",
	"gunner",
	"small cargo",
	"large cargo",
	"driver"
};

TAG_STRUCT(unit_seat_acceleration_struct, 'usas', "", sizeof(struct unit_seat_acceleration))
{
	{ _field_real_vector3d, "acceleration range:world units per second squared" },
	{ _field_real, "accel action scale:actions fail [0,1+]" },
	{ _field_real, "accel attach scale:detach unit [0,1+]" },
	FIELD_TERMINATOR
};

static char const *unit_seat_flags_strings[] =
{
	"invisible",
	"locked",
	"driver",
	"gunner",
	"third person camera",
	"allows weapons",
	"third person on enter",
	"first person camera slaved to gun.",
	"allow vehicle communication animations",
	"not valid without driver",
	"allow AI noncombatants",
	"boarding seat",
	"ai firing disabled by max acceleration",
	"boarding enters seat",
	"boarding need any passenger",
	"controls open and close",
	"invalid for player",
	"invalid for non-player",
	"gunner (player only)",
	"invisible under major damage"
};

static flags_definition const unit_seat_flags =
{
	NUMBER_OF_UNIT_SEAT_FLAGS,
	unit_seat_flags_strings
};

extern tag_block_definition unit_seat_block;

static tag_field unit_seat_fields_v1[] =
{
	{ _field_long_flags, "flags", &unit_seat_flags },
	{ _field_old_string_id, "label" },
	{ _field_old_string_id, "marker name^" },
	FIELD_PAD(32),
	{ _field_real_vector3d, "acceleration scale" },
	{ _field_real, "AI scariness" },
	{ _field_enum, "ai seat type", &global_ai_seat_type_enum },
	{ _field_short_block_index, "boarding seat", &unit_seat_block },
	{ _field_real_fraction, "listener interpolation factor#how far to interpolate listener position from camera to occupant's head" },
	{ _field_real, "yaw rate:degrees per second" },
	{ _field_real, "pitch rate:degrees per second" },
	{ _field_struct, "unit camera", &unit_camera_struct },
	{ _field_block, "unit hud interface", &unit_hud_reference_block },
	FIELD_PAD(4),
	{ _field_short_integer, "hud text message index" },
	FIELD_PAD(2),
	{ _field_angle, "yaw minimum" },
	{ _field_angle, "yaw maximum" },
	{ _field_tag_reference, "built-in gunner", &built_in_gunner_reference },
	FIELD_PAD(20),
	FIELD_TERMINATOR
};

static tag_field unit_seat_fields_v2[] =
{
	{ _field_long_flags, "flags", &unit_seat_flags },
	{ _field_old_string_id, "label" },
	{ _field_old_string_id, "marker name^" },
	FIELD_PAD(32),
	{ _field_real_vector3d, "acceleration scale" },
	{ _field_real, "AI scariness" },
	{ _field_enum, "ai seat type", &global_ai_seat_type_enum },
	{ _field_short_block_index, "boarding seat", &unit_seat_block },
	{ _field_real_fraction, "listener interpolation factor#how far to interpolate listener position from camera to occupant's head" },
	{ _field_real_bounds, "yaw rate bounds:degrees per second" },
	{ _field_real_bounds, "pitch rate bounds:degrees per second" },
	{ _field_real, "max speed reference" },
	{ _field_real, "speed exponent" },
	{ _field_struct, "unit camera", &unit_camera_struct },
	{ _field_block, "unit hud interface", &unit_hud_reference_block },
	FIELD_PAD(4),
	{ _field_short_integer, "hud text message index" },
	FIELD_PAD(2),
	{ _field_angle, "yaw minimum" },
	{ _field_angle, "yaw maximum" },
	{ _field_tag_reference, "built-in gunner", &built_in_gunner_reference },
	FIELD_PAD(20),
	FIELD_TERMINATOR
};

static tag_field unit_seat_fields_v3[] =
{
	{ _field_long_flags, "flags", &unit_seat_flags },
	{ _field_old_string_id, "label^" },
	{ _field_old_string_id, "marker name" },
	{ _field_string_id, "entry marker(s) name" },
	{ _field_string_id, "boarding grenade marker" },
	FIELD_PAD(20),
	{ _field_real, "turnover time:seconds#how much time it takes to evict a rider from a flipped vehicle" },
	{ _field_real_vector3d, "acceleration scale" },
	{ _field_real, "AI scariness" },
	{ _field_enum, "ai seat type", &global_ai_seat_type_enum },
	{ _field_short_block_index, "boarding seat", &unit_seat_block },
	{ _field_real_fraction, "listener interpolation factor#how far to interpolate listener position from camera to occupant's head" },
	FIELD_EXPLANATION("speed dependant turn rates", 
		"when the unit velocity is 0, the yaw/pitch rates are the left values\n"
		"at [max speed reference], the yaw/pitch rates are the right values.\n"
		"the max speed reference is what the code uses to generate a clamped speed from 0..1\n"
		"the exponent controls how midrange speeds are interpreted."),
	{ _field_real_bounds, "yaw rate bounds:degrees per second" },
	{ _field_real_bounds, "pitch rate bounds:degrees per second" },
	{ _field_real, "min speed reference" },
	{ _field_real, "max speed reference" },
	{ _field_real, "speed exponent" },
	FIELD_PAD(12),
	FIELD_EXPLANATION("camera fields", ""),
	{ _field_struct, "unit camera", &unit_camera_struct },
	{ _field_block, "unit hud interface", &unit_hud_reference_block },
	FIELD_PAD(4),
	{ _field_short_integer, "hud text message index" },
	FIELD_PAD(2),
	{ _field_angle, "yaw minimum" },
	{ _field_angle, "yaw maximum" },
	{ _field_tag_reference, "built-in gunner", &built_in_gunner_reference },
	FIELD_PAD(20),
	FIELD_EXPLANATION("entry fields", 
		"note: the entry radius shouldn't exceed 3 world units, \n"
		"as that is as far as the player will search for a vehicle\n"
		"to enter."),
	{ _field_real, "entry radius#how close to the entry marker a unit must be" },
	{ _field_angle, "entry marker cone angle#angle from marker forward the unit must be" },
	{ _field_angle, "entry marker facing angle#angle from unit facing the marker must be" },
	{ _field_real, "maximum relative velocity" },
	FIELD_PAD(20),
	FIELD_TERMINATOR
};

static tag_field unit_seat_fields_v4[] =
{
	{ _field_long_flags, "flags", &unit_seat_flags },
	{ _field_old_string_id, "label^" },
	{ _field_old_string_id, "marker name" },
	{ _field_string_id, "entry marker(s) name" },
	{ _field_string_id, "boarding grenade marker" },
	{ _field_string_id, "boarding grenade string" },
	{ _field_string_id, "boarding melee string" },
	{ _field_real_fraction, "ping scale#nathan is too lazy to make pings for each seat." },
	FIELD_USELESS_PAD(8),
	{ _field_real, "turnover time:seconds#how much time it takes to evict a rider from a flipped vehicle" },
	{ _field_struct, "acceleration", &unit_seat_acceleration_struct },
	{ _field_real, "AI scariness" },
	{ _field_enum, "ai seat type", &global_ai_seat_type_enum },
	{ _field_short_block_index, "boarding seat", &unit_seat_block },
	{ _field_real_fraction, "listener interpolation factor#how far to interpolate listener position from camera to occupant's head" },
	FIELD_EXPLANATION("speed dependant turn rates", 
		"when the unit velocity is 0, the yaw/pitch rates are the left values\n"
		"at [max speed reference], the yaw/pitch rates are the right values.\n"
		"the max speed reference is what the code uses to generate a clamped speed from 0..1\n"
		"the exponent controls how midrange speeds are interpreted."),
	{ _field_real_bounds, "yaw rate bounds:degrees per second" },
	{ _field_real_bounds, "pitch rate bounds:degrees per second" },
	{ _field_real, "min speed reference" },
	{ _field_real, "max speed reference" },
	{ _field_real, "speed exponent" },
	FIELD_USELESS_PAD(12),
	FIELD_EXPLANATION("camera fields", ""),
	{ _field_struct, "unit camera", &unit_camera_struct },
	{ _field_block, "unit hud interface", &unit_hud_reference_block },
	{ _field_string_id, "enter seat string" },
	FIELD_USELESS_PAD(4),
	{ _field_angle, "yaw minimum" },
	{ _field_angle, "yaw maximum" },
	{ _field_tag_reference, "built-in gunner", &built_in_gunner_reference },
	FIELD_USELESS_PAD(20),
	FIELD_EXPLANATION("entry fields", 
		"note: the entry radius shouldn't exceed 3 world units, \n"
		"as that is as far as the player will search for a vehicle\n"
		"to enter."),
	{ _field_real, "entry radius#how close to the entry marker a unit must be" },
	{ _field_angle, "entry marker cone angle#angle from marker forward the unit must be" },
	{ _field_angle, "entry marker facing angle#angle from unit facing the marker must be" },
	{ _field_real, "maximum relative velocity" },
	FIELD_USELESS_PAD(20),
	{ _field_string_id, "invisible seat region" },
	{ _field_long_integer, "runtime invisible seat region index*" },
	FIELD_TERMINATOR
};

static tag_field_set unit_seat_block_field_sets[] =
{
	TAG_FIELD_SET(unit_seat_fields_v1, 0, unit_seat_convert, sizeof(struct unit_seat_v1)),
	TAG_FIELD_SET(unit_seat_fields_v2, 0, unit_seat_convert, sizeof(struct unit_seat_v2)),
	TAG_FIELD_SET(unit_seat_fields_v3, 0, unit_seat_convert, sizeof(struct unit_seat_v3)),
	TAG_FIELD_SET(unit_seat_fields_v4, 0, NULL, sizeof(struct unit_seat))
};

static TAG_BLOCK_WITH_FIELD_SETS(unit_seat_block, "unit_seat_block", MAXIMUM_SEATS_PER_UNIT_DEFINITION, unit_seat_block_field_sets, unit_seat_postprocess, NULL, NULL, NULL);

static TAG_REFERENCE_DEFINITION(unit_weapon_reference, WEAPON_DEFINITION_TAG);

TAG_BLOCK(unit_weapon_block, MAXIMUM_INITIAL_WEAPONS_PER_UNIT, sizeof(struct unit_initial_weapon), NULL, NULL, NULL)
{
	{ _field_tag_reference, "weapon^", &unit_weapon_reference },
	FIELD_USELESS_PAD(20),
	FIELD_TERMINATOR
};

TAG_BLOCK(powered_seat_block, k_powered_seats_count, sizeof(struct powered_seat_definition), NULL, format_powered_seat, NULL)
{
	FIELD_USELESS_PAD(4),
	{ _field_real, "driver powerup time:seconds" },
	{ _field_real, "driver powerdown time:seconds" },
	FIELD_USELESS_PAD(56),
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(dialogue_reference, DIALOGUE_DEFINITION_TAG);

TAG_BLOCK(dialogue_variant_block, MAXIMUM_DIALOGUE_VARIANTS_PER_UNIT, sizeof(struct dialogue_variant_definition), NULL, format_dialogue_variant, NULL)
{
	{ _field_short_integer, "variant number#variant number to use this dialogue with (must match the suffix in the permutations on the unit's model)" },
	FIELD_PAD(2),
	FIELD_USELESS_PAD(4),
	{ _field_tag_reference, "dialogue", &dialogue_reference },
	FIELD_TERMINATOR
};

TAG_FLAGS(unit_flags, k_unit_definition_flags_count)
{
	"circular aiming",
	"destroyed after dying",
	"half-speed interpolation",
	"fires from camera",
	"entrance inside bounding sphere",
	"doesn't show readied weapon",
	"causes passenger dialogue",
	"resists pings",
	"melee attack is fatal",
	"don't reface during pings",
	"has no aiming",
	"simple creature",
	"impact melee attaches to unit",
	"impact melee dies on shields",
	"cannot open doors automatically",
	"melee attackers cannot attach",
	"not instantly killed by melee",
	"shield sapping",
	"runs around flaming",
	"inconsequential",
	"special cinematic unit",
	"ignored by autoaiming",
	"shields fry infection forms",
	"unused",
	"unused",
	"acts as gunner for parent",
	"controlled by parent gunner",
	"parent's primary weapon",
	"unit has boost"
};

TAG_ENUM(unit_default_team_enum, 16)
{
	"default",
	"player",
	"human",
	"covenant",
	"flood",
	"sentinel",
	"heretic",
	"prophet",
	"unused8",
	"unused9",
	"unused10",
	"unused11",
	"unused12",
	"unused13",
	"unused14",
	"unused15"
};

static tag_field unit_boarding_melee_fields_v1[] =
{
	FIELD_TERMINATOR
};

static tag_field unit_boarding_melee_fields_v2[] =
{
	{ _field_tag_reference, "boarding melee damage", &global_damage_reference },
	{ _field_tag_reference, "boarding melee response", &global_damage_reference },
	{ _field_tag_reference, "landing melee damage", &global_damage_reference },
	{ _field_tag_reference, "flurry melee damage", &global_damage_reference },
	{ _field_tag_reference, "obstacle smash damage", &global_damage_reference },
	FIELD_TERMINATOR
};

static tag_field_set unit_boarding_melee_struct_block_field_sets[] =
{
	TAG_FIELD_SET(unit_boarding_melee_fields_v1, 0, NULL, 0),
	TAG_FIELD_SET(unit_boarding_melee_fields_v2, 0, NULL, sizeof(struct tag_reference)*5)
};

static TAG_BLOCK_WITH_FIELD_SETS(unit_boarding_melee_struct_block, "unit_boarding_melee_struct", 1, unit_boarding_melee_struct_block_field_sets, NULL, NULL, NULL, NULL);

static tag_struct_definition unit_boarding_melee_struct = { "unit_boarding_melee_struct", 'ubms', "", &unit_boarding_melee_struct_block };

static tag_field unit_additional_node_names_v1[] =
{
	FIELD_TERMINATOR
};

static tag_field unit_additional_node_names[] =
{
	{ _field_string_id, "preferred_gun_node#if found, use this gun marker" },
	FIELD_TERMINATOR
};

static tag_field_set unit_additional_node_names_struct_block_field_sets[] =
{
	TAG_FIELD_SET(unit_additional_node_names_v1, 0, NULL, 0),
	TAG_FIELD_SET(unit_additional_node_names, 0, NULL, sizeof(struct s_unit_additional_node_names))
};

static TAG_BLOCK_WITH_FIELD_SETS(unit_additional_node_names_struct_block, "unit_additional_node_names_struct", 1, unit_additional_node_names_struct_block_field_sets, NULL, NULL, NULL, NULL);

static tag_struct_definition unit_additional_node_names_struct = { "unit_additional_node_names_struct", 'uHnd', "", &unit_additional_node_names_struct_block };

static tag_field unit_lipsync_scales_v1[] =
{
	FIELD_TERMINATOR
};

static tag_field unit_lipsync_scales[] =
{
	{ _field_real_fraction, "attack weight" },
	{ _field_real_fraction, "decay weight" },
	FIELD_TERMINATOR
};

static tag_field_set unit_lipsync_scales_struct_block_field_sets[] =
{
	TAG_FIELD_SET(unit_lipsync_scales_v1, 0, NULL, 0),
	TAG_FIELD_SET(unit_lipsync_scales, 0, NULL, sizeof(struct s_unit_lipsync_scales))
};

static TAG_BLOCK_WITH_FIELD_SETS(unit_lipsync_scales_struct_block, "unit_lipsync_scales_struct", 1, unit_lipsync_scales_struct_block_field_sets, NULL, NULL, NULL, NULL);

static tag_struct_definition unit_lipsync_scales_struct = { "unit_lipsync_scales_struct", 'ulYc', "", &unit_lipsync_scales_struct_block };

TAG_STRUCT_HEADERLESS(static, unit_boost_struct, '!@#$', "", 0, sizeof(real)*5)
{
	{ _field_real, "boost peak power" },
	{ _field_real, "boost rise power" },
	{ _field_real, "boost peak time" },
	{ _field_real, "boost fall power" },
	{ _field_real, "dead time" },
	FIELD_TERMINATOR
};

TAG_GROUP(unit, UNIT_DEFINITION_TAG, 3, sizeof(struct _unit_definition), FLAG(_tag_group_can_be_reloaded_bit), OBJECT_DEFINITION_TAG, unit_postprocess)
{
	FIELD_EXPLANATION("$$$ UNIT $$$", ""),
	{ _field_long_flags, "flags", &unit_flags },
	{ _field_enum, "default team", &unit_default_team_enum },
	{ _field_enum, "constant sound volume", &ai_sound_volume_enum },
	FIELD_USELESS_PAD(4),
	{ _field_tag_reference, "integrated light toggle", &global_effect_reference },
	FIELD_USELESS_PAD(8),
	{ _field_angle, "camera field of view:degrees" },
	{ _field_real, "camera stiffness" },
	{ _field_struct, "unit camera", &unit_camera_struct },
	{ _field_struct, "acceleration", &unit_seat_acceleration_struct },
	FIELD_USELESS_PAD(4),
	{ _field_real, "soft ping threshold:[0,1]" },
	{ _field_real, "soft ping interrupt time:seconds" },
	{ _field_real, "hard ping threshold:[0,1]" },
	{ _field_real, "hard ping interrupt time:seconds" },
	{ _field_real, "hard death threshold:[0,1]" },
	{ _field_real, "feign death threshold:[0,1]" },
	{ _field_real, "feign death time:seconds" },
	{ _field_real, "distance of evade anim:world units#this must be set to tell the AI how far it should expect our evade animation to move us" },
	{ _field_real, "distance of dive anim:world units#this must be set to tell the AI how far it should expect our dive animation to move us" },
	FIELD_USELESS_PAD(4),
	{ _field_real, "stunned movement threshold:[0,1]#if we take this much damage in a short space of time we will play our 'stunned movement' animations" },
	{ _field_real, "feign death chance:[0,1]" },
	{ _field_real, "feign repeat chance:[0,1]" },
	{ _field_tag_reference, "spawned turret character#automatically created character when this unit is driven", &built_in_gunner_reference },
	{ _field_short_integer_bounds, "spawned actor count#number of actors which we spawn" },
	{ _field_real, "spawned velocity#velocity at which we throw spawned actors" },
	{ _field_angle, "aiming velocity maximum:degrees per second" },
	{ _field_angle, "aiming acceleration maximum:degrees per second squared" },
	{ _field_real_fraction, "casual aiming modifier:[0,1]" },
	{ _field_angle, "looking velocity maximum:degrees per second" },
	{ _field_angle, "looking acceleration maximum:degrees per second squared" },
	{ _field_string_id, "right_hand_node#where the primary weapon is attached" },
	{ _field_string_id, "left_hand_node#where the seconday weapon is attached (for dual-pistol modes)" },
	{ _field_struct, "more damn nodes", &unit_additional_node_names_struct },
	FIELD_USELESS_PAD(8),
	{ _field_tag_reference, "melee damage", &global_damage_reference },
	{ _field_struct, "your momma", &unit_boarding_melee_struct },
	{ _field_enum, "motion sensor blip size", &global_hud_blip_type_definition },
	FIELD_PAD(2),
	{ _field_block, "postures", &unit_postures_block },
	{ _field_block, "NEW HUD INTERFACES", &unit_hud_reference_block },
	{ _field_block, "dialogue variants", &dialogue_variant_block },
	{ _field_real, "grenade velocity:world units per second" },
	{ _field_enum, "grenade type", &global_grenade_type_enum },
	{ _field_short_integer, "grenade count" },
	FIELD_USELESS_PAD(4),
	{ _field_block, "powered seats", &powered_seat_block },
	{ _field_block, "weapons", &unit_weapon_block },
	{ _field_block, "seats", &unit_seat_block },
	FIELD_EXPLANATION("Boost", ""),
	{ _field_struct, "boost", &unit_boost_struct },
	FIELD_EXPLANATION("Lipsync", ""),
	{ _field_struct, "lipsync", &unit_lipsync_scales_struct },
	FIELD_TERMINATOR
};

#endif // TAG_BUILD

/* ---------- public code */

long unit_definition_get_active_hud_index(unit_definition const *unit_definition, bool in_multiplayer)
{
	long hud_index = NONE;

	return hud_index;
}

long unit_definition_get_seat_active_hud_index(unit_definition const *unit_definition, short seat_index, bool in_multiplayer)
{
	long hud_index = NONE;

	return hud_index;
}

long unit_definition_get_active_new_hud_index(unit_definition const *unit_definition, bool in_multiplayer)
{
	long result = NONE;
	short hud_index = in_multiplayer ? _unit_hud_multiplayer : _unit_hud_default;

	hud_index = (short)MIN(hud_index, unit_definition->unit.new_hud_interfaces.count - 1);
	result = hud_index < 0 ? NONE : TAG_BLOCK_GET_ELEMENT(&unit_definition->unit.new_hud_interfaces, hud_index, unit_hud_reference)->hud.index;

	return result;
}

long unit_definition_get_seat_active_new_hud_index(unit_definition const *unit_definition, short seat_index, bool in_multiplayer)
{
	unit_seat const *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 110, unit_definition)->unit.seats, seat_index, unit_seat);
	long result = NONE;
	short hud_index = in_multiplayer ? _unit_hud_multiplayer : _unit_hud_default;

	match_assert(THIS_FILE, 114, seat);

	hud_index = (short)MIN(hud_index, seat->new_hud_interfaces.count - 1);
	result = hud_index < 0 ? NONE : TAG_BLOCK_GET_ELEMENT(&seat->new_hud_interfaces, hud_index, unit_hud_reference)->hud.index;

	return result;
}

unit_seat *unit_definition_find_seat(unit_definition *definition, string_id seat_label)
{
	long total_seats = definition->unit.seats.count;

	for (long seat_index = 0; seat_index < total_seats; seat_index++)
	{
		unit_seat *this_seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1346, definition)->unit.seats, seat_index, unit_seat);

		if (this_seat->label == seat_label)
		{
			return this_seat;
		}
	}

	return NULL;
}

#ifdef TAG_BUILD

GLOBAL_TAG_ENUM(unit_export_functions, 17)
{
	"driver_seat_power",
	"gunner_seat_power",
	"aiming_change",
	"horizontal_aiming_change",
	"mouth_aperture",
	"integrated_light_power",
	"can_blink",
	"driver_seat_occupied",
	"gunner_seat_occupied",
	"crouch",
	"barrel_spin",
	"weapon_illumination",
	"active_camouflage",
	"boost",
	"unit_open",
	"unit_closed",
	"vertical_thrust"
};

/* ---------- private code */

static wchar_t *format_unit_hud_reference(long tag_index, tag_block *block, long hud_index, wchar_t *string, long string_size)
{
	static char const *unit_hud_type_names[] =
	{
		"default/solo player hud",
		"multiplayer hud"
	};

	if (hud_index >= 0 && hud_index < NUMBEROF(unit_hud_type_names))
	{
		csstrnzcpy(string, c_string_resource(unit_hud_type_names[hud_index]).c_str(), string_size);
	}
	else
	{
		csstrnzcpy(string, c_string_resource(582).c_str(), string_size); /* "BAD" in 2004 */
	}

	return string;
}

static wchar_t *format_unit_camera_track(long tag_index, tag_block *block, long camera_track_index, wchar_t *string, long string_size)
{
	match_assert(THIS_FILE, 191, camera_track_index>=0 && camera_track_index<MAXIMUM_NUMBER_OF_UNIT_CAMERA_TRACKS);

	return csstrnzcpy(string, c_string_resource(unit_camera_track_names[camera_track_index]).c_str(), string_size);
}

void unit_seat_acceleration_postprocess(unit_seat_acceleration *acceleration)
{
	if (acceleration->scale.i > _real_epsilon)
	{
		acceleration->scale.i = 1.0f / acceleration->scale.i;
	}
	else
	{
		acceleration->scale.i = 0.0f;
	}
	if (acceleration->scale.j > _real_epsilon)
	{
		acceleration->scale.j = 1.0f / acceleration->scale.j;
	}
	else
	{
		acceleration->scale.j = 0.0f;
	}
	if (acceleration->scale.k > _real_epsilon)
	{
		acceleration->scale.k = 1.0f / acceleration->scale.k;
	}
	else
	{
		acceleration->scale.k = 0.0f;
	}
}

void unit_seat_acceleration_convert(unit_seat_acceleration *acceleration, real_vector3d const *old_acceleration_scale)
{
	if (old_acceleration_scale->i != 0.0f)
	{
		acceleration->scale.i = 1.0f / old_acceleration_scale->i;
	}
	if (old_acceleration_scale->j != 0.0f)
	{
		acceleration->scale.j = 1.0f / old_acceleration_scale->j;
	}
	if (old_acceleration_scale->k != 0.0f)
	{
		acceleration->scale.k = 1.0f / old_acceleration_scale->k;
	}
	acceleration->action_limit = 0.0f;
	acceleration->attachment_limit = 0.0f;
}

static bool unit_seat_postprocess(long tag_index, void *element, bool for_editing)
{
	unit_seat *seat = (unit_seat *)element;

	if (!for_editing)
	{
		if (seat->entry_marker == _string_id_empty_string || seat->entry_marker == NONE)
		{
			seat->entry_marker = seat->marker_name;
		}
		if (seat->entry_radius == 0.0f)
		{
			seat->entry_radius = 1.0f;
		}
		if (seat->entry_marker_cone_angle == 0.0f)
		{
			seat->entry_marker_cone_angle = _pi;
		}
		if (seat->entry_marker_facing_angle == 0.0f)
		{
			seat->entry_marker_facing_angle = _pi;
		}
		if (seat->entry_maximum_relative_velocity == 0.0f)
		{
			seat->entry_maximum_relative_velocity = 100.0f;
		}

		unit_seat_acceleration_postprocess(&seat->acceleration);
	}

	return true;
}

static wchar_t *format_powered_seat(long tag_index, tag_block *block, long powered_seat_index, wchar_t *string, long string_size)
{
	match_assert(THIS_FILE, 830, powered_seat_index>=0 && powered_seat_index<k_powered_seats_count);

	return csstrnzcpy(string, c_string_resource(powered_seat_names[powered_seat_index]).c_str(), string_size);
}

static wchar_t *format_dialogue_variant(long tag_index, tag_block *block, long dialogue_variant_index, wchar_t *string, long string_size)
{
	match_assert(THIS_FILE, 863, dialogue_variant_index>=0 && dialogue_variant_index<MAXIMUM_DIALOGUE_VARIANTS_PER_UNIT);

	dialogue_variant_definition const *variant = TAG_BLOCK_GET_ELEMENT(block, dialogue_variant_index, dialogue_variant_definition);

	return csstrnzcpy(string, c_string_converter(variant->dialogue_variant.name).get_wide(), string_size);
}

static bool unit_seat_convert(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	bool converted = true;

	if (old_element_size == sizeof(unit_seat_v1))
	{
		unit_seat_v1 *old_seat = (unit_seat_v1 *)old_elements;
		unit_seat *new_seat = (unit_seat *)new_elements;

		new_seat->flags = *(c_flags_no_init<e_unit_seat_flags, unsigned long, NUMBER_OF_UNIT_SEAT_FLAGS> const *)&old_seat->flags;
		*(unit_seat_string_id *)&new_seat->label = old_seat->label;
		*(unit_seat_string_id *)&new_seat->marker_name = old_seat->marker_name;
		new_seat->boarding_grenade_marker = _string_id_empty_string;
		new_seat->ping_scale = 0.0f;
		unit_seat_acceleration_convert(&new_seat->acceleration, &old_seat->acceleration_scale);
		new_seat->scariness = old_seat->scariness;
		new_seat->ai_seat_type = old_seat->ai_seat_type;
		new_seat->boarding_seat = old_seat->boarding_seat;
		new_seat->listener_interpolation_fraction = old_seat->listener_interpolation_fraction;
		new_seat->yaw_rate_min_speed = old_seat->yaw_rate;
		new_seat->yaw_rate_max_speed = old_seat->yaw_rate;
		new_seat->pitch_rate_min_speed = old_seat->pitch_rate;
		new_seat->pitch_rate_max_speed = old_seat->pitch_rate;
		new_seat->max_speed_reference = 1.0f;
		new_seat->min_speed_reference = 0.0f;
		new_seat->speed_exponent = 1.0f;
		new_seat->camera = old_seat->camera;
		tag_block_move(&new_seat->new_hud_interfaces, &old_seat->new_hud_interfaces);
		new_seat->yaw_minimum = old_seat->yaw_minimum;
		new_seat->yaw_maximum = old_seat->yaw_maximum;
		destroy_tag_reference(&old_seat->built_in_actor_reference);
		tag_reference_set(&new_seat->built_in_actor_reference, NONE, "");
	}
	else if (old_element_size == sizeof(unit_seat_v2))
	{
		unit_seat_v2 *old_seat = (unit_seat_v2 *)old_elements;
		unit_seat *new_seat = (unit_seat *)new_elements;

		new_seat->flags = *(c_flags_no_init<e_unit_seat_flags, unsigned long, NUMBER_OF_UNIT_SEAT_FLAGS> const *)&old_seat->flags;
		*(unit_seat_string_id *)&new_seat->label = old_seat->label;
		*(unit_seat_string_id *)&new_seat->marker_name = old_seat->marker_name;
		new_seat->boarding_grenade_marker = _string_id_empty_string;
		new_seat->ping_scale = 0.0f;
		unit_seat_acceleration_convert(&new_seat->acceleration, &old_seat->acceleration_scale);
		new_seat->scariness = old_seat->scariness;
		new_seat->ai_seat_type = old_seat->ai_seat_type;
		new_seat->boarding_seat = old_seat->boarding_seat;
		new_seat->listener_interpolation_fraction = old_seat->listener_interpolation_fraction;
		new_seat->yaw_rate_min_speed = old_seat->yaw_rate_min_speed;
		new_seat->yaw_rate_max_speed = old_seat->yaw_rate_max_speed;
		new_seat->pitch_rate_min_speed = old_seat->pitch_rate_min_speed;
		new_seat->pitch_rate_max_speed = old_seat->pitch_rate_max_speed;
		new_seat->min_speed_reference = 0.0f;
		new_seat->max_speed_reference = old_seat->max_speed_reference;
		new_seat->speed_exponent = old_seat->speed_exponent;
		new_seat->camera = old_seat->camera;
		tag_block_move(&new_seat->new_hud_interfaces, &old_seat->new_hud_interfaces);
		new_seat->yaw_minimum = old_seat->yaw_minimum;
		new_seat->yaw_maximum = old_seat->yaw_maximum;
		destroy_tag_reference(&old_seat->built_in_actor_reference);
		tag_reference_set(&new_seat->built_in_actor_reference, NONE, "");
	}
	else if (old_element_size == sizeof(unit_seat_v3))
	{
		unit_seat_v3 *old_seat = (unit_seat_v3 *)old_elements;
		unit_seat *new_seat = (unit_seat *)new_elements;

		new_seat->flags = *(c_flags_no_init<e_unit_seat_flags, unsigned long, NUMBER_OF_UNIT_SEAT_FLAGS> const *)&old_seat->flags;
		*(unit_seat_string_id *)&new_seat->label = old_seat->label;
		*(unit_seat_string_id *)&new_seat->marker_name = old_seat->marker_name;
		new_seat->entry_marker = old_seat->entry_marker;
		new_seat->ping_scale = 0.0f;
		new_seat->boarding_grenade_marker = _string_id_empty_string;
		new_seat->turnover_time = old_seat->turnover_time;
		unit_seat_acceleration_convert(&new_seat->acceleration, &old_seat->acceleration_scale);
		new_seat->scariness = old_seat->scariness;
		new_seat->ai_seat_type = old_seat->ai_seat_type;
		new_seat->boarding_seat = old_seat->boarding_seat;
		new_seat->listener_interpolation_fraction = old_seat->listener_interpolation_fraction;
		new_seat->yaw_rate_min_speed = old_seat->yaw_rate_min_speed;
		new_seat->yaw_rate_max_speed = old_seat->yaw_rate_max_speed;
		new_seat->pitch_rate_min_speed = old_seat->pitch_rate_min_speed;
		new_seat->pitch_rate_max_speed = old_seat->pitch_rate_max_speed;
		new_seat->min_speed_reference = old_seat->min_speed_reference;
		new_seat->max_speed_reference = old_seat->max_speed_reference;
		new_seat->speed_exponent = old_seat->speed_exponent;
		new_seat->camera = old_seat->camera;
		tag_block_move(&new_seat->new_hud_interfaces, &old_seat->new_hud_interfaces);
		new_seat->yaw_minimum = old_seat->yaw_minimum;
		new_seat->yaw_maximum = old_seat->yaw_maximum;
		destroy_tag_reference(&old_seat->built_in_actor_reference);
		tag_reference_set(&new_seat->built_in_actor_reference, NONE, "");
		new_seat->entry_radius = old_seat->entry_radius;
		new_seat->entry_marker_cone_angle = old_seat->entry_marker_cone_angle;
		new_seat->entry_marker_facing_angle = old_seat->entry_marker_facing_angle;
		new_seat->entry_maximum_relative_velocity = old_seat->entry_maximum_relative_velocity;
	}
	else
	{
		converted = false;
	}

	return converted;
}

static bool unit_postprocess(long tag_index, bool for_editing)
{
	unit_definition *unit_definition = unit_definition_get(tag_index);

	if (!for_editing)
	{
		match_assert(THIS_FILE, 1191, unit_definition);

		if (unit_definition->unit.boost_peak_power > 1.0f
			&& unit_definition->unit.boost_rise_time >= 0.0f
			&& unit_definition->unit.boost_peak_time >= 0.0f
			&& unit_definition->unit.boost_fall_time >= 0.0f
			&& unit_definition->unit.boost_dead_time >= 0.0f
			&& unit_definition->unit.boost_rise_time + unit_definition->unit.boost_peak_time > 0.0f)
		{
			unit_definition->unit.flags.set(_unit_has_boost_bit, true);
		}
		else
		{
			unit_definition->unit.flags.set(_unit_has_boost_bit, false);
		}

		if (unit_definition->unit.camera_field_of_view < k_minimum_camera_field_of_view || unit_definition->unit.camera_field_of_view > k_maximum_camera_field_of_view)
		{
			unit_definition->unit.camera_field_of_view = k_default_horizontal_field_of_view;
		}

		if (unit_definition->object.model.index != NONE)
		{
			s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, unit_definition->object.model.index);

			if (model_definition->render_model.index == NONE || model_definition->animation_graph.index == NONE)
			{
				error(_error_category_objects, _error_silent, "### WARNING unit '%s' does not have both a render model and an animation graph", tag_get_name(tag_index));
			}
		}
		else
		{
			error(_error_category_objects, _error_silent, "### WARNING unit '%s' does not have a model tag", tag_get_name(tag_index));
		}

		real maximum_aiming_velocity = k_maximum_unit_aiming_rate;
		real maximum_aiming_acceleration = k_maximum_unit_aiming_rate;

		if (unit_definition->unit.aiming_velocity_maximum == 0.0f && unit_definition->unit.aiming_acceleration_maximum == 0.0f)
		{
		}
		else if (unit_definition->unit.aiming_velocity_maximum > 0.0f && unit_definition->unit.aiming_velocity_maximum < maximum_aiming_velocity
			&& unit_definition->unit.aiming_acceleration_maximum > 0.0f && unit_definition->unit.aiming_acceleration_maximum < maximum_aiming_acceleration)
		{
		}
		else
		{
			error(_error_category_objects, _error_silent, "### WARNING unit '%s' has invalid aiming velocity/acceleration %f/%f (must be both nonzero or both zero)",
				tag_get_name(tag_index),
				unit_definition->unit.aiming_velocity_maximum,
				unit_definition->unit.aiming_acceleration_maximum);
			unit_definition->unit.aiming_velocity_maximum = 0.0f;
			unit_definition->unit.aiming_acceleration_maximum = 0.0f;
		}

		unit_seat_acceleration_postprocess(&unit_definition->unit.acceleration);

		long driver_seat_index = NONE;
		long open_close_seat_index = NONE;
		long seat_count = unit_definition->unit.seats.count;

		for (long seat_index = 0; seat_index < seat_count; seat_index++)
		{
			unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1266, unit_definition)->unit.seats, seat_index, unit_seat);

			if (seat->flags.test(_unit_seat_driver_bit))
			{
				if (driver_seat_index == NONE)
				{
					driver_seat_index = seat_index;
				}
				else
				{
					error(_error_category_objects, _error_silent, "### WARNING unit '%s' has more than one seat marked as the driver.", tag_get_name(tag_index));
				}
			}

			if (seat->flags.test(_unit_seat_occupant_causes_open_close_bit))
			{
				if (open_close_seat_index == NONE)
				{
					open_close_seat_index = seat_index;
				}
				else
				{
					error(_error_category_objects, _error_silent, "### WARNING unit '%s' has more than one seat marked as open/close controller.", tag_get_name(tag_index));
					seat->flags.set(_unit_seat_occupant_causes_open_close_bit, false);
				}
			}
		}

		for (long seat_index = 0; seat_index < seat_count; seat_index++)
		{
			unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1296, unit_definition)->unit.seats, seat_index, unit_seat);

			if (seat->invisible_seat_region != _string_id_empty_string && unit_definition->object.model.index != NONE)
			{
				s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, unit_definition->object.model.index);
				long region_count = model_definition->runtime_regions.count;
				long region_index;

				for (region_index = 0; region_index < region_count; region_index++)
				{
					s_model_region *region = TAG_BLOCK_GET_ELEMENT(&model_definition->runtime_regions, region_index, s_model_region);

					if (region->name == seat->invisible_seat_region)
					{
						seat->invisible_seat_runtime_region_index = region_index;
						break;
					}
				}

				if (region_index == region_count)
				{
					seat->invisible_seat_runtime_region_index = NONE;
				}
			}
			else
			{
				seat->invisible_seat_runtime_region_index = NONE;
			}
		}

		if (open_close_seat_index == NONE && driver_seat_index != NONE)
		{
			unit_seat *driver_seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1331, unit_definition)->unit.seats, driver_seat_index, unit_seat);

			driver_seat->flags.set(_unit_seat_occupant_causes_open_close_bit, true);
		}
	}

	return true;
}

#endif // TAG_BUILD
