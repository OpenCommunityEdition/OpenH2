/* ---------- headers */

#define LIMITS_ARE_ENUMERATORS
#include "cseries/cseries.h"
#include "ai/ai_dialogue.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/runtime_platform.h"
#include "cseries/sort.h"
#include "game/campaign.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_globals.h"
#include "game/materials.h"
#include "game/multiplayer_definitions.h"
#include "interface/interface.h"
#include "main/level_definitions.h"
#include "physics/physics_constants.h"
#include "rasterizer/rasterizer_vertex_shader_definitions.h"
#include "architect/h2alang/h2alang.h"
#include "saved_games/player_profile.h"
#include "scenario/scenario.h"
#include "sound/sound_classes.h"
#include "sound/sound_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "..\\game\\game_globals.cpp"

enum
{
	_material_type_dirt = 0,
	_material_type_sand,
	_material_type_stone,
	_material_type_snow,
	_material_type_wood,
	_material_type_metal_hollow,
	_material_type_metal_thin,
	_material_type_metal_thick,
	_material_type_rubber,
	_material_type_glass,
	_material_type_force_field,
	_material_type_grunt,
	_material_type_hunter_armor,
	_material_type_hunter_skin,
	_material_type_elite,
	_material_type_jackal,
	_material_type_jackal_energy_shield,
	_material_type_engineer_skin,
	_material_type_engineer_force_field,
	_material_type_flood_combat_form,
	_material_type_flood_carrier_form,
	_material_type_cyborg_armor,
	_material_type_cyborg_energy_shield,
	_material_type_human_armor,
	_material_type_human_skin,
	_material_type_sentinel,
	_material_type_monitor,
	_material_type_plastic,
	_material_type_water,
	_material_type_leaves,
	_material_type_elite_energy_shield,
	_material_type_ice,
	_material_type_hunter_shield,
	NUMBER_OF_MATERIAL_TYPES
};

#ifdef TAG_BUILD

enum
{
	GAME_GLOBALS_VERSION = 3,
	NUMBER_OF_RASTERIZER_DATA_FLAGS = 1,
	k_global_vertex_shader_count = 24,
	k_game_globals_maximum_multiplayer_colors = 32
};

enum
{
	_global_sound_enter_water = 0,
	_global_sound_leave_water,
	NUMBER_OF_GLOBAL_SOUNDS
};

#define DEFAULT_GRAVITY 3.2086613f

#define DEFAULT_MINIMUM_ACTION_HOLD_TIME 0.2333f

#define DEFAULT_SOUND_CLASSES_NAME "@default_sound_classes@"

#endif // TAG_BUILD

/* ---------- types */

struct s_game_globals_difficulty_information
{
	real game_difficulty_values[NUMBER_OF_GAME_DIFFICULTY_VALUES][k_campaign_difficulty_levels_count];
	dword unused[21];
};

#ifdef TAG_BUILD

struct s_game_globals_tag_reference
{
	tag_reference reference;
};

struct s_vertex_shader_reference
{
	tag_reference vertex_shader;
};

struct s_game_globals_multiplayer_ui
{
	tag_reference random_player_names;
	tag_block obsolete_profile_colors;            /* real_rgb_color */
	tag_block team_colors;                        /* real_rgb_color */
	tag_reference team_names;
};

struct s_game_globals_multiplayer_information
{
	tag_reference flag;
	tag_reference player_unit;
	tag_block vehicles;                           /* s_game_globals_tag_reference */
	tag_reference hill_shader;
	tag_reference flag_shader;
	tag_reference ball;
	tag_block sounds;                             /* s_game_globals_tag_reference */
	tag_reference in_game_text;
	long unused1[10];
	tag_block general_events;
	tag_block slayer_events;
	tag_block ctf_events;
	tag_block oddball_events;
	tag_block unused2;
	tag_block king_events;
};

#endif // TAG_BUILD

/* ---------- prototypes */

char const *material_get_name(short material_type);
#ifdef TAG_BUILD
c_global_material_type global_material_name_resolve_internal(s_game_globals const *game_globals, string_id name);
bool sound_classes_tag_fixup(long sound_classes_index);

wchar_t *format_player_representation(long tag_index, tag_block *block, long block_index, wchar_t *string, long string_size);
static wchar_t *format_old_material_definition(long tag_index, tag_block *block, long material_index, wchar_t *string, long string_size);
static wchar_t *format_vertex_shader_reference(long tag_index, tag_block *block, long shader_index, wchar_t *string, long string_size);
static wchar_t *format_grenade_block(long tag_index, tag_block *block, long index, wchar_t *string, long string_size);
static wchar_t *look_function_format(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size);
static wchar_t *format_global_sound(long tag_index, tag_block *block, long sound_index, wchar_t *string, long string_size);
static bool damage_armor_modifier_compare_proc(void const *a, void const *b, void const *data);
static bool damage_group_compare_proc(void const *a, void const *b, void const *data);
static bool game_globals_damage_group_postprocess(long tag_index, void *element, bool for_editing);
static bool game_globals_damage_globals_postprocess(long tag_index, void *element, bool for_editing);
static bool material_reference_inherit(tag_reference const *parent, tag_reference *child);
static void recursive_material_inherit(s_game_globals *game_globals, c_global_material_type parent_type, short depth);
static void game_globals_postprocess_materials(s_game_globals *game_globals);
static bool game_globals_postprocess(long tag_index, bool for_editing);
#endif // TAG_BUILD
static real game_difficulty_get_value_by_difficulty(short value_type, short difficulty);

/* ---------- globals */

short const global_difficulty_friend_settings[NUMBER_OF_GAME_DIFFICULTY_VALUES] =
{
	_game_difficulty_friend_damage_scale,
	_game_difficulty_friend_vitality_scale,
	_game_difficulty_friend_shield_scale,
	_game_difficulty_friend_recharge_scale,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE
};

char const *global_material_type_strings[NUMBER_OF_MATERIAL_TYPES] =
{
	"dirt",
	"sand",
	"stone",
	"snow",
	"wood",
	"metal (hollow)",
	"metal (thin)",
	"metal (thick)",
	"rubber",
	"glass",
	"force field",
	"grunt",
	"hunter armor",
	"hunter skin",
	"elite",
	"jackal",
	"jackal energy shield",
	"engineer skin",
	"engineer force field",
	"flood combat form",
	"flood carrier form",
	"cyborg armor",
	"cyborg energy shield",
	"human armor",
	"human skin",
	"sentinel",
	"monitor",
	"plastic",
	"water",
	"leaves",
	"elite energy shield",
	"ice",
	"hunter shield"
};

#ifdef TAG_BUILD

enum_definition global_material_type_enum =
{
	NUMBEROF(global_material_type_strings),
	global_material_type_strings
};

extern bool g_cache_file_build_in_progress;

extern enum_definition global_grenade_type_enum;

extern tag_block_definition g_null_block;
extern tag_block_definition game_engine_general_event_block;
extern tag_block_definition game_engine_slayer_event_block;
extern tag_block_definition game_engine_ctf_event_block;
extern tag_block_definition game_engine_oddball_event_block;
extern tag_block_definition game_engine_king_event_block;
extern tag_block_definition materials_block;
extern tag_block_definition runtime_levels_definition_block;
extern tag_block_definition sound_globals_block;
extern tag_block_definition ui_levels_definition_block;

extern tag_reference_definition global_bitmap_reference;
extern tag_reference_definition global_bitmap_reference_optional;
extern tag_reference_definition global_camera_track_reference;
extern tag_reference_definition global_color_table_reference;
extern tag_reference_definition global_damage_reference;
extern tag_reference_definition global_effect_reference;
extern tag_reference_definition global_equipment_reference;
extern tag_reference_definition global_hud_globals_reference;
extern tag_reference_definition global_hud_number_reference;
extern tag_reference_definition item_reference;
extern tag_reference_definition global_lighting_variables_reference;
extern tag_reference_definition global_multilingual_unicode_string_list_reference;
extern tag_reference_definition any_tag_reference;
extern tag_reference_definition global_projectile_reference;
extern tag_reference_definition global_shader_reference;
extern tag_reference_definition global_sound_reference;
extern tag_reference_definition global_user_interface_globals_reference;

/* what the editor offers for the name of a new material; its type is not known */
class c_material_string_editor;
extern c_material_string_editor g_material_string_editor;

char const *global_player_character_type_names[k_player_character_type_count] =
{
	"masterchief",
	"dervish",
	"chief multiplayer",
	"elite multiplayer"
};

char const *global_vertex_shader_names[k_global_vertex_shader_count] =
{
	"bloom",
	"convolution",
	"debug",
	"decal",
	"effect",
	"effect_billboarded",
	"effect_parallel",
	"effect_parallel_pushed",
	"effect_perpendicular",
	"filter_copy",
	"lens_flare",
	"lens_flare_horrible_legacy",
	"screen",
	"screen_old",
	"screen2_old",
	"stencil_debug_view",
	"screen_xform_4",
	"stencil_shadow_cap_proj",
	"stencil_shadow_stitch_no_proj",
	"stencil_shadow_stitch_proj",
	"screen_hud",
	"weather plate",
	"weather particle",
	"decal_hardcoded"
};

char const *global_sound_names[NUMBER_OF_GLOBAL_SOUNDS] =
{
	"enter water",
	"leave water"
};

TAG_BLOCK(old_materials_block, NUMBER_OF_MATERIAL_TYPES, sizeof(struct material_definition), NULL, format_old_material_definition, NULL)
{
	FIELD_USELESS_PAD(4),
	{ _field_string_id, "new material name", &g_material_string_editor, 'sted' },
	{ _field_string_id, "new general material name", &g_material_string_editor, 'sted' },
	FIELD_USELESS_PAD(88),
	FIELD_USELESS_PAD(48),
	FIELD_EXPLANATION("vehicle terrain parameters", "the following fields modify the way a vehicle drives over terrain of this material type."),
	{ _field_real, "ground friction scale#fraction of original velocity parallel to the ground after one tick" },
	{ _field_real, "ground friction normal k1 scale#cosine of angle at which friction falls off" },
	{ _field_real, "ground friction normal k0 scale#cosine of angle at which friction is zero" },
	{ _field_real, "ground depth scale#depth a point mass rests in the ground" },
	{ _field_real, "ground damp fraction scale#fraction of original velocity perpendicular to the ground after one tick" },
	FIELD_USELESS_PAD(76),
	FIELD_USELESS_PAD(624),
	{ _field_tag_reference, "melee hit sound", &global_sound_reference },
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(vehicle_reference, VEHICLE_DEFINITION_TAG);

TAG_BLOCK(vehicles_block, 20, sizeof(s_game_globals_tag_reference), NULL, NULL, NULL)
{
	{ _field_tag_reference, "vehicle^", &vehicle_reference },
	FIELD_TERMINATOR
};

TAG_BLOCK(sounds_block, 60, sizeof(s_game_globals_tag_reference), NULL, NULL, NULL)
{
	{ _field_tag_reference, "sound^", &global_sound_reference },
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(unit_reference, UNIT_DEFINITION_TAG);

TAG_BLOCK(multiplayer_information_block, 1, sizeof(s_game_globals_multiplayer_information), NULL, NULL, NULL)
{
	{ _field_tag_reference, "flag", &item_reference },
	{ _field_tag_reference, "unit", &unit_reference },
	{ _field_block, "vehicles", &vehicles_block },
	{ _field_tag_reference, "hill shader", &global_shader_reference },
	{ _field_tag_reference, "flag shader", &global_shader_reference },
	{ _field_tag_reference, "ball", &item_reference },
	{ _field_block, "sounds", &sounds_block },
	{ _field_tag_reference, "in game text", &global_multilingual_unicode_string_list_reference },
	FIELD_PAD(40),
	{ _field_block, "general events", &game_engine_general_event_block },
	{ _field_block, "slayer events", &game_engine_slayer_event_block },
	{ _field_block, "ctf events", &game_engine_ctf_event_block },
	{ _field_block, "oddball events", &game_engine_oddball_event_block },
	{ _field_block, "", &g_null_block },
	{ _field_block, "king events", &game_engine_king_event_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(player_information_block, 1, sizeof(s_game_globals_player_information), NULL, NULL, NULL)
{
	{ _field_tag_reference, "unused", &unit_reference },
	FIELD_PAD(28),
	{ _field_real, "walking speed:world units per second" },
	FIELD_PAD(4),
	{ _field_real, "run forward:world units per second" },
	{ _field_real, "run backward:world units per second" },
	{ _field_real, "run sideways:world units per second" },
	{ _field_real, "run acceleration:world units per second squared" },
	{ _field_real, "sneak forward:world units per second" },
	{ _field_real, "sneak backward:world units per second" },
	{ _field_real, "sneak sideways:world units per second" },
	{ _field_real, "sneak acceleration:world units per second squared" },
	{ _field_real, "airborne acceleration:world units per second squared" },
	FIELD_PAD(16),
	{ _field_real_point3d, "grenade origin" },
	FIELD_PAD(12),
	{ _field_real, "stun movement penalty:[0,1]#1.0 prevents moving while stunned" },
	{ _field_real, "stun turning penalty:[0,1]#1.0 prevents turning while stunned" },
	{ _field_real, "stun jumping penalty:[0,1]#1.0 prevents jumping while stunned" },
	{ _field_real, "minimum stun time:seconds#all stunning damage will last for at least this long" },
	{ _field_real, "maximum stun time:seconds#no stunning damage will last for longer than this" },
	FIELD_PAD(8),
	{ _field_real_bounds, "first person idle time:seconds" },
	{ _field_real_fraction, "first person skip fraction:[0,1]" },
	FIELD_PAD(16),
	{ _field_tag_reference, "coop respawn effect", &global_effect_reference },
	{ _field_long_integer, "binoculars zoom count" },
	{ _field_real_bounds, "binoculars zoom range" },
	{ _field_tag_reference, "binoculars zoom in sound", &global_sound_reference },
	{ _field_tag_reference, "binoculars zoom out sound", &global_sound_reference },
	FIELD_PAD(16),
	{ _field_tag_reference, "active camouflage on", &global_sound_reference },
	{ _field_tag_reference, "active camouflage off", &global_sound_reference },
	{ _field_tag_reference, "active camouflage error", &global_sound_reference },
	{ _field_tag_reference, "active camouflage ready", &global_sound_reference },
	{ _field_tag_reference, "flashlight on", &global_sound_reference },
	{ _field_tag_reference, "flashlight off", &global_sound_reference },
	{ _field_tag_reference, "ice cream", &global_sound_reference },
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(first_person_hands_reference, RENDER_MODEL_DEFINITION_TAG);

static TAG_REFERENCE_DEFINITION(third_person_unit_reference, UNIT_DEFINITION_TAG);

TAG_BLOCK(player_representation_block, k_player_character_type_count, sizeof(s_game_globals_player_representation), NULL, format_player_representation, NULL)
{
	{ _field_tag_reference, "first person hands", &first_person_hands_reference },
	{ _field_tag_reference, "first person body", &first_person_hands_reference },
	FIELD_PAD(40),
	FIELD_PAD(120),
	{ _field_tag_reference, "third person unit", &third_person_unit_reference },
	{ _field_string_id, "third person variant" },
	FIELD_TERMINATOR
};

TAG_BLOCK(falling_damage_block, 1, sizeof(s_game_globals_falling_damage), NULL, NULL, NULL)
{
	FIELD_PAD(8),
	{ _field_real_bounds, "harmful falling distance:world units" },
	{ _field_tag_reference, "falling damage", &global_damage_reference },
	FIELD_PAD(8),
	{ _field_real, "maximum falling distance:world units" },
	{ _field_tag_reference, "distance damage", &global_damage_reference },
	{ _field_tag_reference, "vehicle environemtn collision damage effect", &global_damage_reference },
	{ _field_tag_reference, "vehicle killed unit damage effect", &global_damage_reference },
	{ _field_tag_reference, "vehicle collision damage", &global_damage_reference },
	{ _field_tag_reference, "flaming death damage", &global_damage_reference },
	FIELD_PAD(28),
	FIELD_TERMINATOR
};

TAG_BLOCK(havok_cleanup_resources_block, 1, sizeof(s_game_globals_havok_cleanup_resources), NULL, NULL, NULL)
{
	{ _field_tag_reference, "object cleanup effect", &global_effect_reference },
	FIELD_TERMINATOR
};

TAG_BLOCK(collision_damage_block, 1, sizeof(s_game_globals_collision_damage), NULL, NULL, NULL)
{
	{ _field_tag_reference, "collision damage", &global_damage_reference },
	{ _field_real, "min game acc (default)#0-oo" },
	{ _field_real, "max game acc (default)#0-oo" },
	{ _field_real, "min game scale (default)#0-1" },
	{ _field_real, "max game scale (default)#0-1" },
	{ _field_real, "min abs acc (default)#0-oo" },
	{ _field_real, "max abs acc (default)#0-oo" },
	{ _field_real, "min abs scale (default)#0-1" },
	{ _field_real, "max abs scale (default)#0-1" },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

TAG_FLAGS(rasterizer_data_flags, NUMBER_OF_RASTERIZER_DATA_FLAGS)
{
	"tint edge density"
};

static TAG_REFERENCE_DEFINITION(vertex_shader_reference, VERTEX_SHADER_DEFINITION_TAG);

TAG_BLOCK(vertex_shader_reference_block, k_global_vertex_shader_count, sizeof(s_vertex_shader_reference), NULL, format_vertex_shader_reference, NULL)
{
	{ _field_tag_reference, "vertex shader", &vertex_shader_reference },
	FIELD_TERMINATOR
};

TAG_BLOCK(rasterizer_data_block, 1, sizeof(s_game_globals_rasterizer_data), NULL, NULL, NULL)
{
	FIELD_EXPLANATION("function textures", "Used internally by the rasterizer. (Do not change unless you know what you're doing!)"),
	{ _field_tag_reference, "distance attenuation", &global_bitmap_reference },
	{ _field_tag_reference, "vector normalization", &global_bitmap_reference },
	{ _field_tag_reference, "gradients", &global_bitmap_reference },
	{ _field_tag_reference, "UNUSED", &global_bitmap_reference },
	{ _field_tag_reference, "UNUSED", &global_bitmap_reference },
	{ _field_tag_reference, "UNUSED", &global_bitmap_reference },
	{ _field_tag_reference, "glow", &global_bitmap_reference },
	{ _field_tag_reference, "UNUSED", &global_bitmap_reference },
	{ _field_tag_reference, "UNUSED", &global_bitmap_reference },
	FIELD_PAD(16),
	{ _field_block, "global vertex shaders", &vertex_shader_reference_block },
	FIELD_EXPLANATION("default textures", "Used internally by the rasterizer - additive, multiplicative, detail, vector. (Do not change ever, period.)"),
	{ _field_tag_reference, "default 2D", &global_bitmap_reference },
	{ _field_tag_reference, "default 3D", &global_bitmap_reference },
	{ _field_tag_reference, "default cube map", &global_bitmap_reference },
	FIELD_EXPLANATION("experimental textures", "Used internally by the rasterizer. (Used by Bernie's experimental shaders.)"),
	{ _field_tag_reference, "UNUSED", &global_bitmap_reference_optional },
	{ _field_tag_reference, "UNUSED", &global_bitmap_reference_optional },
	{ _field_tag_reference, "UNUSED", &global_bitmap_reference_optional },
	{ _field_tag_reference, "UNUSED", &global_bitmap_reference_optional },
	FIELD_EXPLANATION("video effect textures", "Used in cinematics."),
	{ _field_tag_reference, "UNUSED", &global_bitmap_reference },
	{ _field_tag_reference, "UNUSED", &global_bitmap_reference },
	FIELD_PAD(36),
	FIELD_EXPLANATION("global shader", "Used for layers that need to do something for other layers to work correctly if the layer is disabled, also used for active-camo, etc."),
	{ _field_tag_reference, "global shader", &global_shader_reference },
	FIELD_EXPLANATION("active camouflage", ""),
	{ _field_word_flags, "flags", &rasterizer_data_flags },
	FIELD_PAD(2),
	{ _field_real, "refraction amount:pixels" },
	{ _field_real, "distance falloff" },
	{ _field_real_rgb_color, "tint color" },
	{ _field_real, "hyper-stealth refraction:pixels" },
	{ _field_real, "hyper-stealth distance falloff" },
	{ _field_real_rgb_color, "hyper-stealth tint color" },
	FIELD_EXPLANATION("PC textures", "The PC can't use 3D textures, so we use this instead."),
	{ _field_tag_reference, "UNUSED", &global_bitmap_reference },
	FIELD_TERMINATOR
};

TAG_BLOCK(interface_tag_references, 1, sizeof(s_game_globals_interface_tag_references), NULL, NULL, NULL)
{
	{ _field_tag_reference, "obsolete1", &global_bitmap_reference },
	{ _field_tag_reference, "obsolete2", &global_bitmap_reference },
	{ _field_tag_reference, "screen color table", &global_color_table_reference },
	{ _field_tag_reference, "hud color table", &global_color_table_reference },
	{ _field_tag_reference, "editor color table", &global_color_table_reference },
	{ _field_tag_reference, "dialog color table", &global_color_table_reference },
	{ _field_tag_reference, "hud globals", &global_hud_globals_reference },
	{ _field_tag_reference, "motion sensor sweep bitmap", &global_bitmap_reference },
	{ _field_tag_reference, "motion sensor sweep bitmap mask", &global_bitmap_reference },
	{ _field_tag_reference, "multiplayer hud bitmap", &global_bitmap_reference },
	{ _field_tag_reference, "", &any_tag_reference },
	{ _field_tag_reference, "hud digits definition", &global_hud_number_reference },
	{ _field_tag_reference, "motion sensor blip bitmap", &global_bitmap_reference },
	{ _field_tag_reference, "interface goo map1", &global_bitmap_reference },
	{ _field_tag_reference, "interface goo map2", &global_bitmap_reference },
	{ _field_tag_reference, "interface goo map3", &global_bitmap_reference },
	{ _field_tag_reference, "mainmenu ui globals", &global_user_interface_globals_reference },
	{ _field_tag_reference, "singleplayer ui globals", &global_user_interface_globals_reference },
	{ _field_tag_reference, "multiplayer ui globals", &global_user_interface_globals_reference },
	FIELD_TERMINATOR
};

TAG_BLOCK(cheat_weapons_block, 20, sizeof(s_game_globals_tag_reference), NULL, NULL, NULL)
{
	{ _field_tag_reference, "weapon^", &item_reference },
	FIELD_TERMINATOR
};

TAG_BLOCK(cheat_powerups_block, 20, sizeof(s_game_globals_tag_reference), NULL, NULL, NULL)
{
	{ _field_tag_reference, "powerup^", &global_equipment_reference },
	FIELD_TERMINATOR
};

TAG_BLOCK(grenades_block, k_unit_grenade_types_count, sizeof(s_game_globals_grenade), NULL, format_grenade_block, NULL)
{
	{ _field_short_integer, "maximum count" },
	FIELD_PAD(2),
	{ _field_tag_reference, "throwing effect", &global_effect_reference },
	FIELD_PAD(16),
	{ _field_tag_reference, "equipment", &global_equipment_reference },
	{ _field_tag_reference, "projectile", &global_projectile_reference },
	FIELD_TERMINATOR
};

TAG_BLOCK(difficulty_block, 1, sizeof(s_game_globals_difficulty_information), NULL, NULL, NULL)
{
	FIELD_EXPLANATION("health", "scale values for enemy health and damage settings"),
	{ _field_real, "easy enemy damage#enemy damage multiplier on easy difficulty" },
	{ _field_real, "normal enemy damage#enemy damage multiplier on normal difficulty" },
	{ _field_real, "hard enemy damage#enemy damage multiplier on hard difficulty" },
	{ _field_real, "imposs. enemy damage#enemy damage multiplier on impossible difficulty" },
	{ _field_real, "easy enemy vitality#enemy maximum body vitality scale on easy difficulty" },
	{ _field_real, "normal enemy vitality#enemy maximum body vitality scale on normal difficulty" },
	{ _field_real, "hard enemy vitality#enemy maximum body vitality scale on hard difficulty" },
	{ _field_real, "imposs. enemy vitality#enemy maximum body vitality scale on impossible difficulty" },
	{ _field_real, "easy enemy shield#enemy maximum shield vitality scale on easy difficulty" },
	{ _field_real, "normal enemy shield#enemy maximum shield vitality scale on normal difficulty" },
	{ _field_real, "hard enemy shield#enemy maximum shield vitality scale on hard difficulty" },
	{ _field_real, "imposs. enemy shield#enemy maximum shield vitality scale on impossible difficulty" },
	{ _field_real, "easy enemy recharge#enemy shield recharge scale on easy difficulty" },
	{ _field_real, "normal enemy recharge#enemy shield recharge scale on normal difficulty" },
	{ _field_real, "hard enemy recharge#enemy shield recharge scale on hard difficulty" },
	{ _field_real, "imposs. enemy recharge#enemy shield recharge scale on impossible difficulty" },
	{ _field_real, "easy friend damage#friend damage multiplier on easy difficulty" },
	{ _field_real, "normal friend damage#friend damage multiplier on normal difficulty" },
	{ _field_real, "hard friend damage#friend damage multiplier on hard difficulty" },
	{ _field_real, "imposs. friend damage#friend damage multiplier on impossible difficulty" },
	{ _field_real, "easy friend vitality#friend maximum body vitality scale on easy difficulty" },
	{ _field_real, "normal friend vitality#friend maximum body vitality scale on normal difficulty" },
	{ _field_real, "hard friend vitality#friend maximum body vitality scale on hard difficulty" },
	{ _field_real, "imposs. friend vitality#friend maximum body vitality scale on impossible difficulty" },
	{ _field_real, "easy friend shield#friend maximum shield vitality scale on easy difficulty" },
	{ _field_real, "normal friend shield#friend maximum shield vitality scale on normal difficulty" },
	{ _field_real, "hard friend shield#friend maximum shield vitality scale on hard difficulty" },
	{ _field_real, "imposs. friend shield#friend maximum shield vitality scale on impossible difficulty" },
	{ _field_real, "easy friend recharge#friend shield recharge scale on easy difficulty" },
	{ _field_real, "normal friend recharge#friend shield recharge scale on normal difficulty" },
	{ _field_real, "hard friend recharge#friend shield recharge scale on hard difficulty" },
	{ _field_real, "imposs. friend recharge#friend shield recharge scale on impossible difficulty" },
	{ _field_real, "easy infection forms#toughness of infection forms (may be negative) on easy difficulty" },
	{ _field_real, "normal infection forms#toughness of infection forms (may be negative) on normal difficulty" },
	{ _field_real, "hard infection forms#toughness of infection forms (may be negative) on hard difficulty" },
	{ _field_real, "imposs. infection forms#toughness of infection forms (may be negative) on impossible difficulty" },
	FIELD_PAD(16),
	FIELD_EXPLANATION("ranged fire", "difficulty-affecting values for enemy ranged combat settings"),
	{ _field_real, "easy rate of fire#enemy rate of fire scale on easy difficulty" },
	{ _field_real, "normal rate of fire#enemy rate of fire scale on normal difficulty" },
	{ _field_real, "hard rate of fire#enemy rate of fire scale on hard difficulty" },
	{ _field_real, "imposs. rate of fire#enemy rate of fire scale on impossible difficulty" },
	{ _field_real, "easy projectile error#enemy projectile error scale, as a fraction of their base firing error. on easy difficulty" },
	{ _field_real, "normal projectile error#enemy projectile error scale, as a fraction of their base firing error. on normal difficulty" },
	{ _field_real, "hard projectile error#enemy projectile error scale, as a fraction of their base firing error. on hard difficulty" },
	{ _field_real, "imposs. projectile error#enemy projectile error scale, as a fraction of their base firing error. on impossible difficulty" },
	{ _field_real, "easy burst error#enemy burst error scale; reduces intra-burst shot distance. on easy difficulty" },
	{ _field_real, "normal burst error#enemy burst error scale; reduces intra-burst shot distance. on normal difficulty" },
	{ _field_real, "hard burst error#enemy burst error scale; reduces intra-burst shot distance. on hard difficulty" },
	{ _field_real, "imposs. burst error#enemy burst error scale; reduces intra-burst shot distance. on impossible difficulty" },
	{ _field_real, "easy new target delay#enemy new-target delay scale factor. on easy difficulty" },
	{ _field_real, "normal new target delay#enemy new-target delay scale factor. on normal difficulty" },
	{ _field_real, "hard new target delay#enemy new-target delay scale factor. on hard difficulty" },
	{ _field_real, "imposs. new target delay#enemy new-target delay scale factor. on impossible difficulty" },
	{ _field_real, "easy burst separation#delay time between bursts scale factor for enemies. on easy difficulty" },
	{ _field_real, "normal burst separation#delay time between bursts scale factor for enemies. on normal difficulty" },
	{ _field_real, "hard burst separation#delay time between bursts scale factor for enemies. on hard difficulty" },
	{ _field_real, "imposs. burst separation#delay time between bursts scale factor for enemies. on impossible difficulty" },
	{ _field_real, "easy target tracking#additional target tracking fraction for enemies. on easy difficulty" },
	{ _field_real, "normal target tracking#additional target tracking fraction for enemies. on normal difficulty" },
	{ _field_real, "hard target tracking#additional target tracking fraction for enemies. on hard difficulty" },
	{ _field_real, "imposs. target tracking#additional target tracking fraction for enemies. on impossible difficulty" },
	{ _field_real, "easy target leading#additional target leading fraction for enemies. on easy difficulty" },
	{ _field_real, "normal target leading#additional target leading fraction for enemies. on normal difficulty" },
	{ _field_real, "hard target leading#additional target leading fraction for enemies. on hard difficulty" },
	{ _field_real, "imposs. target leading#additional target leading fraction for enemies. on impossible difficulty" },
	{ _field_real, "easy overcharge chance#overcharge chance scale factor for enemies. on easy difficulty" },
	{ _field_real, "normal overcharge chance#overcharge chance scale factor for enemies. on normal difficulty" },
	{ _field_real, "hard overcharge chance#overcharge chance scale factor for enemies. on hard difficulty" },
	{ _field_real, "imposs. overcharge chance#overcharge chance scale factor for enemies. on impossible difficulty" },
	{ _field_real, "easy special fire delay#delay between special-fire shots (overcharge, banshee bombs) scale factor for enemies. on easy difficulty" },
	{ _field_real, "normal special fire delay#delay between special-fire shots (overcharge, banshee bombs) scale factor for enemies. on normal difficulty" },
	{ _field_real, "hard special fire delay#delay between special-fire shots (overcharge, banshee bombs) scale factor for enemies. on hard difficulty" },
	{ _field_real, "imposs. special fire delay#delay between special-fire shots (overcharge, banshee bombs) scale factor for enemies. on impossible difficulty" },
	{ _field_real, "easy guidance vs player#guidance velocity scale factor for all projectiles targeted on a player. on easy difficulty" },
	{ _field_real, "normal guidance vs player#guidance velocity scale factor for all projectiles targeted on a player. on normal difficulty" },
	{ _field_real, "hard guidance vs player#guidance velocity scale factor for all projectiles targeted on a player. on hard difficulty" },
	{ _field_real, "imposs. guidance vs player#guidance velocity scale factor for all projectiles targeted on a player. on impossible difficulty" },
	{ _field_real, "easy melee delay base#delay period added to all melee attacks, even when berserk. on easy difficulty" },
	{ _field_real, "normal melee delay base#delay period added to all melee attacks, even when berserk. on normal difficulty" },
	{ _field_real, "hard melee delay base#delay period added to all melee attacks, even when berserk. on hard difficulty" },
	{ _field_real, "imposs. melee delay base#delay period added to all melee attacks, even when berserk. on impossible difficulty" },
	{ _field_real, "easy melee delay scale#multiplier for all existing non-berserk melee delay times. on easy difficulty" },
	{ _field_real, "normal melee delay scale#multiplier for all existing non-berserk melee delay times. on normal difficulty" },
	{ _field_real, "hard melee delay scale#multiplier for all existing non-berserk melee delay times. on hard difficulty" },
	{ _field_real, "imposs. melee delay scale#multiplier for all existing non-berserk melee delay times. on impossible difficulty" },
	FIELD_PAD(16),
	FIELD_EXPLANATION("grenades", "difficulty-affecting values for enemy grenade behavior"),
	{ _field_real, "easy grenade chance scale#scale factor affecting the desicions to throw a grenade. on easy difficulty" },
	{ _field_real, "normal grenade chance scale#scale factor affecting the desicions to throw a grenade. on normal difficulty" },
	{ _field_real, "hard grenade chance scale#scale factor affecting the desicions to throw a grenade. on hard difficulty" },
	{ _field_real, "imposs. grenade chance scale#scale factor affecting the desicions to throw a grenade. on impossible difficulty" },
	{ _field_real, "easy grenade timer scale#scale factor affecting the delay period between grenades thrown from the same encounter (lower is more often). on easy difficulty" },
	{ _field_real, "normal grenade timer scale#scale factor affecting the delay period between grenades thrown from the same encounter (lower is more often). on normal difficulty" },
	{ _field_real, "hard grenade timer scale#scale factor affecting the delay period between grenades thrown from the same encounter (lower is more often). on hard difficulty" },
	{ _field_real, "imposs. grenade timer scale#scale factor affecting the delay period between grenades thrown from the same encounter (lower is more often). on impossible difficulty" },
	FIELD_PAD(16),
	FIELD_PAD(16),
	FIELD_PAD(16),
	FIELD_EXPLANATION("placement", "difficulty-affecting values for enemy placement"),
	{ _field_real, "easy major upgrade (normal)#fraction of actors upgraded to their major variant. on easy difficulty" },
	{ _field_real, "normal major upgrade (normal)#fraction of actors upgraded to their major variant. on normal difficulty" },
	{ _field_real, "hard major upgrade (normal)#fraction of actors upgraded to their major variant. on hard difficulty" },
	{ _field_real, "imposs. major upgrade (normal)#fraction of actors upgraded to their major variant. on impossible difficulty" },
	{ _field_real, "easy major upgrade (few)#fraction of actors upgraded to their major variant when mix = normal. on easy difficulty" },
	{ _field_real, "normal major upgrade (few)#fraction of actors upgraded to their major variant when mix = normal. on normal difficulty" },
	{ _field_real, "hard major upgrade (few)#fraction of actors upgraded to their major variant when mix = normal. on hard difficulty" },
	{ _field_real, "imposs. major upgrade (few)#fraction of actors upgraded to their major variant when mix = normal. on impossible difficulty" },
	{ _field_real, "easy major upgrade (many)#fraction of actors upgraded to their major variant when mix = many. on easy difficulty" },
	{ _field_real, "normal major upgrade (many)#fraction of actors upgraded to their major variant when mix = many. on normal difficulty" },
	{ _field_real, "hard major upgrade (many)#fraction of actors upgraded to their major variant when mix = many. on hard difficulty" },
	{ _field_real, "imposs. major upgrade (many)#fraction of actors upgraded to their major variant when mix = many. on impossible difficulty" },
	FIELD_EXPLANATION("vehicles", "difficulty-affecting values for vehicle driving/combat"),
	{ _field_real, "easy player vehicle ram chance#Chance of deciding to ram the player in a vehicle on easy difficulty" },
	{ _field_real, "normal player vehicle ram chance#Chance of deciding to ram the player in a vehicle on normal difficulty" },
	{ _field_real, "hard player vehicle ram chance#Chance of deciding to ram the player in a vehicle on hard difficulty" },
	{ _field_real, "imposs. player vehicle ram chance#Chance of deciding to ram the player in a vehicle on impossible difficulty" },
	FIELD_PAD(16),
	FIELD_PAD(16),
	FIELD_PAD(16),
	FIELD_PAD(84),
	FIELD_TERMINATOR
};

TAG_BLOCK(look_function_block, 16, sizeof(real), NULL, look_function_format, NULL)
{
	{ _field_real, "scale" },
	FIELD_TERMINATOR
};

TAG_BLOCK(player_control_block, 1, sizeof(s_game_globals_player_control), NULL, NULL, NULL)
{
	{ _field_real_fraction, "magnetism friction#how much the crosshair slows over enemies" },
	{ _field_real_fraction, "magnetism adhesion#how much the crosshair sticks to enemies" },
	{ _field_real_fraction, "inconsequential target scale#scales magnetism level for inconsequential targets like infection forms" },
	FIELD_PAD(12),
	FIELD_EXPLANATION("crosshair", ""),
	{ _field_real_point2d, "crosshair location#-1..1, 0 is middle of the screen" },
	FIELD_EXPLANATION("sprinting", ""),
	{ _field_real, "seconds to start#how long you must be pegged before you start sprinting" },
	{ _field_real, "seconds to full speed#how long you must sprint before you reach top speed" },
	{ _field_real, "decay rate#how fast being unpegged decays the timer (seconds per second)" },
	{ _field_real, "full speed multiplier#how much faster we actually go when at full sprint" },
	{ _field_real, "pegged magnitude#how far the stick needs to be pressed before being considered pegged" },
	{ _field_real, "pegged angular threshold#how far off straight up (in degrees) we consider pegged" },
	FIELD_PAD(8),
	FIELD_EXPLANATION("looking", ""),
	{ _field_real, "look default pitch rate:degrees" },
	{ _field_real, "look default yaw rate:degrees" },
	{ _field_real_fraction, "look peg threshold [0,1]#magnitude of yaw for pegged acceleration to kick in" },
	{ _field_real, "look yaw acceleration time:seconds#time for a pegged look to reach maximum effect" },
	{ _field_real, "look yaw acceleration scale#maximum effect of a pegged look (scales last value in the look function below)" },
	{ _field_real, "look pitch acceleration time:seconds#time for a pegged look to reach maximum effect" },
	{ _field_real, "look pitch acceleration scale#maximum effect of a pegged look (scales last value in the look function below)" },
	{ _field_real, "look autolevelling scale#1 is fast, 0 is none, >1 will probably be really fast" },
	FIELD_PAD(8),
	{ _field_real, "gravity_scale" },
	FIELD_PAD(2),
	{ _field_short_integer, "minimum autolevelling ticks#amount of time player needs to move and not look up or down for autolevelling to kick in" },
	{ _field_angle, "minimum angle for vehicle flipping#0 means the vehicle's up vector is along the ground, 90 means the up vector is pointing straight up:degrees" },
	{ _field_block, "look function", &look_function_block },
	{ _field_real, "minimum action hold time:seconds#time that player needs to press ACTION to register as a HOLD" },
	FIELD_TERMINATOR
};

TAG_BLOCK(camera_block, 1, sizeof(s_game_globals_camera), NULL, NULL, NULL)
{
	{ _field_tag_reference, "default unit camera track", &global_camera_track_reference },
	{ _field_real, "default change pause" },
	{ _field_real, "first person change pause" },
	{ _field_real, "following camera change pause" },
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(obsolete_sound_reference, NONE);

TAG_BLOCK(sound_block, NUMBER_OF_GLOBAL_SOUNDS, sizeof(struct tag_reference), NULL, format_global_sound, NULL)
{
	{ _field_tag_reference, "sound (OBSOLETE)", &obsolete_sound_reference },
	FIELD_TERMINATOR
};

TAG_BLOCK(armor_modifier_block, LONG_MAX, sizeof(s_armor_modifier_definition), NULL, NULL, NULL)
{
	{ _field_string_id, "name^" },
	{ _field_real, "damage multiplier" },
	FIELD_TERMINATOR
};

TAG_BLOCK(damage_group_block, LONG_MAX, sizeof(s_damage_group_definition), game_globals_damage_group_postprocess, NULL, NULL)
{
	{ _field_string_id, "name^" },
	{ _field_block, "armor modifiers", &armor_modifier_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(game_globals_damage_block, 1, sizeof(s_damage_globals_definition), game_globals_damage_globals_postprocess, NULL, NULL)
{
	{ _field_block, "damage groups", &damage_group_block },
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(global_dialogue_reference, AI_DIALOGUE_DEFINITION_TAG);

TAG_BLOCK(ai_globals_gravemind_block, 1, sizeof(s_ai_globals_gravemind_definition), NULL, NULL, NULL)
{
	{ _field_real, "min retreat time:secs" },
	{ _field_real, "ideal retreat time:secs" },
	{ _field_real, "max retreat time:secs" },
	FIELD_TERMINATOR
};

TAG_BLOCK(ai_globals_block, 1, sizeof(s_ai_globals_definition), NULL, NULL, NULL)
{
	{ _field_real, "danger broadly facing" },
	FIELD_PAD(4),
	{ _field_real, "danger shooting near" },
	FIELD_PAD(4),
	{ _field_real, "danger shooting at" },
	FIELD_PAD(4),
	{ _field_real, "danger extremely close" },
	FIELD_PAD(4),
	{ _field_real, "danger shield damage" },
	{ _field_real, "danger exetended shield damage" },
	{ _field_real, "danger body damage" },
	{ _field_real, "danger extended body damage" },
	FIELD_PAD(48),
	{ _field_tag_reference, "global dialogue tag", &global_dialogue_reference },
	{ _field_string_id, "default mission dialogue sound effect" },
	FIELD_PAD(20),
	{ _field_real, "jump down:wu/tick" },
	{ _field_real, "jump step:wu/tick" },
	{ _field_real, "jump crouch:wu/tick" },
	{ _field_real, "jump stand:wu/tick" },
	{ _field_real, "jump storey:wu/tick" },
	{ _field_real, "jump tower:wu/tick" },
	{ _field_real, "max jump down height down:wu" },
	{ _field_real, "max jump down height step:wu" },
	{ _field_real, "max jump down height crouch:wu" },
	{ _field_real, "max jump down height stand:wu" },
	{ _field_real, "max jump down height storey:wu" },
	{ _field_real, "max jump down height tower:wu" },
	{ _field_real_bounds, "hoist step:wus" },
	{ _field_real_bounds, "hoist crouch:wus" },
	{ _field_real_bounds, "hoist stand:wus" },
	FIELD_PAD(24),
	{ _field_real_bounds, "vault step:wus" },
	{ _field_real_bounds, "vault crouch:wus" },
	FIELD_PAD(48),
	{ _field_block, "gravemind properties", &ai_globals_gravemind_block },
	FIELD_PAD(48),
	{ _field_real, "scary target threhold#A target of this scariness is offically considered scary (by combat dialogue, etc.)" },
	{ _field_real, "scary weapon threhold#A weapon of this scariness is offically considered scary (by combat dialogue, etc.)" },
	{ _field_real, "player scariness" },
	{ _field_real, "berserking actor scariness" },
	FIELD_TERMINATOR
};

TAG_BLOCK(multiplayer_color_block, k_game_globals_maximum_multiplayer_colors, sizeof(real_rgb_color), NULL, NULL, NULL)
{
	{ _field_real_rgb_color, "color" },
	FIELD_TERMINATOR
};

TAG_BLOCK(multiplayer_ui_block, 1, sizeof(s_game_globals_multiplayer_ui), NULL, NULL, NULL)
{
	{ _field_tag_reference, "random player names", &global_multilingual_unicode_string_list_reference },
	{ _field_block, "obsolete profile colors", &multiplayer_color_block },
	{ _field_block, "team colors", &multiplayer_color_block },
	{ _field_tag_reference, "team names", &global_multilingual_unicode_string_list_reference },
	FIELD_TERMINATOR
};

TAG_ENUM(language_enum, k_language_count)
{
	"english",
	"japanese",
	"german",
	"french",
	"spanish",
	"italian",
	"korean",
	"chinese",
	"portuguese"
};

static TAG_REFERENCE_DEFINITION(multiplayer_globals_reference, MULTIPLAYER_GLOBALS_DEFINITION_TAG);

TAG_GROUP(globals, GAME_GLOBALS_DEFINITION_TAG, GAME_GLOBALS_VERSION, sizeof(s_game_globals), FLAG(_tag_group_is_part_of_scenario_bit), NONE, game_globals_postprocess)
{
	FIELD_PAD(172),
	{ _field_long_enum, "language", &language_enum },
	{ _field_block, "havok cleanup resources", &havok_cleanup_resources_block },
	{ _field_block, "collision damage", &collision_damage_block },
	{ _field_block, "sound globals", &sound_globals_block },
	{ _field_block, "ai globals", &ai_globals_block },
	{ _field_block, "damage table", &game_globals_damage_block },
	{ _field_block, "", &g_null_block },
	{ _field_block, "sounds", &sound_block },
	{ _field_block, "camera", &camera_block },
	{ _field_block, "player control", &player_control_block },
	{ _field_block, "difficulty", &difficulty_block },
	{ _field_block, "grenades", &grenades_block },
	{ _field_block, "rasterizer data", &rasterizer_data_block },
	{ _field_block, "interface tags", &interface_tag_references },
	{ _field_block, "@weapon list (update _weapon_list enum in game_globals.h)", &cheat_weapons_block },
	{ _field_block, "@cheat powerups", &cheat_powerups_block },
	{ _field_block, "@multiplayer information", &multiplayer_information_block },
	{ _field_block, "@player information", &player_information_block },
	{ _field_block, "@player representation", &player_representation_block },
	{ _field_block, "falling damage", &falling_damage_block },
	{ _field_block, "old materials", &old_materials_block },
	{ _field_block, "materials", &materials_block, 'sort' },
	{ _field_block, "multiplayer UI", &multiplayer_ui_block },
	{ _field_block, "profile colors", &multiplayer_color_block },
	{ _field_tag_reference, "multiplayer globals", &multiplayer_globals_reference },
	{ _field_block, "runtime level data", &runtime_levels_definition_block },
	{ _field_block, "ui level data", &ui_levels_definition_block },
	FIELD_EXPLANATION("Default global lighting", ""),
	{ _field_tag_reference, "default global lighting", &global_lighting_variables_reference },
	FIELD_PAD(252),
	FIELD_TERMINATOR
};

#endif // TAG_BUILD

/* ---------- code */

#ifdef TAG_BUILD

wchar_t *format_player_representation(long tag_index, tag_block *block, long block_index, wchar_t *string, long string_size)
{
	match_assert(THIS_FILE, 212, block_index>=0 && block_index<k_player_character_type_count);

	return csstrnzcpy(string, c_string_resource(global_player_character_type_names[block_index]).c_str(), string_size);
}

static wchar_t *format_old_material_definition(long tag_index, tag_block *block, long material_index, wchar_t *string, long string_size)
{
	match_assert(THIS_FILE, 226, material_index>=0 && material_index<NUMBER_OF_MATERIAL_TYPES);

	return csstrnzcpy(string, c_string_resource(global_material_type_strings[material_index]).c_str(), string_size);
}

static wchar_t *format_vertex_shader_reference(long tag_index, tag_block *block, long shader_index, wchar_t *string, long string_size)
{
	csstrnzcpy(string, c_string_resource(global_vertex_shader_names[shader_index]).c_str(), string_size);

	return string;
}

static wchar_t *format_grenade_block(long tag_index, tag_block *block, long index, wchar_t *string, long string_size)
{
	match_assert(THIS_FILE, 696, index>=0 && index<global_grenade_type_enum.count);

	csstrnzcpy(string, c_string_resource(global_grenade_type_enum.strings[index]).c_str(), string_size);

	return string;
}

static wchar_t *look_function_format(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size)
{
	csnzprintf(string, string_size, L"%.3f, %.3f", block->count > 1 ? (real)element_index / (real)(block->count - 1) : 1.0f, *TAG_BLOCK_GET_ELEMENT(block, element_index, real));

	return string;
}

static wchar_t *format_global_sound(long tag_index, tag_block *block, long sound_index, wchar_t *string, long string_size)
{
	match_assert(THIS_FILE, 904, sound_index>=0 && sound_index<NUMBER_OF_GLOBAL_SOUNDS);

	return csstrnzcpy(string, c_string_resource(global_sound_names[sound_index]).c_str(), string_size);
}

static bool damage_armor_modifier_compare_proc(void const *a, void const *b, void const *data)
{
	return ((s_armor_modifier_definition const *)a)->name > ((s_armor_modifier_definition const *)b)->name;
}

static bool damage_group_compare_proc(void const *a, void const *b, void const *data)
{
	return ((s_damage_group_definition const *)a)->name > ((s_damage_group_definition const *)b)->name;
}

static bool game_globals_damage_group_postprocess(long tag_index, void *element, bool for_editing)
{
	bool success = true;

	if (!for_editing)
	{
		s_damage_group_definition *damage_group = (s_damage_group_definition *)element;

		qsort_elements(match_assert_return(THIS_FILE, 958, tag_block_get_address(&damage_group->armor_modifiers)), damage_group->armor_modifiers.count, sizeof(s_armor_modifier_definition), damage_armor_modifier_compare_proc, NULL);
	}

	return success;
}

static bool game_globals_damage_globals_postprocess(long tag_index, void *element, bool for_editing)
{
	bool success = true;

	if (!for_editing)
	{
		s_damage_globals_definition *damage_globals = (s_damage_globals_definition *)element;

		qsort_elements(match_assert_return(THIS_FILE, 996, tag_block_get_address(&damage_globals->damage_groups)), damage_globals->damage_groups.count, sizeof(s_damage_group_definition), damage_group_compare_proc, NULL);
	}

	return success;
}

static bool material_reference_inherit(tag_reference const *parent, tag_reference *child)
{
	bool inherited = false;

	if (parent->name_length != 0 && child->name_length == 0)
	{
		tag_reference_copy(parent, child);
		inherited = true;
	}

	return inherited;
}

inline ENUM_POSTFIX_INCREMENT(e_sweetener_inheritance_bit)

static void recursive_material_inherit(s_game_globals *game_globals, c_global_material_type parent_type, short depth)
{
	c_global_material_type material_type;

	for (material_type.m_index = 0; material_type.m_index < game_globals->materials.count; material_type.m_index++)
	{
		s_global_material_definition *material = TAG_BLOCK_GET_ELEMENT(&game_globals->materials, material_type.m_index, s_global_material_definition);

		if (material->parent_type == parent_type)
		{
			material->inheritance_depth = depth;
			if (material->parent_type.valid())
			{
				s_global_material_definition const *parent = TAG_BLOCK_GET_ELEMENT(&game_globals->materials, material->parent_type.m_index, s_global_material_definition);

				material->flags.set_unsafe(parent->flags.get_unsafe() | material->flags.get_unsafe());
				if (material->old_material_physics.name_length == 0)
				{
					tag_reference_copy(&parent->old_material_physics, &material->old_material_physics);
				}
				if (material->breakable_surface.name_length == 0)
				{
					tag_reference_copy(&parent->breakable_surface, &material->breakable_surface);
				}
				if (material->general_armor == _string_id_empty_string)
				{
					material->general_armor = parent->general_armor;
				}
				if (material->specific_armor == _string_id_empty_string)
				{
					material->specific_armor = parent->specific_armor;
				}
				if (material->physics_properties.friction <= 0.0f)
				{
					material->physics_properties.friction = parent->physics_properties.friction;
				}
				if (material->physics_properties.restitution <= 0.0f)
				{
					material->physics_properties.restitution = parent->physics_properties.restitution;
				}
				if (material->physics_properties.density <= 0.0f)
				{
					material->physics_properties.density = parent->physics_properties.density;
				}
				if (material->material_effects.name_length == 0)
				{
					tag_reference_copy(&parent->material_effects, &material->material_effects);
				}

				/* the melee sweeteners of a material are its medium ones, if it has none of its own */
				if (!material->sweeteners.inheritance_flags.test(_sweetener_inheritance_sound_melee_bit))
				{
					material_reference_inherit(&material->sweeteners.sound[_medium_sweetener], &material->sweeteners.melee_sound);
				}
				if (!material->sweeteners.inheritance_flags.test(_sweetener_inheritance_effect_melee_bit))
				{
					material_reference_inherit(&material->sweeteners.effect[_medium_sweetener], &material->sweeteners.melee_effect);
				}
				for (e_sweetener_inheritance_bit sweetener_index = _sweetener_inheritance_sound_small_bit; sweetener_index < k_number_of_sweetener_inheritance_bits; sweetener_index++)
				{
					if (!material->sweeteners.inheritance_flags.test(sweetener_index))
					{
						material_reference_inherit(&parent->sweeteners.sound[sweetener_index], &material->sweeteners.sound[sweetener_index]);
					}
				}
			}
			recursive_material_inherit(game_globals, material_type, depth + 1);
		}
	}
}

static void game_globals_postprocess_materials(s_game_globals *game_globals)
{
	c_global_material_type material_type;

	if (game_globals->materials.count == 0)
	{
		error(_error_silent, "fixed up an out of date globals tag");
		tag_block_add_element(&game_globals->materials);
	}

	for (material_type.m_index = 0; material_type.m_index < game_globals->materials.count; material_type.m_index++)
	{
		s_global_material_definition *material = TAG_BLOCK_GET_ELEMENT(&game_globals->materials, material_type.m_index, s_global_material_definition);

		material->inheritance_depth = 0;
		material->parent_type = global_material_name_resolve_internal(game_globals, material->parent_name);
		if (material->parent_type.m_index == NONE && (material->physics_properties.friction <= 0.0f || material->physics_properties.restitution <= 0.0f || material->physics_properties.density <= 0.0f))
		{
			s_material_physics_properties original_physics_properties = material->physics_properties;

			if (material->physics_properties.friction <= 0.0f)
			{
				material->physics_properties.friction = 0.5f;
			}
			if (material->physics_properties.restitution <= 0.0f)
			{
				material->physics_properties.restitution = 0.5f;
			}
			if (material->physics_properties.density <= 0.0f)
			{
				material->physics_properties.density = 1000.0f;
			}
			error(_error_silent, "fixed root material '%s' invalid physics properties (f%.3f, r%.3f, d%5.2f)->(f%.3f, r%.3f, d%5.2f)",
				string_id_get_string_const(material->material_name),
				original_physics_properties.friction,
				original_physics_properties.restitution,
				original_physics_properties.density,
				material->physics_properties.friction,
				material->physics_properties.restitution,
				material->physics_properties.density);
		}
	}
	recursive_material_inherit(game_globals, k_global_material_type_invalid, 0);
}

static bool game_globals_postprocess(long tag_index, bool for_editing)
{
	s_game_globals *game_globals = (s_game_globals *)tag_get(GAME_GLOBALS_DEFINITION_TAG, tag_index);
	bool success = true;

	if (!for_editing)
	{
		match_assert(THIS_FILE, 1445, game_globals);

		game_globals->language = runtime_platform_get_language();
		if (game_globals->havok_cleanup_resources.count == 0)
		{
			tag_block_resize(&game_globals->havok_cleanup_resources, 1);
		}
		if (game_globals->ai_globals.count > 0)
		{
		}
		else
		{
			error(_error_silent, "game globals didn't specify ai globals");
			success = false;
		}
		if (game_globals->damage_table.count > 0)
		{
		}
		else
		{
			tag_block_add_element(&game_globals->damage_table);
		}
		game_globals_postprocess_materials(game_globals);

		if (game_globals->player_control.count > 0)
		{
			s_game_globals_player_control *player_control = TAG_BLOCK_GET_ELEMENT(&game_globals->player_control, 0, s_game_globals_player_control);

			if (player_control->minimum_action_hold_time <= 0.0f)
			{
				player_control->minimum_action_hold_time = DEFAULT_MINIMUM_ACTION_HOLD_TIME;
			}
		}
		else
		{
			error(_error_silent, "game globals didn't specify player control constants");
			success = false;
		}
		if (game_globals->difficulty_information.count > 0)
		{
		}
		else
		{
			error(_error_silent, "game globals didn't specify difficulty information");
			success = false;
		}
		if (game_globals->multiplayer_information.count > 0)
		{
		}
		else
		{
			error(_error_silent, "game globals didn't specify multiplayer information");
			success = false;
		}
		if (game_globals->player_information.count > 0)
		{
		}
		else
		{
			error(_error_silent, "game globals didn't specify player information");
			success = false;
		}
		if (game_globals->falling_damage.count > 0)
		{
			s_game_globals_falling_damage *falling_damage = TAG_BLOCK_GET_ELEMENT(&game_globals->falling_damage, 0, s_game_globals_falling_damage);

			falling_damage->runtime_maximum_falling_velocity = square_root(2.0f * DEFAULT_GRAVITY * falling_damage->maximum_distance);
			falling_damage->runtime_minimum_damage_velocity = square_root(2.0f * DEFAULT_GRAVITY * falling_damage->falling_distance_lower_bound);
			falling_damage->runtime_maximum_damage_velocity = square_root(2.0f * DEFAULT_GRAVITY * falling_damage->falling_distance_upper_bound);
		}
		else
		{
			error(_error_silent, "game globals didn't specify falling damage");
			success = false;
		}
		if (game_globals->player_representation.count < k_player_character_type_count)
		{
			error(_error_silent, "game globals didn't specify player representation info for all character types");
			success = false;
		}
		if (game_globals->rasterizer_data.count > 0)
		{
		}
		else
		{
			error(_error_silent, "game globals didn't specify rasterizer data");
			success = false;
		}
		if (game_globals->grenades.count == 0 || game_globals->grenades.count == k_unit_grenade_types_count)
		{
		}
		else
		{
			error(_error_silent, "game globals didn't specify exactly %d grenades", k_unit_grenade_types_count);
			success = false;
		}
		if (game_globals->sound_globals.count > 0 || tag_block_add_element(&game_globals->sound_globals) != NONE)
		{
			s_sound_globals_definition *sound_globals = GAME_GLOBALS_GET_BLOCK_ELEMENT(game_globals, sound_globals, 0, s_sound_globals_definition);

			match_assert(THIS_FILE, 1592, sound_globals);
			resolve_tag_reference(&sound_globals->sound_classes_reference);
			resolve_tag_reference(&sound_globals->sound_combat_dialogue_constants_reference);
			if (sound_globals->sound_classes_reference.index == NONE)
			{
				sound_globals->sound_classes_reference.index = tag_loaded(SOUND_CLASS_GROUP_TAG, DEFAULT_SOUND_CLASSES_NAME);
				if (sound_globals->sound_classes_reference.index == NONE)
				{
					error(_error_silent, "### WARNING: creating a default sound_classes tag");
					sound_globals->sound_classes_reference.index = tag_new(SOUND_CLASS_GROUP_TAG, DEFAULT_SOUND_CLASSES_NAME);
				}
				if (sound_globals->sound_classes_reference.index != NONE && sound_classes_tag_fixup(sound_globals->sound_classes_reference.index))
				{
					tag_reference_set(&sound_globals->sound_classes_reference, SOUND_CLASS_GROUP_TAG, DEFAULT_SOUND_CLASSES_NAME);
				}
				else
				{
					error(_error_silent, "couldn't add sound classes to sound globals");
					success = false;
				}
			}
		}
		else
		{
			error(_error_silent, "couldn't add sound globals to game globals");
			success = false;
		}
	}

	return success;
}

void game_globals_discard_unused_resources(e_scenario_type scenario_type, s_game_globals *game_globals)
{
	match_assert(THIS_FILE, 1635, game_globals);

	long multiplayer_globals_index = tag_load(MULTIPLAYER_GLOBALS_DEFINITION_TAG, game_globals->multiplayer_globals.name, FLAG(_tag_load_without_children_bit));

	if (multiplayer_globals_index != NONE)
	{
		s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, multiplayer_globals_index);

		if (scenario_type == _scenario_type_main_menu || scenario_type == _scenario_type_solo)
		{
			tag_block_resize(&multiplayer_globals->runtime, 0);
		}
		if (scenario_type == _scenario_type_solo)
		{
			tag_block_resize(&multiplayer_globals->universal, 0);
		}
		resolve_tag_reference(&game_globals->multiplayer_globals);
	}

	if (scenario_type == _scenario_type_main_menu || global_scenario_quick_load_get())
	{
		tag_block_resize(&game_globals->materials, 1);
	}

	switch (scenario_type)
	{
	case _scenario_type_main_menu:
		tag_block_resize(&game_globals->grenades, 0);
		tag_block_resize(&game_globals->player_representation, 0);
		tag_block_resize(&game_globals->cheat_powerups, 0);
		tag_block_resize(&game_globals->multiplayer_information, 0);
		tag_block_resize(&game_globals->multiplayer_ui, 0);
		{
			s_game_globals_interface_tag_references *interface_tag_references = GAME_GLOBALS_GET_BLOCK_ELEMENT(game_globals, interface_tag_references, 0, s_game_globals_interface_tag_references);

			if (interface_tag_references)
			{
				tag_reference_set(&interface_tag_references->singleplayer_scenario_user_interface_globals, NONE, "");
				tag_reference_set(&interface_tag_references->multiplayer_scenario_user_interface_globals, NONE, "");
			}
		}
		break;
	case _scenario_type_solo:
		tag_block_resize(&game_globals->ui_levels, 0);
		tag_block_resize(&game_globals->cheat_powerups, 0);
		tag_block_resize(&game_globals->multiplayer_information, 0);
		tag_block_resize(&game_globals->multiplayer_ui, 0);
		{
			s_game_globals_interface_tag_references *interface_tag_references = GAME_GLOBALS_GET_BLOCK_ELEMENT(game_globals, interface_tag_references, 0, s_game_globals_interface_tag_references);

			if (interface_tag_references)
			{
				tag_reference_set(&interface_tag_references->mainmenu_scenario_user_interface_globals, NONE, "");
				tag_reference_set(&interface_tag_references->multiplayer_scenario_user_interface_globals, NONE, "");
			}
		}
		break;
	case _scenario_type_multiplayer:
		tag_block_resize(&game_globals->ui_levels, 0);
		{
			s_game_globals_interface_tag_references *interface_tag_references = GAME_GLOBALS_GET_BLOCK_ELEMENT(game_globals, interface_tag_references, 0, s_game_globals_interface_tag_references);

			if (interface_tag_references)
			{
				tag_reference_set(&interface_tag_references->mainmenu_scenario_user_interface_globals, NONE, "");
				tag_reference_set(&interface_tag_references->singleplayer_scenario_user_interface_globals, NONE, "");
			}
		}
		break;
	case _scenario_type_multiplayer_shared:
	case _scenario_type_single_player_shared:
		tag_block_resize(&game_globals->ui_levels, 0);
		{
			s_game_globals_interface_tag_references *interface_tag_references = GAME_GLOBALS_GET_BLOCK_ELEMENT(game_globals, interface_tag_references, 0, s_game_globals_interface_tag_references);

			if (interface_tag_references)
			{
				tag_reference_set(&interface_tag_references->mainmenu_scenario_user_interface_globals, NONE, "");
			}
		}
		break;
	}

	if (game_globals->player_representation.count >= k_player_character_type_count && g_cache_file_build_in_progress)
	{
		if (!global_scenario_load_multiplayer_characters)
		{
			s_game_globals_player_representation *spartan = TAG_BLOCK_GET_ELEMENT(&game_globals->player_representation, _player_character_type_spartan, s_game_globals_player_representation);
			s_game_globals_player_representation *elite = TAG_BLOCK_GET_ELEMENT(&game_globals->player_representation, _player_character_type_elite, s_game_globals_player_representation);

			tag_reference_set(&spartan->first_person_hands, RENDER_MODEL_DEFINITION_TAG, "");
			tag_reference_set(&spartan->first_person_body, RENDER_MODEL_DEFINITION_TAG, "");
			tag_reference_set(&spartan->third_person_unit, UNIT_DEFINITION_TAG, "");
			tag_reference_set(&elite->first_person_hands, RENDER_MODEL_DEFINITION_TAG, "");
			tag_reference_set(&elite->first_person_body, RENDER_MODEL_DEFINITION_TAG, "");
			tag_reference_set(&elite->third_person_unit, UNIT_DEFINITION_TAG, "");
		}
		if (!global_scenario_load_masterchief)
		{
			s_game_globals_player_representation *masterchief = TAG_BLOCK_GET_ELEMENT(&game_globals->player_representation, _player_character_type_masterchief, s_game_globals_player_representation);

			tag_reference_set(&masterchief->first_person_hands, RENDER_MODEL_DEFINITION_TAG, "");
			tag_reference_set(&masterchief->first_person_body, RENDER_MODEL_DEFINITION_TAG, "");
			tag_reference_set(&masterchief->third_person_unit, UNIT_DEFINITION_TAG, "");
		}
		if (!global_scenario_load_dervish)
		{
			s_game_globals_player_representation *dervish = TAG_BLOCK_GET_ELEMENT(&game_globals->player_representation, _player_character_type_dervish, s_game_globals_player_representation);

			tag_reference_set(&dervish->first_person_hands, RENDER_MODEL_DEFINITION_TAG, "");
			tag_reference_set(&dervish->first_person_body, RENDER_MODEL_DEFINITION_TAG, "");
			tag_reference_set(&dervish->third_person_unit, UNIT_DEFINITION_TAG, "");
		}
	}
}

#endif // TAG_BUILD

char const *material_get_name(short material_type)
{
	if (material_type != NONE)
	{
		match_assert(THIS_FILE, 1797, material_type>=0 && material_type<NUMBER_OF_MATERIAL_TYPES);

		return global_material_type_strings[material_type];
	}
	else
	{
		return "NONE";
	}
}

real game_difficulty_get_value(short value_type)
{
	return game_difficulty_get_value_by_difficulty(value_type, game_difficulty_level_get());
}

static real game_difficulty_get_value_by_difficulty(short value_type, short difficulty)
{
	real value = 1.0f;
	s_game_globals *game_globals = scenario_get_game_globals();

	match_assert(THIS_FILE, 1814, (value_type >= 0) && (value_type < NUMBER_OF_GAME_DIFFICULTY_VALUES));

	if (game_globals)
	{
		s_game_globals_difficulty_information *information = GAME_GLOBALS_GET_BLOCK_ELEMENT(game_globals, difficulty_information, 0, s_game_globals_difficulty_information);

		if (information)
		{
			difficulty = PIN(difficulty, 0, k_campaign_difficulty_levels_count - 1);
			value = information->game_difficulty_values[value_type][difficulty];
		}
	}

	return value;
}

real game_difficulty_get_team_value(short value_type, short team_index)
{
	short difficulty = game_difficulty_level_get();

	if (game_is_multiplayer())
	{
		difficulty = _campaign_difficulty_level_normal;
	}
	else if (game_is_campaign() && !game_team_is_enemy(_campaign_team_player, team_index))
	{
		match_assert(THIS_FILE, 1849, (value_type >= 0) && (value_type < NUMBER_OF_GAME_DIFFICULTY_VALUES));

		if (global_difficulty_friend_settings[value_type] == NONE)
		{
			difficulty = _campaign_difficulty_level_normal;
		}
		else
		{
			value_type = global_difficulty_friend_settings[value_type];
		}
	}

	return game_difficulty_get_value_by_difficulty(value_type, difficulty);
}

long game_globals_get_weapon(s_game_globals *globals, long weapon_index)
{
	s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, globals->multiplayer_globals.index);
	s_multiplayer_runtime_globals_definition *runtime_globals = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1874, multiplayer_globals)->runtime, 0, s_multiplayer_runtime_globals_definition);
	tag_reference *reference = TAG_BLOCK_GET_ELEMENT(&runtime_globals->weapons, weapon_index, tag_reference);
	match_assert(THIS_FILE, 1876, reference);
	long weapon_definition_index = reference->index;

	return weapon_definition_index;
}

e_language get_map_language(void)
{
	e_language language = _language_english;
	struct scenario *scenario = global_scenario_try_and_get();

	if (scenario)
	{
		s_game_globals *globals = scenario_get_game_globals();

		if (globals->language >= 0 && globals->language < k_language_count)
		{
			language = globals->language;
		}
	}

	return language;
}
