/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "creatures/creatures.h"
#include "devices/device_controls.h"
#include "devices/device_light_fixtures.h"
#include "devices/device_machines.h"
#include "devices/devices.h"
#include "items/equipment.h"
#include "items/weapon_scenario_definitions.h"
#include "objects/crate_definitions.h"
#include "objects/crates.h"
#include "objects/light_definitions.h"
#include "objects/object_scenario_definitions.h"
#include "objects/objects.h"
#include "objects/scenery_definitions.h"
#include "scenario/scenario.h"
#include "scenario/scenario_lights.h"
#include "scenario/scenario_object_definitions.h"
#include "sound/sound_scenery.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "toolbox/tag_helpers.h"
#include "units/bipeds.h"
#include "units/units.h"
#include "units/vehicles.h"

#include <float.h>
#include <string.h>

#include "architect/h2alang/h2alang.h"

#ifdef TAG_BUILD

/* ---------- constants */

#define THIS_FILE "..\\scenario\\scenario_object_definitions.cpp"

enum
{
	MAXIMUM_STRUCTURE_BSPS_PER_SCENARIO = 16,
	MAXIMUM_SCENARIO_OBJECT_PALETTE_ENTRIES_PER_BLOCK = 256,
	MAXIMUM_SCENERY_DATUMS_PER_SCENARIO = 2000,
	MAXIMUM_CRATE_DATUMS_PER_SCENARIO = 1024,
	MAXIMUM_CREATURE_DATUMS_PER_SCENARIO = 128,
	MAXIMUM_EQUIPMENT_DATUMS_PER_SCENARIO = 256,
	MAXIMUM_WEAPON_DATUMS_PER_SCENARIO = 128,
	MAXIMUM_BIPED_DATUMS_PER_SCENARIO = 128,
	MAXIMUM_VEHICLE_DATUMS_PER_SCENARIO = 256,
	MAXIMUM_DEVICE_GROUPS_PER_SCENARIO = 128,
	MAXIMUM_MACHINE_DATUMS_PER_SCENARIO = 400,
	MAXIMUM_CONTROL_DATUMS_PER_SCENARIO = 100,
	MAXIMUM_LIGHT_FIXTURE_DATUMS_PER_SCENARIO = 500,
	MAXIMUM_SOUND_SCENERY_DATUMS_PER_SCENARIO = 256,
	MAXIMUM_LIGHTS_PER_SCENARIO = 500
};

/* s_scenario_scenery_datum_v3.lightmapping_policy */
enum
{
	_old_scenario_scenery_lightmapping_dynamic = 0,
	_old_scenario_scenery_lightmapping_per_object,
	_old_scenario_scenery_lightmapping_per_vertex,
	_old_scenario_scenery_lightmapping_per_pixel
};

/* s_scenario_scenery_datum.lightmapping_policy */
enum
{
	_scenario_scenery_lightmapping_tag_default = 0,
	_scenario_scenery_lightmapping_dynamic,
	_scenario_scenery_lightmapping_per_vertex
};

/* ---------- types */

/* Every kind of object in the first version of the scenario starts like this. */
struct s_old_scenario_object_datum
{
	short palette_entry_index;
	short name_index;
	word placement_flags;
	short variant_number;
	real_point3d position;
	real_euler_angles3d rotation;
	word on_bsp_flags;
	word misc_flags;
	long environment_object_index;
};

struct s_old_scenario_object_permutation
{
	unsigned long change_colors[4];
	unsigned long unused1[4];
};

struct s_old_scenario_unit_datum
{
	real body_vitality;
	unsigned long flags;
	unsigned long unused[2];
};

struct s_old_scenario_device_datum
{
	short power_group_index;
	short position_group_index;
	unsigned long flags;
};

struct s_scenario_scenery_datum_v3
{
	word pathfinding_flags;
	short pathfinding_object_index;
	long object_index;
	short pathfinding_policy;
	short lightmapping_policy;
};

struct s_scenario_machine_datum_v2
{
	unsigned long flags;
	long unused[3];
	short pathfinding_object_index;
	word pad;
};

struct s_scenario_scenery_v3
{
	s_scenario_object_header header;
	s_scenario_object_datum object;
	s_scenario_object_permutation permutation;
	s_scenario_scenery_datum_v3 scenery;
};

struct s_scenario_machine_v2
{
	s_scenario_object_header header;
	s_scenario_object_datum object;
	s_scenario_device_datum device;
	s_scenario_machine_datum_v2 machine;
};

struct s_old_scenario_scenery_datum
{
	s_old_scenario_object_datum object;
	s_old_scenario_object_permutation permutation;
	s_scenario_scenery_datum_v3 scenery;
};

struct s_old_scenario_equipment_datum
{
	s_old_scenario_object_datum object;
};

struct s_old_scenario_weapon_datum
{
	s_old_scenario_object_datum object;
	s_old_scenario_object_permutation permutation;
	short rounds_total;
	short rounds_loaded;
	word flags;
	word pad;
	unsigned long unused[3];
};

struct s_old_scenario_biped_datum
{
	s_old_scenario_object_datum object;
	s_old_scenario_object_permutation permutation;
	s_old_scenario_unit_datum unit;
	unsigned long unused[8];
};

struct s_old_scenario_vehicle_datum
{
	s_old_scenario_object_datum object;
	s_old_scenario_object_permutation permutation;
	s_old_scenario_unit_datum unit;
	unsigned long unused[8];
};

struct s_old_scenario_machine_datum
{
	s_old_scenario_object_datum object;
	s_old_scenario_device_datum device;
	unsigned long flags;
	unsigned long unused[3];
};

struct s_old_scenario_control_datum
{
	s_old_scenario_object_datum object;
	s_old_scenario_device_datum device;
	unsigned long flags;
	short hud_override_string_list_index;
	word pad;
	unsigned long unused[2];
};

struct s_old_scenario_light_fixture_datum
{
	s_old_scenario_object_datum object;
	s_old_scenario_device_datum device;
	s_scenario_light_fixture_datum light_fixture;
	unsigned long unused[4];
};

struct s_old_scenario_sound_scenery_datum
{
	s_old_scenario_object_datum object;
};

struct s_old_scenario_light_datum
{
	short type;
	word flags;
	word lightmap_type;
	word lightmap_flags;
	real lightmap_half_life;
	real lightmap_light_scale;
	unsigned long unused0[29];
	real_point3d target_point;
	real width;
	real height_scale;
	real field_of_view;
	real near_distance;
	real falloff_distance;
	real cutoff_distance;
	unsigned long unused1[32];
};

struct s_old_scenario_light
{
	s_old_scenario_object_datum object;
	s_old_scenario_light_datum light;
};

/* ---------- prototypes */

static tag_block *runtime_scenery_object_search(long tag_index, tag_field const *field, void const *block_index_reference, void const *parent_element_address);
static bool runtime_scenery_object_match(tag_field const *field, tag_block_definition const *block_definition);
static void scenario_object_identifier_update(e_object_type object_type, s_scenario_object_datum *new_object);
static bool scenario_object_datum_update(unsigned long version, tag_field const *old_fields, long old_count, long old_size, void *old_address, tag_field const *new_fields, long new_count, long new_size, void *new_address);
static bool scenario_scenery_update_from_v3(unsigned long version, tag_field const *old_fields, long old_count, long old_size, void *old_address, tag_field const *new_fields, long new_count, long new_size, void *new_address);
static bool scenario_machine_update_from_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_size, void *old_address, tag_field const *new_fields, long new_count, long new_size, void *new_address);
static wchar_t *scenario_object_format_proc(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size);

/* ---------- templates */

template<typename t_old_type, typename t_new_type>
bool scenario_object_translate(t_old_type *old_type, t_new_type *new_type)
{
	/* an original bug: the source and the destination are exchanged, the new element stays empty */
	csmemcpy(old_type, new_type, sizeof(t_new_type));

	return true;
}

/* Converts the elements of a block from one version of its fields to the next. */
template<typename t_old_type, typename t_new_type, unsigned long k_old_version, unsigned long k_new_version>
class c_tag_field_set_translator
{
public:
	static bool load_old_type(unsigned long version, tag_field const *old_fields, long old_count, long old_size, void *old_address, tag_field const *new_fields, long new_count, long new_size, void *new_address)
	{
		match_assert(THIS_FILE, 149, old_count==new_count);
		match_assert(THIS_FILE, 150, old_count==1);

		if (version != k_old_version)
		{
			match_halt(THIS_FILE, 155);
			return false;
		}

		if (old_size != sizeof(t_old_type))
		{
			match_halt(THIS_FILE, 162);
			return false;
		}

		if (new_size != sizeof(t_new_type))
		{
			match_halt(THIS_FILE, 169);
			return false;
		}

		return scenario_object_translate((t_old_type *)old_address, (t_new_type *)new_address);
	}
};

/* The same, and the identifier of the object is made from the older one. */
template<typename t_old_type, typename t_new_type, unsigned long k_old_version, long k_object_type>
class c_scenario_object_id_translator
{
public:
	static bool load_old_type(unsigned long version, tag_field const *old_fields, long old_count, long old_size, void *old_address, tag_field const *new_fields, long new_count, long new_size, void *new_address)
	{
		match_assert(THIS_FILE, 181, old_count==new_count);
		match_assert(THIS_FILE, 182, old_count==1);

		if (version != k_old_version)
		{
			match_halt(THIS_FILE, 187);
			return false;
		}

		if (old_size != sizeof(t_old_type))
		{
			match_halt(THIS_FILE, 193);
			return false;
		}

		if (new_size != sizeof(t_new_type))
		{
			match_halt(THIS_FILE, 200);
			return false;
		}

		t_old_type *old_object = (t_old_type *)old_address;
		t_new_type *new_object = (t_new_type *)new_address;

		scenario_object_identifier_update((e_object_type)k_object_type, &old_object->object);

		return scenario_object_translate(old_object, new_object);
	}
};

typedef c_tag_field_set_translator<s_old_scenario_scenery_datum, s_scenario_scenery, 0, 1> c_scenario_scenery_translator;
typedef c_tag_field_set_translator<s_scenario_scenery_v3, s_scenario_scenery, 1, 2> c_scenario_scenery_v2_translator;
typedef c_scenario_object_id_translator<s_scenario_scenery_v3, s_scenario_scenery, 2, _object_type_scenery> c_scenario_scenery_object_id_translator;
typedef c_tag_field_set_translator<s_old_scenario_machine_datum, s_scenario_machine, 0, 1> c_scenario_machine_translator;
typedef c_scenario_object_id_translator<s_scenario_machine_v2, s_scenario_machine, 1, _object_type_machine> c_scenario_machine_object_id_translator;
typedef c_tag_field_set_translator<s_old_scenario_equipment_datum, s_scenario_equipment, 0, 1> c_scenario_equipment_translator;
typedef c_scenario_object_id_translator<s_scenario_equipment, s_scenario_equipment, 1, _object_type_equipment> c_scenario_equipment_object_id_translator;
typedef c_tag_field_set_translator<s_old_scenario_weapon_datum, s_scenario_weapon, 0, 1> c_scenario_weapon_translator;
typedef c_scenario_object_id_translator<s_scenario_weapon, s_scenario_weapon, 1, _object_type_weapon> c_scenario_weapon_object_id_translator;
typedef c_tag_field_set_translator<s_old_scenario_biped_datum, s_scenario_biped, 0, 1> c_scenario_biped_translator;
typedef c_scenario_object_id_translator<s_scenario_biped, s_scenario_biped, 1, _object_type_biped> c_scenario_biped_object_id_translator;
typedef c_tag_field_set_translator<s_old_scenario_vehicle_datum, s_scenario_vehicle, 0, 1> c_scenario_vehicle_translator;
typedef c_scenario_object_id_translator<s_scenario_vehicle, s_scenario_vehicle, 1, _object_type_vehicle> c_scenario_vehicle_object_id_translator;
typedef c_tag_field_set_translator<s_old_scenario_control_datum, s_scenario_control, 0, 1> c_scenario_control_translator;
typedef c_scenario_object_id_translator<s_scenario_control, s_scenario_control, 1, _object_type_control> c_scenario_control_object_id_translator;
typedef c_tag_field_set_translator<s_old_scenario_light_fixture_datum, s_scenario_light_fixture, 0, 1> c_scenario_light_fixture_translator;
typedef c_scenario_object_id_translator<s_scenario_light_fixture, s_scenario_light_fixture, 1, _object_type_light_fixture> c_scenario_light_fixture_object_id_translator;
typedef c_tag_field_set_translator<s_old_scenario_sound_scenery_datum, s_scenario_sound_scenery, 0, 1> c_scenario_sound_scenery_translator;
typedef c_scenario_object_id_translator<s_scenario_sound_scenery, s_scenario_sound_scenery, 1, _object_type_sound_scenery> c_scenario_sound_scenery_object_id_translator;
typedef c_tag_field_set_translator<s_old_scenario_light, s_scenario_light, 0, 1> c_scenario_light_translator;
typedef c_scenario_object_id_translator<s_scenario_light, s_scenario_light, 1, NONE> c_scenario_light_object_id_translator;

/* ---------- macros */

/* A number that is not one is replaced by 0. An original bug: `success` gets lost when the number is good. */
#define SCENARIO_COPY_VALID_REAL(new_value, old_value) \
	if (valid_real(old_value)) \
	{ \
		new_value = old_value; \
		success = false; \
	} \
	else \
	{ \
		new_value = 0.0f; \
	}

/* 0xC1000011 is what c_flags_no_init::set_unsafe raises */
#define SCENARIO_INVALID_FLAGS_EXCEPTION 0xC1000011

#define SCENARIO_CLEAR_POINT3D(point) (point).x = 0.0f; (point).y = 0.0f; (point).z = 0.0f

#define SCENARIO_COPY_REAL_SAFELY(new_value, old_value, clear) \
	__try \
	{ \
		new_value = old_value; \
	} \
	__except (GetExceptionCode() == EXCEPTION_FLT_INVALID_OPERATION) \
	{ \
		_clearfp(); \
		clear; \
		error(_error_silent, "FLT_INVALID_OPERATION: %s = %s", #new_value, #old_value); \
		success = false; \
	}

/* ---------- templates */

template<typename t_new_type, typename t_old_type, long k_object_type>
void scenario_object_copy(t_new_type *new_object, t_old_type *old_object)
{
	new_object->header.palette_entry_index = old_object->object.palette_entry_index;
	new_object->header.name_index = old_object->object.name_index;
	if (new_object->object.placement_flags.valid_flags(old_object->object.placement_flags))
	{
		new_object->object.placement_flags.set_unsafe(old_object->object.placement_flags);
	}
	new_object->object.position = old_object->object.position;
	new_object->object.rotation = old_object->object.rotation;
	new_object->object.manual_bsp_flags = 0;

	/* a light is not an object and has no identifier */
	if (k_object_type != NONE)
	{
		new_object->object.object_identifier.create_legacy((e_object_type)k_object_type, old_object->object.environment_object_index);
	}
}

template<typename t_new_type, typename t_old_type, long k_object_type>
void scenario_object_with_permutation_copy(t_new_type *new_object, t_old_type *old_object)
{
	scenario_object_copy<t_new_type, t_old_type, k_object_type>(new_object, old_object);
	csmemcpy(new_object->permutation.change_colors, old_object->permutation.change_colors, sizeof(old_object->permutation.change_colors));
}

template<typename t_new_type, typename t_old_type, long k_object_type>
bool scenario_unit_copy(t_new_type *new_object, t_old_type *old_object)
{
	scenario_object_with_permutation_copy<t_new_type, t_old_type, k_object_type>(new_object, old_object);

	bool success = true;

	SCENARIO_COPY_VALID_REAL(new_object->unit.body_vitality, old_object->unit.body_vitality);
	new_object->unit.flags = old_object->unit.flags;

	return success;
}

template<typename t_new_type, typename t_old_type, long k_object_type>
void scenario_device_copy(t_new_type *new_object, t_old_type *old_object)
{
	scenario_object_copy<t_new_type, t_old_type, k_object_type>(new_object, old_object);
	new_object->device.power_group_index = old_object->device.power_group_index;
	new_object->device.position_group_index = old_object->device.position_group_index;
	new_object->device.flags = old_object->device.flags;
}

/* ---------- globals */

extern enum_definition light_type_enum;

extern tag_block_definition dont_use_me_scenario_environment_object_block;
extern tag_block_definition g_scenario_editor_folder_block;
extern tag_block_definition scenario_object_names_block;
extern tag_block_definition scenario_structure_bsp_reference_block;

static s_block_index_custom_search_definition runtime_scenery_object_search_definition = { runtime_scenery_object_search, runtime_scenery_object_match };

GLOBAL_TAG_BLOCK(pathfinding_object_index_list_block, MAXIMUM_STRUCTURE_BSPS_PER_SCENARIO, sizeof(struct pathfinding_object_index_list), NULL, NULL, NULL)
{
	{ _field_short_integer, "bsp index" },
	{ _field_short_integer, "pathfinding object index" },
	FIELD_TERMINATOR
};

TAG_FLAGS(scenario_object_placement_flags_definition, 9)
{
	"not automatically",
	"unused",
	"unused",
	"unused",
	"lock type to env. object",
	"lock transform to env. object",
	"never placed",
	"lock name to env. object",
	"create at rest"
};

TAG_FLAGS(scenario_object_mirrored_flags_definition, 1)
{
	"mirrored"
};

TAG_FLAGS(scenario_object_change_color_flags_definition, 4)
{
	"primary",
	"secondary",
	"tertiary",
	"quaternary"
};

TAG_ENUM(scenario_object_type_enum_definition, 13)
{
	"biped",
	"vehicle",
	"weapon",
	"equipment",
	"garbage",
	"projectile",
	"scenery",
	"machine",
	"control",
	"light_fixture",
	"sound_scenery",
	"crate",
	"creature"
};

TAG_ENUM(scenario_object_source_enum_definition, 4)
{
	"structure",
	"editor",
	"dynamic",
	"legacy"
};

TAG_ENUM(scenario_object_bsp_policy_enum_definition, 3)
{
	"default",
	"always placed",
	"manual bsp placement"
};

GLOBAL_TAG_STRUCT(scenario_object_id_struct, 'obj#', "", sizeof(c_object_identifier))
{
	{ _field_long_integer, "unique id*", NULL, 'obj#' },
	{ _field_short_block_index, "origin bsp index*", &scenario_structure_bsp_reference_block, 'obj#' },
	{ _field_char_enum, "type*", &scenario_object_type_enum_definition, 'obj#' },
	{ _field_char_enum, "source*", &scenario_object_source_enum_definition, 'obj#' },
	FIELD_TERMINATOR
};

static tag_field g_new_scenario_object_datum_fields[] =
{
	FIELD_CUSTOM('obed'),
	{ _field_long_flags, "placement flags", &scenario_object_placement_flags_definition },
	{ _field_real_point3d, "position", NULL, 'poin' },
	{ _field_real_euler_angles3d, "rotation", NULL, 'orie' },
	{ _field_real, "scale", NULL, 'scal' },
	{ _field_word_flags, "", &scenario_object_mirrored_flags_definition },
	{ _field_word_block_flags, "manual bsp flags*", &scenario_structure_bsp_reference_block, 'mbsp' },
	{ _field_struct, "object id", &scenario_object_id_struct },
	{ _field_char_enum, "bsp policy", &scenario_object_bsp_policy_enum_definition, 'enum' },
	FIELD_PAD(1),
	{ _field_short_block_index, "", &g_scenario_editor_folder_block, 'ugly' },
	FIELD_TERMINATOR
};

static tag_field_set scenario_object_datum_struct_block_field_sets[] =
{
	TAG_FIELD_SET(g_new_scenario_object_datum_fields, 0, scenario_object_datum_update, sizeof(s_scenario_object_datum)),
	TAG_FIELD_SET(g_new_scenario_object_datum_fields, 0, NULL, sizeof(s_scenario_object_datum))
};

static TAG_BLOCK_WITH_FIELD_SETS(scenario_object_datum_struct_block, "scenario_object_datum_struct", 1, scenario_object_datum_struct_block_field_sets, NULL, NULL, NULL, NULL);

static tag_struct_definition scenario_object_datum_struct = { "scenario_object_datum_struct", 'sobj', "", &scenario_object_datum_struct_block };

TAG_STRUCT(scenario_object_permutation_struct, 'sper', "", sizeof(s_scenario_object_permutation))
{
	{ _field_string_id, "variant name", NULL, 'vari' },
	{ _field_long_flags, "active change colors", &scenario_object_change_color_flags_definition },
	{ _field_rgb_color, "primary color" },
	{ _field_rgb_color, "secondary color" },
	{ _field_rgb_color, "tertiary color" },
	{ _field_rgb_color, "quaternary color" },
	FIELD_USELESS_PAD(16),
	FIELD_TERMINATOR
};

TAG_FLAGS(scenario_scenery_pathfinding_flags_definition, 2)
{
	"DEPRECATED",
	"DEPRECATED"
};

TAG_ENUM(scenario_scenery_pathfinding_policy_enum_definition, 5)
{
	"Tag Default",
	"Pathfinding DYNAMIC",
	"Pathfinding CUT-OUT",
	"Pathfinding STATIC",
	"Pathfinding NONE"
};

TAG_ENUM(old_scenario_scenery_lightmapping_policy_enum_definition, 4)
{
	"dynamic",
	"per-object (not implemented)",
	"per-vertex",
	"per-pixel"
};

TAG_ENUM(scenario_scenery_lightmapping_policy_enum_definition, 3)
{
	"Tag Default",
	"Dynamic",
	"Per-Vertex"
};

static TAG_REFERENCE_DEFINITION(scenario_scenery_palette_reference, SCENERY_DEFINITION_TAG);

GLOBAL_TAG_BLOCK(scenario_scenery_palette_block, MAXIMUM_SCENARIO_OBJECT_PALETTE_ENTRIES_PER_BLOCK, sizeof(struct scenario_object_palette_entry), NULL, NULL, NULL)
{
	{ _field_tag_reference, "name^", &scenario_scenery_palette_reference },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

TAG_STRUCT(scenario_scenery_datum_struct_v2, 'ssct', "", sizeof(s_scenario_scenery_datum_v3))
{
	{ _field_word_flags, "Pathfinding flags", &scenario_scenery_pathfinding_flags_definition },
	{ _field_short_integer, "Pathfinding object index" },
	{ _field_long_block_index_custom_search, "Runtime scenery object", &runtime_scenery_object_search_definition },
	{ _field_enum, "Pathfinding policy", &scenario_scenery_pathfinding_policy_enum_definition },
	{ _field_enum, "Lightmapping policy", &old_scenario_scenery_lightmapping_policy_enum_definition },
	FIELD_TERMINATOR
};

TAG_STRUCT(scenario_scenery_datum_struct_v3, 'sct2', "", sizeof(s_scenario_scenery_datum_v3))
{
	{ _field_word_flags, "", &scenario_scenery_pathfinding_flags_definition },
	{ _field_short_integer, "Pathfinding object index" },
	FIELD_PAD(4),
	FIELD_CUSTOM('path'),
	{ _field_enum, "Pathfinding policy", &scenario_scenery_pathfinding_policy_enum_definition },
	{ _field_enum, "Lightmapping policy", &scenario_scenery_lightmapping_policy_enum_definition },
	FIELD_TERMINATOR
};

TAG_FLAGS(scenario_scenery_game_engine_flags_definition, 7)
{
	"ctf",
	"slayer",
	"oddball",
	"king",
	"juggernaut",
	"territories",
	"assault"
};

TAG_STRUCT(scenario_scenery_datum_struct_v4, 'sct3', "", sizeof(s_scenario_scenery_datum))
{
	FIELD_CUSTOM('path'),
	{ _field_enum, "Pathfinding policy", &scenario_scenery_pathfinding_policy_enum_definition },
	{ _field_enum, "Lightmapping policy", &scenario_scenery_lightmapping_policy_enum_definition },
	{ _field_block, "pathfinding references*", &pathfinding_object_index_list_block },
	FIELD_PAD(2),
	{ _field_word_flags, "valid multiplayer games", &scenario_scenery_game_engine_flags_definition },
	FIELD_TERMINATOR
};

static tag_field scenario_scenery_fields_v1[] =
{
	{ _field_short_block_index, "type", &scenario_scenery_palette_block, 'type' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_word_flags, "not placed", &scenario_object_placement_flags_definition },
	{ _field_short_integer, "desired permutation#if non-zero, will try to use model permutations with names that end in that number, e.g. 7 would pick \"body-7\" and \"head-7\"" },
	{ _field_real_point3d, "position", NULL, 'poin' },
	{ _field_real_euler_angles3d, "rotation", NULL, 'orie' },
	FIELD_PAD(4),
	{ _field_long_block_index, "environment object reference*", &dont_use_me_scenario_environment_object_block },
	FIELD_PAD(16),
	FIELD_PAD(16),
	{ _field_word_flags, "Pathfinding flags", &scenario_scenery_pathfinding_flags_definition },
	{ _field_short_integer, "Pathfinding object index" },
	{ _field_long_integer, "Runtime scenery object" },
	{ _field_enum, "Pathfinding policy", &scenario_scenery_pathfinding_policy_enum_definition },
	{ _field_enum, "Lightmapping policy", &old_scenario_scenery_lightmapping_policy_enum_definition },
	FIELD_TERMINATOR
};

static tag_field scenario_scenery_fields_v2[] =
{
	{ _field_custom, NULL, (void *)-1, 'filt' },
	{ _field_short_block_index, "type", &scenario_scenery_palette_block, 'type' },
	{ _field_custom, NULL, (void *)-2, 'filt' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_struct, "object data", &scenario_object_datum_struct },
	{ _field_struct, "permutation data", &scenario_object_permutation_struct },
	{ _field_struct, "scenery data", &scenario_scenery_datum_struct_v2 },
	FIELD_TERMINATOR
};

static tag_field scenario_scenery_fields_v3[] =
{
	{ _field_custom, NULL, (void *)-1, 'filt' },
	{ _field_short_block_index, "type", &scenario_scenery_palette_block, 'type' },
	{ _field_custom, NULL, (void *)-2, 'filt' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_struct, "object data", &scenario_object_datum_struct },
	{ _field_struct, "permutation data", &scenario_object_permutation_struct },
	{ _field_struct, "scenery data", &scenario_scenery_datum_struct_v3 },
	FIELD_TERMINATOR
};

static tag_field scenario_scenery_fields_v4[] =
{
	{ _field_custom, NULL, (void *)-1, 'filt' },
	{ _field_short_block_index, "type", &scenario_scenery_palette_block, 'type' },
	{ _field_custom, NULL, (void *)-2, 'filt' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_struct, "object data", &scenario_object_datum_struct },
	{ _field_struct, "permutation data", &scenario_object_permutation_struct },
	{ _field_struct, "scenery data", &scenario_scenery_datum_struct_v4 },
	FIELD_TERMINATOR
};

static tag_field_set scenario_scenery_block_field_sets[] =
{
	TAG_FIELD_SET(scenario_scenery_fields_v1, 0, c_scenario_scenery_translator::load_old_type, sizeof(s_old_scenario_scenery_datum)),
	TAG_FIELD_SET(scenario_scenery_fields_v2, 0, c_scenario_scenery_v2_translator::load_old_type, sizeof(s_scenario_scenery_v3)),
	TAG_FIELD_SET(scenario_scenery_fields_v3, 0, c_scenario_scenery_object_id_translator::load_old_type, sizeof(s_scenario_scenery_v3)),
	TAG_FIELD_SET(scenario_scenery_fields_v3, 0, scenario_scenery_update_from_v3, sizeof(s_scenario_scenery_v3)),
	TAG_FIELD_SET(scenario_scenery_fields_v4, 0, NULL, sizeof(s_scenario_scenery))
};

TAG_BLOCK_WITH_FIELD_SETS(scenario_scenery_block, "scenario_scenery_block", MAXIMUM_SCENERY_DATUMS_PER_SCENARIO, scenario_scenery_block_field_sets, NULL, scenario_object_format_proc, NULL, NULL);

static TAG_REFERENCE_DEFINITION(scenario_crate_palette_reference, CRATE_DEFINITION_TAG);

GLOBAL_TAG_BLOCK(scenario_crate_palette_block, MAXIMUM_SCENARIO_OBJECT_PALETTE_ENTRIES_PER_BLOCK, sizeof(struct scenario_object_palette_entry), NULL, NULL, NULL)
{
	{ _field_tag_reference, "name^", &scenario_crate_palette_reference },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

TAG_STRUCT(scenario_crate_datum_struct, 'sblk', "", 0)
{
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(scenario_crate_block, MAXIMUM_CRATE_DATUMS_PER_SCENARIO, sizeof(s_scenario_crate), NULL, NULL, NULL)
{
	{ _field_custom, NULL, (void *)-1, 'filt' },
	{ _field_short_block_index, "type", &scenario_crate_palette_block, 'type' },
	{ _field_custom, NULL, (void *)-2, 'filt' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_struct, "object data", &scenario_object_datum_struct },
	{ _field_struct, "permutation data", &scenario_object_permutation_struct },
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(scenario_creature_palette_reference, CREATURE_DEFINITION_TAG);

GLOBAL_TAG_BLOCK(scenario_creature_palette_block, MAXIMUM_SCENARIO_OBJECT_PALETTE_ENTRIES_PER_BLOCK, sizeof(struct scenario_object_palette_entry), NULL, NULL, NULL)
{
	{ _field_tag_reference, "name^", &scenario_creature_palette_reference },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

TAG_STRUCT(scenario_creature_datum_struct, 'sblk', "", 0)
{
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(scenario_creature_block, MAXIMUM_CREATURE_DATUMS_PER_SCENARIO, sizeof(s_scenario_creature), NULL, NULL, NULL)
{
	{ _field_custom, NULL, (void *)-1, 'filt' },
	{ _field_short_block_index, "type", &scenario_creature_palette_block, 'type' },
	{ _field_custom, NULL, (void *)-2, 'filt' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_struct, "object data", &scenario_object_datum_struct },
	FIELD_TERMINATOR
};

TAG_FLAGS(scenario_equipment_flags_definition, 3)
{
	"initially at rest (doesn't fall)",
	"obsolete",
	"does accelerate (moves due to explosions)"
};

static TAG_REFERENCE_DEFINITION(scenario_equipment_palette_reference, EQUIPMENT_DEFINITION_TAG);

GLOBAL_TAG_BLOCK(scenario_equipment_palette_block, MAXIMUM_SCENARIO_OBJECT_PALETTE_ENTRIES_PER_BLOCK, sizeof(struct scenario_object_palette_entry), NULL, NULL, NULL)
{
	{ _field_tag_reference, "name^", &scenario_equipment_palette_reference },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

TAG_STRUCT(scenario_equipment_datum_struct, 'seqt', "", sizeof(s_scenario_equipment_datum))
{
	{ _field_long_flags, "equipment flags", &scenario_equipment_flags_definition },
	FIELD_TERMINATOR
};

static tag_field scenario_equipment_fields_v1[] =
{
	{ _field_short_block_index, "type", &scenario_equipment_palette_block, 'type' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_word_flags, "not placed", &scenario_object_placement_flags_definition },
	{ _field_short_integer, "desired permutation#if non-zero, will try to use model permutations with names that end in that number, e.g. 7 would pick \"body-7\" and \"head-7\"" },
	{ _field_real_point3d, "position", NULL, 'poin' },
	{ _field_real_euler_angles3d, "rotation", NULL, 'orie' },
	FIELD_PAD(4),
	{ _field_long_block_index, "environment object reference*", &dont_use_me_scenario_environment_object_block },
	FIELD_TERMINATOR
};

static tag_field scenario_equipment_fields_v2[] =
{
	{ _field_custom, NULL, (void *)-1, 'filt' },
	{ _field_short_block_index, "type", &scenario_equipment_palette_block, 'type' },
	{ _field_custom, NULL, (void *)-2, 'filt' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_struct, "object data", &scenario_object_datum_struct },
	{ _field_struct, "equipment data", &scenario_equipment_datum_struct },
	FIELD_TERMINATOR
};

static tag_field_set scenario_equipment_block_field_sets[] =
{
	TAG_FIELD_SET(scenario_equipment_fields_v1, 0, c_scenario_equipment_translator::load_old_type, sizeof(s_old_scenario_equipment_datum)),
	TAG_FIELD_SET(scenario_equipment_fields_v2, 0, c_scenario_equipment_object_id_translator::load_old_type, sizeof(s_scenario_equipment)),
	TAG_FIELD_SET(scenario_equipment_fields_v2, 0, NULL, sizeof(s_scenario_equipment))
};

TAG_BLOCK_WITH_FIELD_SETS(scenario_equipment_block, "scenario_equipment_block", MAXIMUM_EQUIPMENT_DATUMS_PER_SCENARIO, scenario_equipment_block_field_sets, NULL, scenario_object_format_proc, NULL, NULL);

TAG_FLAGS(scenario_weapon_flags_definition, 3)
{
	"initially at rest (doesn't fall)",
	"obsolete",
	"does accelerate (moves due to explosions)"
};

static TAG_REFERENCE_DEFINITION(scenario_weapon_palette_reference, WEAPON_DEFINITION_TAG);

GLOBAL_TAG_BLOCK(scenario_weapon_palette_block, MAXIMUM_SCENARIO_OBJECT_PALETTE_ENTRIES_PER_BLOCK, sizeof(struct scenario_object_palette_entry), NULL, NULL, NULL)
{
	{ _field_tag_reference, "name^", &scenario_weapon_palette_reference },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

TAG_STRUCT(scenario_weapon_datum_struct, 'swpt', "", sizeof(s_scenario_weapon_datum))
{
	{ _field_short_integer, "rounds left" },
	{ _field_short_integer, "rounds loaded" },
	{ _field_long_flags, "flags", &scenario_weapon_flags_definition },
	FIELD_TERMINATOR
};

static tag_field scenario_weapon_fields_v1[] =
{
	{ _field_short_block_index, "type", &scenario_weapon_palette_block, 'type' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_word_flags, "not placed", &scenario_object_placement_flags_definition },
	{ _field_short_integer, "desired permutation#if non-zero, will try to use model permutations with names that end in that number, e.g. 7 would pick \"body-7\" and \"head-7\"" },
	{ _field_real_point3d, "position", NULL, 'poin' },
	{ _field_real_euler_angles3d, "rotation", NULL, 'orie' },
	FIELD_PAD(4),
	{ _field_long_block_index, "environment object reference*", &dont_use_me_scenario_environment_object_block },
	FIELD_PAD(16),
	FIELD_PAD(16),
	{ _field_short_integer, "rounds left" },
	{ _field_short_integer, "rounds loaded" },
	{ _field_word_flags, "flags", &scenario_weapon_flags_definition },
	FIELD_PAD(2),
	FIELD_PAD(12),
	FIELD_TERMINATOR
};

static tag_field scenario_weapon_fields_v2[] =
{
	{ _field_custom, NULL, (void *)-1, 'filt' },
	{ _field_short_block_index, "type", &scenario_weapon_palette_block, 'type' },
	{ _field_custom, NULL, (void *)-2, 'filt' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_struct, "object data", &scenario_object_datum_struct },
	{ _field_struct, "permutation data", &scenario_object_permutation_struct },
	{ _field_struct, "weapon data", &scenario_weapon_datum_struct },
	FIELD_TERMINATOR
};

static tag_field_set scenario_weapon_block_field_sets[] =
{
	TAG_FIELD_SET(scenario_weapon_fields_v1, 0, c_scenario_weapon_translator::load_old_type, sizeof(s_old_scenario_weapon_datum)),
	TAG_FIELD_SET(scenario_weapon_fields_v2, 0, c_scenario_weapon_object_id_translator::load_old_type, sizeof(s_scenario_weapon)),
	TAG_FIELD_SET(scenario_weapon_fields_v2, 0, NULL, sizeof(s_scenario_weapon))
};

TAG_BLOCK_WITH_FIELD_SETS(scenario_weapon_block, "scenario_weapon_block", MAXIMUM_WEAPON_DATUMS_PER_SCENARIO, scenario_weapon_block_field_sets, NULL, scenario_object_format_proc, NULL, NULL);

TAG_FLAGS(scenario_unit_flags_definition, 3)
{
	"dead",
	"closed",
	"not enterable by player"
};

TAG_STRUCT(old_scenario_unit_struct, 'sust', "", sizeof(struct s_old_scenario_unit_datum))
{
	{ _field_real, "body vitality:[0,1]" },
	{ _field_long_flags, "flags", &scenario_unit_flags_definition },
	FIELD_PAD(8),
	FIELD_TERMINATOR
};

TAG_STRUCT(scenario_unit_struct, 'sunt', "", sizeof(struct s_scenario_unit_datum))
{
	{ _field_real, "body vitality:[0,1]" },
	{ _field_long_flags, "flags", &scenario_unit_flags_definition },
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(scenario_biped_palette_reference, BIPED_DEFINITION_TAG);

GLOBAL_TAG_BLOCK(scenario_biped_palette_block, MAXIMUM_SCENARIO_OBJECT_PALETTE_ENTRIES_PER_BLOCK, sizeof(struct scenario_object_palette_entry), NULL, NULL, NULL)
{
	{ _field_tag_reference, "name^", &scenario_biped_palette_reference },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

static tag_field scenario_biped_fields_v1[] =
{
	{ _field_short_block_index, "type", &scenario_biped_palette_block, 'type' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_word_flags, "not placed", &scenario_object_placement_flags_definition },
	{ _field_short_integer, "desired permutation#if non-zero, will try to use model permutations with names that end in that number, e.g. 7 would pick \"body-7\" and \"head-7\"" },
	{ _field_real_point3d, "position", NULL, 'poin' },
	{ _field_real_euler_angles3d, "rotation", NULL, 'orie' },
	FIELD_PAD(4),
	{ _field_long_block_index, "environment object reference*", &dont_use_me_scenario_environment_object_block },
	FIELD_PAD(16),
	FIELD_PAD(16),
	{ _field_struct, "unit data", &old_scenario_unit_struct },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

static tag_field scenario_biped_fields_v2[] =
{
	{ _field_custom, NULL, (void *)-1, 'filt' },
	{ _field_short_block_index, "type", &scenario_biped_palette_block, 'type' },
	{ _field_custom, NULL, (void *)-2, 'filt' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_struct, "object data", &scenario_object_datum_struct },
	{ _field_struct, "permutation data", &scenario_object_permutation_struct },
	{ _field_struct, "unit data", &scenario_unit_struct },
	FIELD_TERMINATOR
};

static tag_field_set scenario_biped_block_field_sets[] =
{
	TAG_FIELD_SET(scenario_biped_fields_v1, 0, c_scenario_biped_translator::load_old_type, sizeof(s_old_scenario_biped_datum)),
	TAG_FIELD_SET(scenario_biped_fields_v2, 0, c_scenario_biped_object_id_translator::load_old_type, sizeof(s_scenario_biped)),
	TAG_FIELD_SET(scenario_biped_fields_v2, 0, NULL, sizeof(s_scenario_biped))
};

TAG_BLOCK_WITH_FIELD_SETS(scenario_biped_block, "scenario_biped_block", MAXIMUM_BIPED_DATUMS_PER_SCENARIO, scenario_biped_block_field_sets, NULL, scenario_object_format_proc, NULL, NULL);

static TAG_REFERENCE_DEFINITION(scenario_vehicle_palette_reference, VEHICLE_DEFINITION_TAG);

GLOBAL_TAG_BLOCK(scenario_vehicle_palette_block, MAXIMUM_SCENARIO_OBJECT_PALETTE_ENTRIES_PER_BLOCK, sizeof(struct scenario_object_palette_entry), NULL, NULL, NULL)
{
	{ _field_tag_reference, "name^", &scenario_vehicle_palette_reference },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

static tag_field scenario_vehicle_fields_v1[] =
{
	{ _field_short_block_index, "type", &scenario_vehicle_palette_block, 'type' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_word_flags, "not placed", &scenario_object_placement_flags_definition },
	{ _field_short_integer, "desired permutation#if non-zero, will try to use model permutations with names that end in that number, e.g. 7 would pick \"body-7\" and \"head-7\"" },
	{ _field_real_point3d, "position", NULL, 'poin' },
	{ _field_real_euler_angles3d, "rotation", NULL, 'orie' },
	FIELD_PAD(4),
	{ _field_long_block_index, "environment object reference*", &dont_use_me_scenario_environment_object_block },
	FIELD_PAD(16),
	FIELD_PAD(16),
	{ _field_struct, "unit data", &old_scenario_unit_struct },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

static tag_field scenario_vehicle_fields_v2[] =
{
	{ _field_custom, NULL, (void *)-1, 'filt' },
	{ _field_short_block_index, "type", &scenario_vehicle_palette_block, 'type' },
	{ _field_custom, NULL, (void *)-2, 'filt' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_struct, "object data", &scenario_object_datum_struct },
	{ _field_struct, "permutation data", &scenario_object_permutation_struct },
	{ _field_struct, "unit data", &scenario_unit_struct },
	FIELD_TERMINATOR
};

static tag_field_set scenario_vehicle_block_field_sets[] =
{
	TAG_FIELD_SET(scenario_vehicle_fields_v1, 0, c_scenario_vehicle_translator::load_old_type, sizeof(s_old_scenario_vehicle_datum)),
	TAG_FIELD_SET(scenario_vehicle_fields_v2, 0, c_scenario_vehicle_object_id_translator::load_old_type, sizeof(s_scenario_vehicle)),
	TAG_FIELD_SET(scenario_vehicle_fields_v2, 0, NULL, sizeof(s_scenario_vehicle))
};

TAG_BLOCK_WITH_FIELD_SETS(scenario_vehicle_block, "scenario_vehicle_block", MAXIMUM_VEHICLE_DATUMS_PER_SCENARIO, scenario_vehicle_block_field_sets, NULL, scenario_object_format_proc, NULL, NULL);

TAG_FLAGS(scenario_device_group_flags_definition, 1)
{
	"can change only once"
};

GLOBAL_TAG_BLOCK(device_group_block, MAXIMUM_DEVICE_GROUPS_PER_SCENARIO, sizeof(struct scenario_device_group), NULL, NULL, NULL)
{
	{ _field_string, "name^" },
	{ _field_real, "initial value:[0,1]" },
	{ _field_long_flags, "flags", &scenario_device_group_flags_definition },
	FIELD_USELESS_PAD(12),
	FIELD_TERMINATOR
};

TAG_FLAGS(scenario_device_flags_definition, 5)
{
	"initially open (1.0)",
	"initially off (0.0)",
	"can change only once",
	"position reversed",
	"not usable from any side"
};

TAG_STRUCT(old_scenario_device_struct, 'sdst', "", sizeof(struct s_old_scenario_device_datum))
{
	{ _field_short_block_index, "power group", &device_group_block },
	{ _field_short_block_index, "position group", &device_group_block },
	{ _field_long_flags, "flags", &scenario_device_flags_definition },
	FIELD_TERMINATOR
};

TAG_STRUCT(scenario_device_struct, 'sdvt', "", sizeof(struct s_scenario_device_datum))
{
	{ _field_short_block_index, "power group", &device_group_block },
	{ _field_short_block_index, "position group", &device_group_block },
	{ _field_long_flags, "flags", &scenario_device_flags_definition },
	FIELD_TERMINATOR
};

TAG_FLAGS(scenario_machine_flags_definition, 6)
{
	"does not operate automatically",
	"one-sided",
	"never appears locked",
	"opened by melee attack",
	"one-sided for player",
	"does not close automatically"
};

static TAG_REFERENCE_DEFINITION(scenario_machine_palette_reference, MACHINE_DEFINITION_TAG);

GLOBAL_TAG_BLOCK(scenario_machine_palette_block, MAXIMUM_SCENARIO_OBJECT_PALETTE_ENTRIES_PER_BLOCK, sizeof(struct scenario_object_palette_entry), NULL, NULL, NULL)
{
	{ _field_tag_reference, "name^", &scenario_machine_palette_reference },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

TAG_STRUCT(scenario_machine_struct_v2, 'smht', "", sizeof(s_scenario_machine_datum_v2))
{
	{ _field_long_flags, "flags", &scenario_machine_flags_definition },
	FIELD_PAD(12),
	{ _field_short_integer, "pathfinding object reference*" },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

TAG_STRUCT(scenario_machine_struct_v3, 'smht', "", sizeof(s_scenario_machine_datum))
{
	{ _field_long_flags, "flags", &scenario_machine_flags_definition },
	{ _field_block, "pathfinding references*", &pathfinding_object_index_list_block },
	FIELD_TERMINATOR
};

static tag_field scenario_machine_fields_v1[] =
{
	{ _field_short_block_index, "type", &scenario_machine_palette_block, 'type' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_word_flags, "not placed", &scenario_object_placement_flags_definition },
	{ _field_short_integer, "desired permutation#if non-zero, will try to use model permutations with names that end in that number, e.g. 7 would pick \"body-7\" and \"head-7\"" },
	{ _field_real_point3d, "position", NULL, 'poin' },
	{ _field_real_euler_angles3d, "rotation", NULL, 'orie' },
	FIELD_PAD(4),
	{ _field_long_block_index, "environment object reference*", &dont_use_me_scenario_environment_object_block },
	{ _field_struct, "device data", &old_scenario_device_struct },
	{ _field_long_flags, "flags", &scenario_machine_flags_definition },
	FIELD_PAD(12),
	FIELD_TERMINATOR
};

static tag_field scenario_machine_fields_v2[] =
{
	{ _field_custom, NULL, (void *)-1, 'filt' },
	{ _field_short_block_index, "type", &scenario_machine_palette_block, 'type' },
	{ _field_custom, NULL, (void *)-2, 'filt' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_struct, "object data", &scenario_object_datum_struct },
	{ _field_struct, "device data", &scenario_device_struct },
	{ _field_struct, "machine data", &scenario_machine_struct_v2 },
	FIELD_TERMINATOR
};

static tag_field scenario_machine_fields_v3[] =
{
	{ _field_custom, NULL, (void *)-1, 'filt' },
	{ _field_short_block_index, "type", &scenario_machine_palette_block, 'type' },
	{ _field_custom, NULL, (void *)-2, 'filt' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_struct, "object data", &scenario_object_datum_struct },
	{ _field_struct, "device data", &scenario_device_struct },
	{ _field_struct, "machine data", &scenario_machine_struct_v3 },
	FIELD_TERMINATOR
};

static tag_field_set scenario_machine_block_field_sets[] =
{
	TAG_FIELD_SET(scenario_machine_fields_v1, 0, c_scenario_machine_translator::load_old_type, sizeof(s_old_scenario_machine_datum)),
	TAG_FIELD_SET(scenario_machine_fields_v2, 0, c_scenario_machine_object_id_translator::load_old_type, sizeof(s_scenario_machine_v2)),
	TAG_FIELD_SET(scenario_machine_fields_v2, 0, scenario_machine_update_from_v2, sizeof(s_scenario_machine_v2)),
	TAG_FIELD_SET(scenario_machine_fields_v3, 0, NULL, sizeof(s_scenario_machine))
};

TAG_BLOCK_WITH_FIELD_SETS(scenario_machine_block, "scenario_machine_block", MAXIMUM_MACHINE_DATUMS_PER_SCENARIO, scenario_machine_block_field_sets, NULL, scenario_object_format_proc, NULL, NULL);

TAG_FLAGS(scenario_control_flags, 1)
{
	"usable from both sides"
};

static TAG_REFERENCE_DEFINITION(scenario_control_palette_reference, CONTROL_DEFINITION_TAG);

GLOBAL_TAG_BLOCK(scenario_control_palette_block, MAXIMUM_SCENARIO_OBJECT_PALETTE_ENTRIES_PER_BLOCK, sizeof(struct scenario_object_palette_entry), NULL, NULL, NULL)
{
	{ _field_tag_reference, "name^", &scenario_control_palette_reference },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

TAG_STRUCT(scenario_control_struct, 'sctt', "", sizeof(s_scenario_control_datum))
{
	{ _field_long_flags, "flags", &scenario_control_flags },
	{ _field_short_integer, "*DON'T TOUCH THIS", NULL, 'ugh@' },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

static tag_field scenario_control_fields_v1[] =
{
	{ _field_short_block_index, "type", &scenario_control_palette_block, 'type' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_word_flags, "not placed", &scenario_object_placement_flags_definition },
	{ _field_short_integer, "desired permutation#if non-zero, will try to use model permutations with names that end in that number, e.g. 7 would pick \"body-7\" and \"head-7\"" },
	{ _field_real_point3d, "position", NULL, 'poin' },
	{ _field_real_euler_angles3d, "rotation", NULL, 'orie' },
	FIELD_PAD(4),
	{ _field_long_block_index, "environment object reference*", &dont_use_me_scenario_environment_object_block },
	{ _field_struct, "device data", &old_scenario_device_struct },
	{ _field_long_flags, "flags", &scenario_control_flags },
	{ _field_short_integer, "*DON'T TOUCH THIS" },
	FIELD_CUSTOM('ugh@'),
	FIELD_PAD(2),
	FIELD_PAD(8),
	FIELD_TERMINATOR
};

static tag_field scenario_control_fields_v2[] =
{
	{ _field_custom, NULL, (void *)-1, 'filt' },
	{ _field_short_block_index, "type", &scenario_control_palette_block, 'type' },
	{ _field_custom, NULL, (void *)-2, 'filt' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_struct, "object data", &scenario_object_datum_struct },
	{ _field_struct, "device data", &scenario_device_struct },
	{ _field_struct, "control data", &scenario_control_struct },
	FIELD_TERMINATOR
};

static tag_field_set scenario_control_block_field_sets[] =
{
	TAG_FIELD_SET(scenario_control_fields_v1, 0, c_scenario_control_translator::load_old_type, sizeof(s_old_scenario_control_datum)),
	TAG_FIELD_SET(scenario_control_fields_v2, 0, c_scenario_control_object_id_translator::load_old_type, sizeof(s_scenario_control)),
	TAG_FIELD_SET(scenario_control_fields_v2, 0, NULL, sizeof(s_scenario_control))
};

TAG_BLOCK_WITH_FIELD_SETS(scenario_control_block, "scenario_control_block", MAXIMUM_CONTROL_DATUMS_PER_SCENARIO, scenario_control_block_field_sets, NULL, scenario_object_format_proc, NULL, NULL);

static TAG_REFERENCE_DEFINITION(scenario_light_fixture_palette_reference, LIGHT_FIXTURE_DEFINITION_TAG);

GLOBAL_TAG_BLOCK(scenario_light_fixture_palette_block, MAXIMUM_SCENARIO_OBJECT_PALETTE_ENTRIES_PER_BLOCK, sizeof(struct scenario_object_palette_entry), NULL, NULL, NULL)
{
	{ _field_tag_reference, "name^", &scenario_light_fixture_palette_reference },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

TAG_STRUCT(scenario_light_fixture_struct, 'slft', "", sizeof(s_scenario_light_fixture_datum))
{
	{ _field_real_rgb_color, "color" },
	{ _field_real, "intensity" },
	{ _field_angle, "falloff angle:degrees" },
	{ _field_angle, "cutoff angle:degrees" },
	FIELD_TERMINATOR
};

static tag_field scenario_light_fixture_fields_v1[] =
{
	{ _field_short_block_index, "type", &scenario_light_fixture_palette_block, 'type' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_word_flags, "not placed", &scenario_object_placement_flags_definition },
	{ _field_short_integer, "desired permutation#if non-zero, will try to use model permutations with names that end in that number, e.g. 7 would pick \"body-7\" and \"head-7\"" },
	{ _field_real_point3d, "position", NULL, 'poin' },
	{ _field_real_euler_angles3d, "rotation", NULL, 'orie' },
	FIELD_PAD(4),
	{ _field_long_block_index, "environment object reference*", &dont_use_me_scenario_environment_object_block },
	{ _field_struct, "device data", &old_scenario_device_struct },
	{ _field_real_rgb_color, "color" },
	{ _field_real, "intensity" },
	{ _field_angle, "falloff angle:degrees" },
	{ _field_angle, "cutoff angle:degrees" },
	FIELD_PAD(16),
	FIELD_TERMINATOR
};

static tag_field scenario_light_fixture_fields_v2[] =
{
	{ _field_custom, NULL, (void *)-1, 'filt' },
	{ _field_short_block_index, "type", &scenario_light_fixture_palette_block, 'type' },
	{ _field_custom, NULL, (void *)-2, 'filt' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_struct, "object data", &scenario_object_datum_struct },
	{ _field_struct, "device data", &scenario_device_struct },
	{ _field_struct, "light_fixture data", &scenario_light_fixture_struct },
	FIELD_TERMINATOR
};

static tag_field_set scenario_light_fixture_block_field_sets[] =
{
	TAG_FIELD_SET(scenario_light_fixture_fields_v1, 0, c_scenario_light_fixture_translator::load_old_type, sizeof(s_old_scenario_light_fixture_datum)),
	TAG_FIELD_SET(scenario_light_fixture_fields_v2, 0, c_scenario_light_fixture_object_id_translator::load_old_type, sizeof(s_scenario_light_fixture)),
	TAG_FIELD_SET(scenario_light_fixture_fields_v2, 0, NULL, sizeof(s_scenario_light_fixture))
};

TAG_BLOCK_WITH_FIELD_SETS(scenario_light_fixture_block, "scenario_light_fixture_block", MAXIMUM_LIGHT_FIXTURE_DATUMS_PER_SCENARIO, scenario_light_fixture_block_field_sets, NULL, scenario_object_format_proc, NULL, NULL);

static TAG_REFERENCE_DEFINITION(scenario_sound_scenery_palette_reference, SOUND_SCENERY_DEFINITION_TAG);

GLOBAL_TAG_BLOCK(scenario_sound_scenery_palette_block, MAXIMUM_SCENARIO_OBJECT_PALETTE_ENTRIES_PER_BLOCK, sizeof(struct scenario_object_palette_entry), NULL, NULL, NULL)
{
	{ _field_tag_reference, "name^", &scenario_sound_scenery_palette_reference },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

TAG_ENUM(scenario_sound_scenery_volume_type_enum_definition, 2)
{
	"sphere",
	"vertical cylinder"
};

TAG_STRUCT(sound_scenery_datum_struct, '#sc#', "", sizeof(s_scenario_sound_scenery_datum))
{
	{ _field_long_enum, "volume type", &scenario_sound_scenery_volume_type_enum_definition },
	{ _field_real, "height" },
	{ _field_real_bounds, "override distance bounds" },
	{ _field_angle_bounds, "override cone angle bounds" },
	{ _field_real, "override outer cone gain:dB" },
	FIELD_TERMINATOR
};

static tag_field scenario_sound_scenery_fields_v1[] =
{
	{ _field_short_block_index, "type", &scenario_sound_scenery_palette_block, 'type' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_word_flags, "not placed", &scenario_object_placement_flags_definition },
	{ _field_short_integer, "desired permutation#if non-zero, will try to use model permutations with names that end in that number, e.g. 7 would pick \"body-7\" and \"head-7\"" },
	{ _field_real_point3d, "position", NULL, 'poin' },
	{ _field_real_euler_angles3d, "rotation", NULL, 'orie' },
	FIELD_PAD(4),
	{ _field_long_block_index, "environment object reference*", &dont_use_me_scenario_environment_object_block },
	FIELD_TERMINATOR
};

static tag_field scenario_sound_scenery_fields_v2[] =
{
	{ _field_custom, NULL, (void *)-1, 'filt' },
	{ _field_short_block_index, "type", &scenario_sound_scenery_palette_block, 'type' },
	{ _field_custom, NULL, (void *)-2, 'filt' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_struct, "object data", &scenario_object_datum_struct },
	{ _field_struct, "sound_scenery", &sound_scenery_datum_struct },
	FIELD_TERMINATOR
};

static tag_field_set scenario_sound_scenery_block_field_sets[] =
{
	TAG_FIELD_SET(scenario_sound_scenery_fields_v1, 0, c_scenario_sound_scenery_translator::load_old_type, sizeof(s_old_scenario_sound_scenery_datum)),
	TAG_FIELD_SET(scenario_sound_scenery_fields_v2, 0, c_scenario_sound_scenery_object_id_translator::load_old_type, sizeof(s_scenario_sound_scenery)),
	TAG_FIELD_SET(scenario_sound_scenery_fields_v2, 0, NULL, sizeof(s_scenario_sound_scenery))
};

TAG_BLOCK_WITH_FIELD_SETS(scenario_sound_scenery_block, "scenario_sound_scenery_block", MAXIMUM_SOUND_SCENERY_DATUMS_PER_SCENARIO, scenario_sound_scenery_block_field_sets, NULL, scenario_object_format_proc, NULL, NULL);

TAG_FLAGS(scenario_light_flags, 3)
{
	"custom geometry",
	"unused",
	"cinematic_only"
};

TAG_FLAGS(scenario_light_lightmap_flags, 1)
{
	"unused"
};

TAG_ENUM(scenario_light_lightmap_type_enum, 4)
{
	"use light tag setting",
	"dynamic only",
	"dynamic with lightmaps",
	"lightmaps only"
};

static TAG_REFERENCE_DEFINITION(scenario_light_palette_reference, LIGHT_DEFINITION_TAG);

GLOBAL_TAG_BLOCK(scenario_light_palette_block, MAXIMUM_SCENARIO_OBJECT_PALETTE_ENTRIES_PER_BLOCK, sizeof(struct scenario_object_palette_entry), NULL, NULL, NULL)
{
	{ _field_tag_reference, "name^", &scenario_light_palette_reference },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

TAG_STRUCT(scenario_light_struct, 'slit', "", sizeof(s_scenario_light_datum))
{
	{ _field_enum, "type", &light_type_enum },
	{ _field_word_flags, "flags", &scenario_light_flags },
	{ _field_enum, "lightmap type", &scenario_light_lightmap_type_enum },
	{ _field_word_flags, "lightmap flags", &scenario_light_lightmap_flags },
	{ _field_real, "lightmap half life" },
	{ _field_real, "lightmap light scale" },
	FIELD_USELESS_PAD(116),
	{ _field_real_point3d, "target point*" },
	{ _field_real, "width:world units*" },
	{ _field_real, "height scale:world units*" },
	{ _field_angle, "field of view:degrees*" },
	FIELD_USELESS_PAD(4),
	{ _field_real, "falloff distance:world units*" },
	{ _field_real, "cutoff distance:world units (from far plane)*" },
	FIELD_USELESS_PAD(128),
	FIELD_TERMINATOR
};

static tag_field scenario_light_fields_v1[] =
{
	{ _field_short_block_index, "type", &scenario_light_palette_block, 'type' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_word_flags, "not placed", &scenario_object_placement_flags_definition },
	{ _field_short_integer, "desired permutation#if non-zero, will try to use model permutations with names that end in that number, e.g. 7 would pick \"body-7\" and \"head-7\"" },
	{ _field_real_point3d, "position", NULL, 'poin' },
	{ _field_real_euler_angles3d, "rotation", NULL, 'orie' },
	FIELD_PAD(4),
	{ _field_long_block_index, "environment object reference*", &dont_use_me_scenario_environment_object_block },
	{ _field_enum, "type", &light_type_enum },
	{ _field_word_flags, "flags", &scenario_light_flags },
	{ _field_enum, "lightmap type", &scenario_light_lightmap_type_enum },
	{ _field_word_flags, "lightmap flags", &scenario_light_lightmap_flags },
	{ _field_real, "lightmap half life" },
	FIELD_PAD(120),
	{ _field_real_point3d, "target point*" },
	{ _field_real, "width:world units*" },
	{ _field_real, "height scale:world units*" },
	{ _field_angle, "field of view:degrees*" },
	FIELD_PAD(4),
	{ _field_real, "falloff distance:world units*" },
	{ _field_real, "cutoff distance:world units (from far plane)*" },
	FIELD_PAD(128),
	FIELD_TERMINATOR
};

static tag_field scenario_light_fields_v2[] =
{
	FIELD_EXPLANATION("~controls", "some descriptive text will go here... eventually"),
	FIELD_CUSTOM('lflg'),
	FIELD_CUSTOM('allg'),
	{ _field_custom, NULL, (void *)-1, 'filt' },
	{ _field_short_block_index, "type", &scenario_light_palette_block, 'type' },
	{ _field_custom, NULL, (void *)-2, 'filt' },
	{ _field_short_block_index, "name^", &scenario_object_names_block, 'name' },
	{ _field_struct, "object data", &scenario_object_datum_struct },
	{ _field_struct, "device data", &scenario_device_struct },
	{ _field_struct, "light data", &scenario_light_struct },
	FIELD_TERMINATOR
};

static tag_field_set scenario_light_block_field_sets[] =
{
	TAG_FIELD_SET(scenario_light_fields_v1, 0, c_scenario_light_translator::load_old_type, sizeof(s_old_scenario_light)),
	TAG_FIELD_SET(scenario_light_fields_v2, 0, c_scenario_light_object_id_translator::load_old_type, sizeof(s_scenario_light)),
	TAG_FIELD_SET(scenario_light_fields_v2, 0, NULL, sizeof(s_scenario_light))
};

TAG_BLOCK_WITH_FIELD_SETS(scenario_light_block, "scenario_light_block", MAXIMUM_LIGHTS_PER_SCENARIO, scenario_light_block_field_sets, NULL, scenario_object_format_proc, NULL, NULL);

/* ---------- private code */

static tag_block *runtime_scenery_object_search(long tag_index, tag_field const *field, void const *block_index_reference, void const *parent_element_address)
{
	return NULL;
}

static bool runtime_scenery_object_match(tag_field const *field, tag_block_definition const *block_definition)
{
	return false;
}

static void scenario_object_identifier_update(e_object_type object_type, s_scenario_object_datum *new_object)
{
	match_assert(THIS_FILE, 85, new_object);

	long unique_id = new_object->object_identifier.get_unique_id();
	short origin_bsp_index = new_object->object_identifier.get_origin_bsp();

	if (unique_id != NONE && origin_bsp_index != NONE)
	{
		new_object->object_identifier.create_from_structure(object_type, origin_bsp_index, unique_id);
	}
	else
	{
		new_object->object_identifier.create_legacy(object_type, NONE);
	}
}

static bool scenario_object_datum_update(unsigned long version, tag_field const *old_fields, long old_count, long old_size, void *old_address, tag_field const *new_fields, long new_count, long new_size, void *new_address)
{
	if (version != 0 || old_size != sizeof(s_scenario_object_datum) || new_size != sizeof(s_scenario_object_datum))
	{
		match_halt(THIS_FILE, 561);
		return false;
	}

	csmemcpy(new_address, old_address, new_size);
	((s_scenario_object_datum *)new_address)->editor_folder_index = NONE;

	return true;
}

/* ---------- scenery */

template<>
bool scenario_object_translate(s_scenario_scenery_v3 *old_scenery, s_scenario_scenery *new_scenery)
{
	csmemcpy(new_scenery, old_scenery, offsetof(s_scenario_scenery, scenery));

	long unique_id = new_scenery->object.object_identifier.get_unique_id();
	short origin_bsp_index = new_scenery->object.object_identifier.get_origin_bsp();

	new_scenery->scenery.pathfinding_policy = old_scenery->scenery.pathfinding_policy;
	tag_block_resize(&new_scenery->scenery.pathfinding_object_indices, 0);

	if (unique_id != NONE && origin_bsp_index != NONE)
	{
		new_scenery->object.object_identifier.create_from_structure(_object_type_scenery, origin_bsp_index, unique_id);
	}
	else
	{
		new_scenery->object.object_identifier.create_legacy(_object_type_scenery, NONE);
	}

	switch (old_scenery->scenery.lightmapping_policy)
	{
	case _old_scenario_scenery_lightmapping_dynamic:
		new_scenery->scenery.lightmapping_policy = _scenario_scenery_lightmapping_dynamic;
		break;
	case _old_scenario_scenery_lightmapping_per_object:
	case _old_scenario_scenery_lightmapping_per_vertex:
	case _old_scenario_scenery_lightmapping_per_pixel:
		new_scenery->scenery.lightmapping_policy = _scenario_scenery_lightmapping_per_vertex;
		break;
	}

	return true;
}

static bool scenario_scenery_update_from_v3(unsigned long version, tag_field const *old_fields, long old_count, long old_size, void *old_address, tag_field const *new_fields, long new_count, long new_size, void *new_address)
{
	if (version != 3 || old_size != sizeof(s_scenario_scenery_v3))
	{
		match_assert(THIS_FILE, 932, 0);
		return false;
	}

	s_scenario_scenery_v3 *old_scenery = (s_scenario_scenery_v3 *)old_address;
	s_scenario_scenery *new_scenery = (s_scenario_scenery *)new_address;

	csmemcpy(new_scenery, old_scenery, offsetof(s_scenario_scenery, scenery));
	new_scenery->scenery.lightmapping_policy = old_scenery->scenery.lightmapping_policy;
	new_scenery->scenery.pathfinding_policy = old_scenery->scenery.pathfinding_policy;
	tag_block_resize(&new_scenery->scenery.pathfinding_object_indices, 0);

	return true;
}

/* ---------- machines */

template<>
bool scenario_object_translate(s_scenario_machine_v2 *old_machine, s_scenario_machine *new_machine)
{
	csmemcpy(new_machine, old_machine, offsetof(s_scenario_machine, machine));
	new_machine->machine.flags = old_machine->machine.flags;
	if (tag_block_resize(&new_machine->machine.pathfinding_object_indices, 1))
	{
		pathfinding_object_index_list *pathfinding_object = TAG_BLOCK_GET_ELEMENT(&new_machine->machine.pathfinding_object_indices, 0, pathfinding_object_index_list);

		pathfinding_object->bsp_index = 0;
		pathfinding_object->pathfinding_object_index = old_machine->machine.pathfinding_object_index;
	}

	return true;
}

static bool scenario_machine_update_from_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_size, void *old_address, tag_field const *new_fields, long new_count, long new_size, void *new_address)
{
	if (version != 2 || old_size != sizeof(s_scenario_machine_v2))
	{
		match_assert(THIS_FILE, 1693, 0);
		return false;
	}

	s_scenario_machine_v2 *old_machine = (s_scenario_machine_v2 *)old_address;
	s_scenario_machine *new_machine = (s_scenario_machine *)new_address;

	return scenario_object_translate(old_machine, new_machine);
}

/* ---------- all objects */

static wchar_t *scenario_object_format_proc(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size)
{
	s_scenario_object *datum = (s_scenario_object *)tag_block_get_element(block, element_index);
	char const *name = NULL;

	if (datum->header.name_index != NONE && tag_get_group_tag(tag_index) == SCENARIO_GROUP_TAG)
	{
		scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, tag_index);

		if (datum->header.name_index < scenario->object_names.count)
		{
			name = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2317, scenario)->object_names, datum->header.name_index, scenario_object_name)->name;
		}
		else
		{
			csnzprintf(string, string_size, L"%s ", c_string_resource(4707));
			name = "";
		}
	}
	else
	{
		name = "";
	}

	csnzprintf(string, string_size, L"%s ", c_string_converter(name).get_wide());

	if (datum->header.palette_entry_index != NONE)
	{
		c_tag_field_scanner scanner(block->definition->current_field_set->field_ptr, datum);

		scanner.add_scan_type(_field_short_block_index);
		scanner.add_scan_type(_field_short_block_index_custom_search);
		scanner.add_scan_type(_field_long_block_index);
		scanner.add_scan_type(_field_long_block_index_custom_search);

		while (scanner.next())
		{
			if (scanner.address() == datum)
			{
				break;
			}
		}

		if (scanner.address() == datum)
		{
			tag_block *palette = tag_block_index_resolve(tag_index, scanner.field(), datum, &datum);

			if (datum->header.palette_entry_index < palette->count)
			{
				scenario_object_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(palette, datum->header.palette_entry_index, scenario_object_palette_entry);

				name = strrchr((char const *)palette_entry->reference.name, '\\');
				if (name)
				{
					name++;
				}
				else
				{
					name = palette_entry->reference.name;
				}

				csstrnzcat(string, c_string_converter(name).get_wide(), string_size);
			}
			else
			{
				csstrnzcat(string, c_string_resource(582).c_str(), string_size);
			}
		}
		else
		{
			csstrnzcat(string, c_string_resource(557).c_str(), string_size);
		}
	}
	else
	{
		csstrnzcat(string, c_string_resource(21).c_str(), string_size);
	}

	return string;
}

/* ---------- translators */

template<>
bool scenario_object_translate(s_old_scenario_scenery_datum *old_scenery, s_scenario_scenery *new_scenery)
{
	scenario_object_with_permutation_copy<s_scenario_scenery, s_old_scenario_scenery_datum, _object_type_scenery>(new_scenery, old_scenery);
	new_scenery->scenery.pathfinding_policy = old_scenery->scenery.pathfinding_policy;

	switch (old_scenery->scenery.lightmapping_policy)
	{
	case _old_scenario_scenery_lightmapping_dynamic:
		new_scenery->scenery.lightmapping_policy = _scenario_scenery_lightmapping_dynamic;
		break;
	case _old_scenario_scenery_lightmapping_per_object:
	case _old_scenario_scenery_lightmapping_per_vertex:
	case _old_scenario_scenery_lightmapping_per_pixel:
		new_scenery->scenery.lightmapping_policy = _scenario_scenery_lightmapping_per_vertex;
		break;
	}
	tag_block_resize(&new_scenery->scenery.pathfinding_object_indices, 0);

	return true;
}

template<>
bool scenario_object_translate(s_old_scenario_equipment_datum *old_equipment, s_scenario_equipment *new_equipment)
{
	scenario_object_copy<s_scenario_equipment, s_old_scenario_equipment_datum, _object_type_equipment>(new_equipment, old_equipment);
	new_equipment->equipment.flags = old_equipment->object.misc_flags;

	return true;
}

template<>
bool scenario_object_translate(s_old_scenario_weapon_datum *old_weapon, s_scenario_weapon *new_weapon)
{
	scenario_object_with_permutation_copy<s_scenario_weapon, s_old_scenario_weapon_datum, _object_type_weapon>(new_weapon, old_weapon);
	new_weapon->weapon.rounds_loaded = old_weapon->rounds_loaded;
	new_weapon->weapon.rounds_total = old_weapon->rounds_total;

	if (!new_weapon->weapon.flags.valid_flags(old_weapon->flags))
	{
		return false;
	}

	new_weapon->weapon.flags.set_unsafe(old_weapon->flags);

	return true;
}

template<>
bool scenario_object_translate(s_old_scenario_biped_datum *old_biped, s_scenario_biped *new_biped)
{
	scenario_unit_copy<s_scenario_biped, s_old_scenario_biped_datum, _object_type_biped>(new_biped, old_biped);

	return true;
}

template<>
bool scenario_object_translate(s_old_scenario_vehicle_datum *old_vehicle, s_scenario_vehicle *new_vehicle)
{
	scenario_unit_copy<s_scenario_vehicle, s_old_scenario_vehicle_datum, _object_type_vehicle>(new_vehicle, old_vehicle);

	return true;
}

template<>
bool scenario_object_translate(s_old_scenario_machine_datum *old_machine, s_scenario_machine *new_machine)
{
	if (g_invalid_flags_raise_exception)
	{
		__try
		{
			scenario_device_copy<s_scenario_machine, s_old_scenario_machine_datum, _object_type_machine>(new_machine, old_machine);
		}
		__except (EXCEPTION_EXECUTE_HANDLER)
		{
			return false;
		}
	}
	else
	{
		scenario_device_copy<s_scenario_machine, s_old_scenario_machine_datum, _object_type_machine>(new_machine, old_machine);
	}

	new_machine->machine.flags = old_machine->flags;
	if (tag_block_resize(&new_machine->machine.pathfinding_object_indices, 1))
	{
		pathfinding_object_index_list *pathfinding_object = TAG_BLOCK_GET_ELEMENT(&new_machine->machine.pathfinding_object_indices, 0, pathfinding_object_index_list);

		pathfinding_object->bsp_index = 0;
		pathfinding_object->pathfinding_object_index = NONE;
	}

	return true;
}

template<>
bool scenario_object_translate(s_old_scenario_control_datum *old_control, s_scenario_control *new_control)
{
	scenario_device_copy<s_scenario_control, s_old_scenario_control_datum, _object_type_control>(new_control, old_control);
	new_control->control.flags = old_control->flags;
	new_control->control.hud_override_string_list_index = old_control->hud_override_string_list_index;

	return true;
}

template<>
bool scenario_object_translate(s_old_scenario_light_fixture_datum *old_light_fixture, s_scenario_light_fixture *new_light_fixture)
{
	bool success = true;

	scenario_device_copy<s_scenario_light_fixture, s_old_scenario_light_fixture_datum, _object_type_light_fixture>(new_light_fixture, old_light_fixture);
	new_light_fixture->light_fixture.color = old_light_fixture->light_fixture.color;
	SCENARIO_COPY_VALID_REAL(new_light_fixture->light_fixture.intensity, old_light_fixture->light_fixture.intensity);
	SCENARIO_COPY_VALID_REAL(new_light_fixture->light_fixture.falloff_angle, old_light_fixture->light_fixture.falloff_angle);
	SCENARIO_COPY_VALID_REAL(new_light_fixture->light_fixture.cutoff_angle, old_light_fixture->light_fixture.cutoff_angle);

	return success;
}

template<>
bool scenario_object_translate(s_old_scenario_sound_scenery_datum *old_sound_scenery, s_scenario_sound_scenery *new_sound_scenery)
{
	scenario_object_copy<s_scenario_sound_scenery, s_old_scenario_sound_scenery_datum, _object_type_sound_scenery>(new_sound_scenery, old_sound_scenery);

	return true;
}

template<>
bool scenario_object_translate(s_old_scenario_light *old_light, s_scenario_light *new_light)
{
	bool success = true;

	if (!g_invalid_flags_raise_exception)
	{
		scenario_object_copy<s_scenario_light, s_old_scenario_light, NONE>(new_light, old_light);
	}
	else
	{
		__try
		{
			scenario_object_copy<s_scenario_light, s_old_scenario_light, NONE>(new_light, old_light);
		}
		__except (GetExceptionCode() == SCENARIO_INVALID_FLAGS_EXCEPTION)
		{
			return false;
		}
	}

	new_light->device.flags = 0;
	new_light->device.position_group_index = NONE;
	new_light->device.power_group_index = NONE;
	new_light->light.type = old_light->light.type;
	new_light->light.flags = old_light->light.flags;
	new_light->light.lightmap_type = old_light->light.lightmap_type;
	new_light->light.lightmap_flags = old_light->light.lightmap_flags;

	/* the original clears each coordinate three times */
	SCENARIO_COPY_REAL_SAFELY(new_light->light.target_point, old_light->light.target_point, SCENARIO_CLEAR_POINT3D(new_light->light.target_point); SCENARIO_CLEAR_POINT3D(new_light->light.target_point); SCENARIO_CLEAR_POINT3D(new_light->light.target_point));
	SCENARIO_COPY_REAL_SAFELY(new_light->light.width, old_light->light.width, new_light->light.width = 0.0f);
	SCENARIO_COPY_REAL_SAFELY(new_light->light.height_scale, old_light->light.height_scale, new_light->light.height_scale = 0.0f);
	SCENARIO_COPY_REAL_SAFELY(new_light->light.field_of_view, old_light->light.field_of_view, new_light->light.field_of_view = 0.0f);
	SCENARIO_COPY_REAL_SAFELY(new_light->light.falloff_distance, old_light->light.falloff_distance, new_light->light.falloff_distance = 0.0f);
	SCENARIO_COPY_REAL_SAFELY(new_light->light.cutoff_distance, old_light->light.cutoff_distance, new_light->light.cutoff_distance = 0.0f);

	return success;
}

#endif // TAG_BUILD
