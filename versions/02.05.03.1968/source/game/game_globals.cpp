/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/color_table_group.h"
#include "cache/cache_files.h"
#include "camera/camera_track_definitions.h"
#include "cseries/cseries_errors.h"
#include "cseries/sort.h"
#include "effects/effect_definitions.h"
#include "game/campaign.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/materials.h"
#include "interface/hud_definitions.h"
#include "interface/interface.h"
#include "interface/meter_definitions.h"
#include "interface/weapon_hud_interface_definition.h"
#include "items/equipment_definitions.h"
#include "items/item_definitions.h"
#include "items/projectile_definitions.h"
#include "math/real_math.h"
#include "objects/damage_effect_definitions.h"
#include "physics/breakable_surfaces.h"
#include "physics/physics_constants.h"
#include "scenario/scenario.h"
#include "shaders/old_shader_definitions.h"
#include "sound/sound_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/text_group.h"
#include "units/units.h"

#include <limits.h>
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\game\\game_globals.cpp"

#ifdef TAG_BUILD

enum
{
	GAME_GLOBALS_VERSION = 3,
	NUMBER_OF_RASTERIZER_DATA_FLAGS = 1,
	DEFAULT_WEAPON_SWAP_TICKS = 5
};

enum
{
	_global_sound_enter_water = 0,
	_global_sound_leave_water,
	NUMBER_OF_GLOBAL_SOUNDS
};

#endif // TAG_BUILD

/* ---------- prototypes */

#ifdef TAG_BUILD
static char *format_old_material_definition(long tag_index, tag_block *block, long material_index, char *string);
static char *format_grenade_block(long tag_index, tag_block *block, long index, char *string);
static char *look_function_format(long tag_index, tag_block *block, long element_index, char *string);
static char *format_global_sound(long tag_index, tag_block *block, long sound_index, char *string);
static bool damage_armor_modifier_compare_proc(void const *a, void const *b, void const *data);
static bool damage_group_compare_proc(void const *a, void const *b, void const *data);
static bool game_globals_damage_group_postprocess(long tag_index, void *element, bool for_editing);
static bool game_globals_damage_globals_postprocess(long tag_index, void *element, bool for_editing);
static void recursive_material_inherit(s_game_globals *game_globals, s_global_material_index parent_index, short depth);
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

extern tag_block_definition materials_block;

enum_definition global_material_type_enum =
{
	NUMBER_OF_MATERIAL_TYPES,
	global_material_type_strings
};

static TAG_REFERENCE_DEFINITION(old_particle_reference, OLD_PARTICLE_DEFINITION_TAG);

TAG_FLAGS(old_breakable_surface_particle_effect_flags, NUMBER_OF_BREAKABLE_SURFACE_PARTICLE_EFFECT_FLAGS)
{
	"interpolate color in hsv",
	"...more colors"
};

TAG_BLOCK(old_breakable_surface_particle_effect_block, MAXIMUM_PARTICLE_EFFECTS_PER_BREAKABLE_SURFACE_DEFINITION, sizeof(breakable_surface_particle_effect), NULL, NULL, NULL)
{
	{ _field_tag_reference, "particle type^", &old_particle_reference },
	{ _field_long_flags, "flags", &old_breakable_surface_particle_effect_flags },
	{ _field_real, "density:world units" },
	{ _field_real_bounds, "velocity scale#scales initial velocity" },
	FIELD_PAD(4),
	{ _field_angle_bounds, "angular velocity:degrees per second" },
	FIELD_PAD(8),
	{ _field_real_bounds, "radius:world units#particle radius" },
	FIELD_PAD(8),
	{ _field_real_argb_color, "tint lower bound" },
	{ _field_real_argb_color, "tint upper bound" },
	FIELD_PAD(28),
	FIELD_TERMINATOR
};

TAG_BLOCK(old_materials_block, NUMBER_OF_MATERIAL_TYPES, sizeof(material_definition), NULL, format_old_material_definition, NULL)
{
	FIELD_PAD(4),
	{ _field_string_id, "new material name" },
	FIELD_PAD(92),
	FIELD_PAD(48),
	FIELD_EXPLANATION("vehicle terrain parameters", "the following fields modify the way a vehicle drives over terrain of this material type."),
	{ _field_real, "ground friction scale#fraction of original velocity parallel to the ground after one tick" },
	{ _field_real, "ground friction normal k1 scale#cosine of angle at which friction falls off" },
	{ _field_real, "ground friction normal k0 scale#cosine of angle at which friction is zero" },
	{ _field_real, "ground depth scale#depth a point mass rests in the ground" },
	{ _field_real, "ground damp fraction scale#fraction of original velocity perpendicular to the ground after one tick" },
	FIELD_PAD(76),
	FIELD_PAD(480),
	FIELD_EXPLANATION("breakable surface parameters", ""),
	{ _field_real, "maximum vitality" },
	FIELD_PAD(8),
	FIELD_PAD(4),
	{ _field_tag_reference, "effect", &global_effect_reference },
	{ _field_tag_reference, "sound", &global_sound_reference },
	FIELD_PAD(24),
	{ _field_block, "particle effects", &old_breakable_surface_particle_effect_block },
	FIELD_PAD(60),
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
	{ _field_tag_reference, "flag", &global_item_reference },
	{ _field_tag_reference, "unit", &unit_reference },
	{ _field_block, "vehicles", &vehicles_block },
	{ _field_tag_reference, "hill shader", &global_shader_reference_old },
	{ _field_tag_reference, "flag shader", &global_shader_reference_old },
	{ _field_tag_reference, "ball", &global_item_reference },
	{ _field_block, "sounds", &sounds_block },
	FIELD_PAD(56),
	FIELD_TERMINATOR
};

TAG_BLOCK(player_information_block, 1, sizeof(s_game_globals_player_information), NULL, NULL, NULL)
{
	{ _field_tag_reference, "unit", &unit_reference },
	FIELD_PAD(28),
	{ _field_real, "walking speed:world units per second" },
	{ _field_real, "\"double speed\" multiplier:[1.0,+inf]" },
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
	FIELD_PAD(44),
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(first_person_hands_reference, RENDER_MODEL_DEFINITION_TAG);

TAG_BLOCK(first_person_interface_block, 1, sizeof(s_game_globals_first_person_interface), NULL, NULL, NULL)
{
	{ _field_tag_reference, "first person hands", &first_person_hands_reference },
	{ _field_tag_reference, "base bitmap", &global_bitmap_reference },
	{ _field_tag_reference, "shield meter", &global_meter_reference },
	{ _field_point2d, "shield meter origin" },
	{ _field_tag_reference, "body meter", &global_meter_reference },
	{ _field_point2d, "body meter origin" },
	{ _field_tag_reference, "night-vision OFF->ON effect", &global_effect_reference },
	{ _field_tag_reference, "night-vision ON->OFF effect", &global_effect_reference },
	FIELD_PAD(88),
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

TAG_FLAGS(rasterizer_data_flags, NUMBER_OF_RASTERIZER_DATA_FLAGS)
{
	"tint edge density"
};

TAG_BLOCK(rasterizer_data_block, 1, sizeof(s_game_globals_rasterizer_data), NULL, NULL, NULL)
{
	FIELD_EXPLANATION("function textures", "Used internally by the rasterizer. (Do not change unless you know what you're doing!)"),
	{ _field_tag_reference, "distance attenuation", &global_bitmap_reference },
	{ _field_tag_reference, "vector normalization", &global_bitmap_reference },
	{ _field_tag_reference, "atmospheric fog density", &global_bitmap_reference },
	{ _field_tag_reference, "planar fog density", &global_bitmap_reference },
	{ _field_tag_reference, "linear corner fade#used for shadows", &global_bitmap_reference },
	{ _field_tag_reference, "active camouflage distortion", &global_bitmap_reference },
	{ _field_tag_reference, "glow", &global_bitmap_reference },
	FIELD_PAD(60),
	FIELD_EXPLANATION("default textures", "Used internally by the rasterizer - additive, multiplicative, detail, vector. (Do not change ever, period.)"),
	{ _field_tag_reference, "default 2D", &global_bitmap_reference },
	{ _field_tag_reference, "default 3D", &global_bitmap_reference },
	{ _field_tag_reference, "default cube map", &global_bitmap_reference },
	FIELD_EXPLANATION("experimental textures", "Used internally by the rasterizer. (Used by Bernie's experimental shaders.)"),
	{ _field_tag_reference, "test 0", &global_bitmap_reference_optional },
	{ _field_tag_reference, "test 1", &global_bitmap_reference_optional },
	{ _field_tag_reference, "test 2", &global_bitmap_reference_optional },
	{ _field_tag_reference, "test 3", &global_bitmap_reference_optional },
	FIELD_EXPLANATION("video effect textures", "Used in cinematics."),
	{ _field_tag_reference, "video scanline map", &global_bitmap_reference },
	{ _field_tag_reference, "video noise map", &global_bitmap_reference },
	FIELD_PAD(52),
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
	{ _field_tag_reference, "distance attenuation 2D#the pc can't use 3d textures, so we use this instead", &global_bitmap_reference },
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
	{ _field_tag_reference, "localization", &global_string_list_reference },
	{ _field_tag_reference, "hud digits definition", &global_hud_number_reference },
	{ _field_tag_reference, "motion sensor blip bitmap", &global_bitmap_reference },
	{ _field_tag_reference, "interface goo map1", &global_bitmap_reference },
	{ _field_tag_reference, "interface goo map2", &global_bitmap_reference },
	{ _field_tag_reference, "interface goo map3", &global_bitmap_reference },
	FIELD_PAD(48),
	FIELD_TERMINATOR
};

TAG_BLOCK(cheat_weapons_block, 20, sizeof(s_game_globals_tag_reference), NULL, NULL, NULL)
{
	{ _field_tag_reference, "weapon^", &global_item_reference },
	FIELD_TERMINATOR
};

TAG_BLOCK(cheat_powerups_block, 20, sizeof(s_game_globals_tag_reference), NULL, NULL, NULL)
{
	{ _field_tag_reference, "powerup^", &global_equipment_reference },
	FIELD_TERMINATOR
};

TAG_BLOCK(grenades_block, NUMBER_OF_UNIT_GRENADE_TYPES, sizeof(s_game_globals_grenade), NULL, format_grenade_block, NULL)
{
	{ _field_short_integer, "maximum count" },
	FIELD_PAD(2),
	{ _field_tag_reference, "throwing effect", &global_effect_reference },
	{ _field_tag_reference, "hud interface", &global_grenade_hud_interface_reference },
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
	FIELD_PAD(16),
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
	FIELD_PAD(20),
	FIELD_EXPLANATION("sprinting", ""),
	{ _field_real, "sprint speed scale#%increase in speed when sprinting" },
	{ _field_real, "sprint begin time:seconds#number of seconds of running before you start sprinting" },
	{ _field_real, "sprint end time:seconds#number of seconds of running before you reach full speed" },
	{ _field_real, "sprint turn penalty scale#penalty for 180 degree turn, interpolated based on actual turn" },
	{ _field_real, "sprint decay scale:per second#percentage decay per second when dropping out of sprinting state" },
	{ _field_long_integer, "sprint max airborne ticks:ticks#ticks you can sprint in the air" },
	{ _field_real, "sprint minimum speed#minimum speed to kick in sprinting" },
	FIELD_PAD(4),
	{ _field_real, "look acceleration time:seconds#time for a pegged look to reach maximum effect" },
	{ _field_real, "look acceleration scale#maximum effect of a pegged look (scales last value in the look function below)" },
	{ _field_real_fraction, "look peg threshold [0,1]#magnitude of yaw for pegged acceleration to kick in" },
	{ _field_real, "look default pitch rate:degrees" },
	{ _field_real, "look default yaw rate:degrees" },
	{ _field_real, "look autolevelling scale#1 is fast, 0 is none, >1 will probably be really fast" },
	FIELD_PAD(16),
	{ _field_real, "gravity_scale" },
	{ _field_short_integer, "minimum weapon swap ticks#amount of time player needs to hold down ACTION to pick up a new weapon" },
	{ _field_short_integer, "minimum autolevelling ticks#amount of time player needs to move and not look up or down for autolevelling to kick in" },
	{ _field_angle, "minimum angle for vehicle flipping#0 means the vehicle's up vector is along the ground, 90 means the up vector is pointing straight up:degrees" },
	{ _field_block, "look function", &look_function_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(camera_block, 1, sizeof(s_game_globals_camera), NULL, NULL, NULL)
{
	{ _field_tag_reference, "default unit camera track", &global_camera_track_reference },
	FIELD_TERMINATOR
};

char const *global_sound_names[NUMBER_OF_GLOBAL_SOUNDS] =
{
	"enter water",
	"leave water"
};

TAG_BLOCK(sound_block, NUMBER_OF_GLOBAL_SOUNDS, sizeof(s_game_globals_tag_reference), NULL, format_global_sound, NULL)
{
	{ _field_tag_reference, "sound", &global_sound_reference },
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
	{ _field_real, "danger shield damaged" },
	FIELD_PAD(4),
	{ _field_real, "danger body damaged" },
	FIELD_TERMINATOR
};

TAG_GROUP(globals, GAME_GLOBALS_DEFINITION_TAG, GAME_GLOBALS_VERSION, sizeof(s_game_globals), 0, NONE, game_globals_postprocess)
{
	FIELD_PAD(212),
	{ _field_block, "ai globals", &ai_globals_block },
	{ _field_block, "damage table", &game_globals_damage_block },
	FIELD_PAD(12),
	{ _field_block, "sounds", &sound_block },
	{ _field_block, "camera", &camera_block },
	{ _field_block, "player control", &player_control_block },
	{ _field_block, "difficulty", &difficulty_block },
	{ _field_block, "grenades", &grenades_block },
	{ _field_block, "rasterizer data", &rasterizer_data_block },
	{ _field_block, "interface bitmaps", &interface_tag_references },
	{ _field_block, "@weapon list (update _weapon_list enum in game_globals.h)", &cheat_weapons_block },
	{ _field_block, "@cheat powerups", &cheat_powerups_block },
	{ _field_block, "@multiplayer information", &multiplayer_information_block },
	{ _field_block, "@player information", &player_information_block },
	{ _field_block, "@first person interface", &first_person_interface_block },
	{ _field_block, "falling damage", &falling_damage_block },
	{ _field_block, "old materials", &old_materials_block },
	{ _field_block, "materials", &materials_block },
	FIELD_TERMINATOR
};

#endif // TAG_BUILD

/* ---------- code */

#ifdef TAG_BUILD

static char *format_old_material_definition(long tag_index, tag_block *block, long material_index, char *string)
{
	match_assert(THIS_FILE, 138, material_index>=0 && material_index<NUMBER_OF_MATERIAL_TYPES);

	return strcpy(string, global_material_type_strings[material_index]);
}

static char *format_grenade_block(long tag_index, tag_block *block, long index, char *string)
{
	match_assert(THIS_FILE, 543, index>=0 && index<global_grenade_type_enum.count);

	strcpy(string, global_grenade_type_enum.strings[index]);

	return string;
}

static char *look_function_format(long tag_index, tag_block *block, long element_index, char *string)
{
	real fraction = block->count > 1 ? (real)element_index / (real)(block->count - 1) : 1.0f;

	sprintf(string, "%.3f, %.3f", fraction, *TAG_BLOCK_GET_ELEMENT(block, element_index, real));

	return string;
}

static char *format_global_sound(long tag_index, tag_block *block, long sound_index, char *string)
{
	match_assert(THIS_FILE, 719, sound_index>=0 && sound_index<NUMBER_OF_GLOBAL_SOUNDS);

	return strcpy(string, global_sound_names[sound_index]);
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
	s_damage_group_definition *damage_group = (s_damage_group_definition *)element;

	if (!for_editing)
	{
		qsort_elements(damage_group->armor_modifiers.address, damage_group->armor_modifiers.count, sizeof(s_armor_modifier_definition), damage_armor_modifier_compare_proc, NULL);
	}

	return true;
}

static bool game_globals_damage_globals_postprocess(long tag_index, void *element, bool for_editing)
{
	s_damage_globals_definition *damage_globals = (s_damage_globals_definition *)element;

	if (!for_editing)
	{
		qsort_elements(damage_globals->damage_groups.address, damage_globals->damage_groups.count, sizeof(s_damage_group_definition), damage_group_compare_proc, NULL);
	}

	return true;
}

static void recursive_material_inherit(s_game_globals *game_globals, s_global_material_index parent_index, short depth)
{
	long material_index;

	for (material_index = 0; material_index < game_globals->materials.count; material_index++)
	{
		s_global_material_definition *material = TAG_BLOCK_GET_ELEMENT(&game_globals->materials, material_index, s_global_material_definition);

		if (material->parent_index.index == parent_index.index)
		{
			s_global_material_index index;

			material->inheritance_depth = depth;
			if (material->parent_index.index != NONE)
			{
				s_global_material_definition const *parent = TAG_BLOCK_GET_ELEMENT(&game_globals->materials, material->parent_index.index, s_global_material_definition);
				long sweetener_index;

				if (material->material_physics.index == NONE)
				{
					tag_reference_copy(&parent->material_physics, &material->material_physics);
				}
				if (material->breakable_surface.index == NONE)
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
				for (sweetener_index = 0; sweetener_index < NUMBER_OF_MATERIAL_SOUND_SWEETENERS; sweetener_index++)
				{
					if (material->sound_sweeteners[sweetener_index].index == NONE)
					{
						tag_reference_copy(&parent->sound_sweeteners[sweetener_index], &material->sound_sweeteners[sweetener_index]);
					}
				}
			}
			index.index = material_index;
			recursive_material_inherit(game_globals, index, depth + 1);
		}
	}
}

static void game_globals_postprocess_materials(s_game_globals *game_globals)
{
	long material_index;

	if (game_globals->materials.count == 0)
	{
		error(_error_silent, "fixing up an out of date globals tag");
		tag_block_add_element(&game_globals->materials);
	}

	for (material_index = 0; material_index < game_globals->materials.count; material_index++)
	{
		s_global_material_definition *material = TAG_BLOCK_GET_ELEMENT(&game_globals->materials, material_index, s_global_material_definition);

		material->inheritance_depth = 0;
		material->parent_index = global_material_name_resolve_internal(game_globals, material->parent_name);
	}
	recursive_material_inherit(game_globals, k_global_material_index_none, 0);
}

static bool game_globals_postprocess(long tag_index, bool for_editing)
{
	s_game_globals *game_globals = (s_game_globals *)tag_get(GAME_GLOBALS_DEFINITION_TAG, tag_index);
	bool success = true;

	if (!for_editing)
	{
		if (game_globals->damage_table.count <= 0)
		{
			tag_block_add_element(&game_globals->damage_table);
		}
		game_globals_postprocess_materials(game_globals);

		if (game_globals->player_control.count > 0)
		{
			s_game_globals_player_control *player_control = TAG_BLOCK_GET_ELEMENT(&game_globals->player_control, 0, s_game_globals_player_control);

			if (player_control->minimum_weapon_swap_ticks <= 0)
			{
				player_control->minimum_weapon_swap_ticks = DEFAULT_WEAPON_SWAP_TICKS;
			}
		}
		else
		{
			error(_error_silent, "game globals didn't specify player control constants");
			success = false;
		}
		if (game_globals->difficulty_information.count <= 0)
		{
			error(_error_silent, "game globals didn't specify difficulty information");
			success = false;
		}
		if (game_globals->multiplayer_information.count <= 0)
		{
			error(_error_silent, "game globals didn't specify multiplayer information");
			success = false;
		}
		if (game_globals->player_information.count <= 0)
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
		if (game_globals->first_person_interface.count <= 0)
		{
			error(_error_silent, "game globals didn't specify first person interface");
			success = false;
		}
		if (game_globals->first_person_interface.count <= 0)
		{
			error(_error_silent, "game globals didn't specify first person interface");
			success = false;
		}
		if (game_globals->rasterizer_data.count <= 0)
		{
			error(_error_silent, "game globals didn't specify rasterizer data");
			success = false;
		}
		if (game_globals->grenades.count != 0 && game_globals->grenades.count != NUMBER_OF_UNIT_GRENADE_TYPES)
		{
			error(_error_silent, "game globals didn't specify exactly %d grenades", NUMBER_OF_UNIT_GRENADE_TYPES);
			success = false;
		}
	}

	return success;
}

void game_globals_discard_unused_resources(long scenario_type, s_game_globals *game_globals)
{
	match_assert(THIS_FILE, 1201, game_globals);

	switch (scenario_type)
	{
	case _scenario_type_main_menu:
		tag_block_resize(&game_globals->player_information, 0);
		tag_block_resize(&game_globals->grenades, 0);
		tag_block_resize(&game_globals->old_materials, 0);
		tag_block_resize(&game_globals->materials, 0);
		tag_block_resize(&game_globals->falling_damage, 0);
		tag_block_resize(&game_globals->first_person_interface, 0);
		tag_block_resize(&game_globals->falling_damage, 0);
		/* fall through */
	case _scenario_type_solo:
		tag_block_resize(&game_globals->cheat_powerups, 0);
		tag_block_resize(&game_globals->weapon_list, 0);
		tag_block_resize(&game_globals->multiplayer_information, 0);
		break;
	}
}

#endif // TAG_BUILD

char const *material_get_name(short material_type)
{
	if (material_type != NONE)
	{
		match_assert(THIS_FILE, 1238, material_type>=0 && material_type<NUMBER_OF_MATERIAL_TYPES);

		return global_material_type_strings[material_type];
	}

	return "NONE";
}

real game_difficulty_get_value(short value_type)
{
	return game_difficulty_get_value_by_difficulty(value_type, game_difficulty_level_get());
}

static real game_difficulty_get_value_by_difficulty(short value_type, short difficulty)
{
	real value = 1.0f;
	s_game_globals *game_globals = scenario_get_game_globals();

	match_assert(THIS_FILE, 1255, (value_type >= 0) && (value_type < NUMBER_OF_GAME_DIFFICULTY_VALUES));

	if (game_globals)
	{
		s_game_globals_difficulty_information *information = game_globals->difficulty_information.count ? TAG_BLOCK_GET_ELEMENT(&game_globals->difficulty_information, 0, s_game_globals_difficulty_information) : NULL;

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
		match_assert(THIS_FILE, 1290, (value_type >= 0) && (value_type < NUMBER_OF_GAME_DIFFICULTY_VALUES));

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
