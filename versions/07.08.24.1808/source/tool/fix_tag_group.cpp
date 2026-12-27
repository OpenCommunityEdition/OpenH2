/* ---------- headers */

#include "cseries/cseries.h"
#include "tool/fix_tag_group.h"
#include "animations/animation_definitions.h"
#include "bitmaps/bitmap_extract.h"
#include "bitmaps/bitmap_macros.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "creatures/creature_definitions.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "effects/decal_definitions.h"
#include "effects/effect_definitions.h"
#include "effects/lens_flare_definitions.h"
#include "effects/particle_movement_definitions.h"
#include "game/game_globals.h"
#include "geometry/geometry_definitions_new.h"
#include "guerilla/tag_utilities.h"
#include "hs/hs.h"
#include "hs/hs_scenario_definitions.h"
#include "items/weapon_definitions.h"
#include "math/periodic_functions.h"
#include "math/real_math.h"
#include "memory/data_compress.h"
#include "memory/byte_swapping.h"
#include "models/model_definitions.h"
#include "models/render_model_definitions.h"
#include "objects/crate_definitions.h"
#include "objects/light_definitions.h"
#include "objects/object_definitions.h"
#include "objects/scenery_definitions.h"
#include "physics/collision_model_definitions.h"
#include "physics/physics_model_definitions.h"
#include "scenario/fog_definitions.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "shaders/shader_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_lightmap_definitions.h"
#include "tag_files/files.h"
#include "tag_files/single_tag_file.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_field_values.h"
#include "tag_files/tag_file_index.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tag_import_definitions.h"
#include "tool/animations/animation_graph_tokens.h"
#include "tool/geometry/import_collision_model.h"
#include "tool/geometry/import_physics_model.h"
#include "tool/geometry/import_structure.h"
#include "tool/import_bitmaps.h"
#include "tool/tool.h"
#include "toolbox/tag_helpers.h"
#include "units/biped_definitions.h"
#include "units/unit_definitions.h"
#include "units/vehicle_definitions.h"
#include "architect/h2alang/h2alang.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE ".\\fix_tag_group.cpp"

#define REPORT_FILE_NAME "error-report.txt"
#define OUTPUT_FILE_NAME "out.txt"

/* times were counted in ticks before, and are seconds now */
#define TICKS_PER_SECOND 30.0f

enum
{
	OLD_LIGHT_DEFINITION_TAG = 'lxxx',
	OLD_LIGHT_DEFINITION_VERSION = 3,
	OLD_MODEL_DEFINITION_TAG = 'blah',
	OLD_MODEL_DEFINITION_VERSION = 0xf00,
	OLD_ANIMATION_GRAPH_TAG = 'antr'
};

/* what happens to a tag before it is fixed */
enum tag_fix_mode
{
	_tag_fix_none = 0,
	_tag_fix_load,
	_tag_fix_create,
	_tag_fix_convert,
	_tag_fix_load_both
};

/* what happens if the file of the tag is read-only */
enum tag_fix_read_only_mode
{
	_tag_fix_ignores_read_only = 0,
	_tag_fix_must_be_writable,
	_tag_fix_sets_writable,
	_tag_fix_checks_out
};

enum
{
	NUMBER_OF_TAG_FIXES = 68
};

enum
{
	_old_light_dynamic_bit = 0,
	_old_light_no_specular_bit,
	_old_light_dont_light_own_object_bit,
	_old_light_supersize_in_first_person_bit,
	_old_light_first_person_flashlight_bit,
	_old_light_dont_fade_active_camouflage_bit,
	NUMBER_OF_OLD_LIGHT_FLAGS
};

enum
{
	/* s_shader_template_property.type */
	_shader_template_property_active_camo_bump_map = 12
};

enum
{
	k_maximum_pass_names = 100,
	k_pass_name_length = 100,
	k_maximum_decal_kinds = 1000,
	k_bitmap_description_length = 512,
	k_bitmap_description_columns = 130,
	k_bitmap_maximum_error = 8
};

/* ---------- types */

typedef bool (*tag_fix_proc)(wchar_t const *name, long tag_index, long old_tag_index);

struct tag_fix_definition
{
	char const *name;
	char const *description;
	unsigned long group_tag;
	unsigned long other_group_tag;
	tag_fix_mode mode;
	tag_fix_read_only_mode read_only_mode;
	tag_fix_proc proc;
};

/* the tag 'slit' */
struct s_shader_light_response
{
	tag_block categories;
	tag_block levels_of_detail; /* s_shader_template_level_of_detail */
	short unused[2];
};

struct s_decal_kind
{
	real radius_overlap_rejection;
	long maximum_overlapping_count;
};

/* the lights of before the merge (the point_light_definition of Halo 1) */
struct point_light_geometry_parameters
{
	real radius;
	real radius_modifier_lower_bound;
	real radius_modifier_upper_bound;
	real falloff_angle;
	real cutoff_angle;
	real lens_flare_radius;
	real runtime_cosine_falloff_angle;
	real runtime_cosine_cutoff_angle;
	real specular_radius_multiplier;
	real runtime_sine_cutoff_angle;
	long unused[2];
};

struct point_light_color_parameters
{
	unsigned long interpolation_flags;
	real_argb_color lower_bound;
	real_argb_color upper_bound;
	long unused[3];
};

struct point_light_gel_parameters
{
	tag_reference map;
	word pad0;
	short texture_animation_function;
	real texture_animation_rate;
	tag_reference secondary_map;
	word pad1;
	short yaw_function;
	real yaw_period;
	word pad2;
	short roll_function;
	real roll_period;
	word pad3;
	short pitch_function;
	real pitch_period;
	long unused[2];
};

struct point_light_lens_flare_parameters
{
	tag_reference reference;
	long unused[6];
};

struct point_light_radiosity_parameters
{
	real intensity;
	real_rgb_color color;
	long unused[4];
};

struct point_light_effect_parameters
{
	real duration;
	word pad;
	short falloff_function;
	real unused[2];
};

struct old_light_definition
{
	unsigned long flags;
	point_light_geometry_parameters geometry;
	point_light_color_parameters color;
	point_light_gel_parameters gel;
	point_light_lens_flare_parameters lens_flare;
	point_light_radiosity_parameters radiosity;
	point_light_effect_parameters effect;
	long unused[23];
};

/* ---------- prototypes */

void unit_seat_acceleration_convert(unit_seat_acceleration *acceleration, real_vector3d const *old_acceleration_scale);

/* in game/materials.cpp */
c_global_material_type global_material_name_resolve_internal(s_game_globals const *game_globals, string_id name);
s_global_material_definition *global_get_material_internal(s_game_globals const *game_globals, c_global_material_type type);

static bool fix_resave_tag(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_convert_acceleration_screen(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_update_animation_graph(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_clear_animation_production_flags(wchar_t const *name, long tag_index, long old_tag_index);
static bool print_weapon_labels(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_rename_weapon_labels(wchar_t const *name, long tag_index, long old_tag_index);
static bool find_object_inheriting_markers(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_animation_references(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_sky(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_planar_fog(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_blank_model(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_build_model_from_object(wchar_t const *name, long tag_index, long old_tag_index);
static bool find_blank_model(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_collision_model_node_bsps(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_rename_collision_models(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_find_old_object_references(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_create_model_materials(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_convert_light(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_effect_null_references(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_check_light(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_model_shaders(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_structure_shaders(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_structure_fog(wchar_t const *name, long tag_index, long old_tag_index);
static bool check_vehicles(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_damage(wchar_t const *name, long tag_index, long old_tag_index);
static bool check_shader_pass(wchar_t const *name, long tag_index, long old_tag_index);
static bool check_shader_template(wchar_t const *name, long tag_index, long old_tag_index);
static bool check_shader_light_response(wchar_t const *name, long tag_index, long old_tag_index);
static bool check_lens_flare(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_shader_pass(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_shader_template(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_shader_light_response(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_decal(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_shader(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_bitmap(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_model_damage_thresholds(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_physics_model(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_render_model_compound_nodes(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_scenery_object(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_structure_new_visibility(wchar_t const *name, long tag_index, long old_tag_index);
static bool check_structure_materials(wchar_t const *name, long tag_index, long old_tag_index);
static bool check_unused_variants(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_effect_times(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_globals_times(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_unit_times(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_biped_times(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_vehicle_times(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_creature_times(wchar_t const *name, long tag_index, long old_tag_index);
static bool count_scripts(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_remove_weapon_huds(wchar_t const *name, long tag_index, long old_tag_index);
static bool remove_unit_huds(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_new_renderer_structure(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_new_renderer_render_model(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_lightmap(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_particle_movement(wchar_t const *name, long tag_index, long old_tag_index);
static bool reimport_structure_bsp(wchar_t const *name, long tag_index, long old_tag_index);
static bool reimport_collision_model(wchar_t const *name, long tag_index, long old_tag_index);
static bool copy_out_pixel_shaders(wchar_t const *name, long tag_index, long old_tag_index);
static bool report_bitmap_format(wchar_t const *name, long tag_index, long old_tag_index);
static bool make_bitmap_pc_safe(wchar_t const *name, long tag_index, long old_tag_index);
static bool unpalettize_lightmap(wchar_t const *name, long tag_index, long old_tag_index);
static bool fix_dx9_vertex_shader_references(wchar_t const *name, long tag_index, long old_tag_index);

/* ---------- globals */

extern flags_definition global_rgb_interpolation_flags;
extern tag_reference_definition global_bitmap_reference;
extern enum_definition global_periodic_functions_enum;
extern enum_definition global_transition_functions_enum;

namespace
{

TAG_FLAGS(old_light_flags, NUMBER_OF_OLD_LIGHT_FLAGS)
{
	"dynamic#dynamically illuminate interiors",
	"no specular#for dynamic lights, cast only diffuse light.",
	"don't light own object#for dynamic lights, don't light the object that the light is attached to.",
	"supersize in first person#for dynamic lights, light every environment surface if this light is on the gun of the current window.",
	"first person flashlight",
	"don't fade active camouflage"
};

static TAG_REFERENCE_DEFINITION(old_light_lens_flare_reference, LENS_FLARE_DEFINITION_TAG);

TAG_GROUP(old_light, OLD_LIGHT_DEFINITION_TAG, OLD_LIGHT_DEFINITION_VERSION, sizeof(old_light_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL)
{
	{ _field_long_flags, "flags", &old_light_flags },
	FIELD_EXPLANATION("SHAPE", "the size and shape of the light"),
	{ _field_real, "radius#the radius where illumination is zero. (lens flare only if this is 0)" },
	{ _field_real_bounds, "radius modifer#how the radius changes with external scale" },
	{ _field_angle, "falloff angle#the angle at which the light begins to fade." },
	{ _field_angle, "cutoff angle#the angle at which the illumination is zero." },
	{ _field_real, "lens flare only radius" },
	FIELD_PAD(24),
	FIELD_EXPLANATION("COLOR", ""),
	{ _field_long_flags, "interpolation flags", &global_rgb_interpolation_flags },
	{ _field_real_argb_color, "color lower bound" },
	{ _field_real_argb_color, "color upper bound" },
	FIELD_PAD(12),
	FIELD_EXPLANATION("GEL", "the gel map tints the light per-pixel of cube map"),
	{ _field_tag_reference, "primary cube map#used for diffuse and specular light", &global_bitmap_reference },
	FIELD_PAD(2),
	{ _field_enum, "texture animation function#a function to control texture animation", &global_periodic_functions_enum },
	{ _field_real, "texture animation period:seconds#time between repeats" },
	{ _field_tag_reference, "secondary cube map#used for specular light", &global_bitmap_reference },
	FIELD_PAD(2),
	{ _field_enum, "yaw function#a function to control rotation of the gel in yaw", &global_periodic_functions_enum },
	{ _field_real, "yaw period:seconds#time between repeats" },
	FIELD_PAD(2),
	{ _field_enum, "roll function#a function to control rotation of the gel in roll", &global_periodic_functions_enum },
	{ _field_real, "roll period:seconds#time between repeats" },
	FIELD_PAD(2),
	{ _field_enum, "pitch function#a function to control rotation of the gel in pitch", &global_periodic_functions_enum },
	{ _field_real, "pitch period:seconds#time between repeats" },
	FIELD_PAD(8),
	FIELD_EXPLANATION("LENS FLARE", "optional lens flare associated with this light"),
	{ _field_tag_reference, "lens flare", &old_light_lens_flare_reference },
	FIELD_PAD(24),
	FIELD_EXPLANATION("RADIOSITY", "how the light affects the lightmaps (ignored for dynamic lights)"),
	{ _field_real, "intensity" },
	{ _field_real_rgb_color, "color" },
	FIELD_PAD(16),
	FIELD_EXPLANATION("EFFECT PARAMETERS", "if the light is created by an effect, it will animate itself as follows"),
	{ _field_real, "duration:seconds#the light will last this long when created by an effect" },
	FIELD_PAD(2),
	{ _field_enum, "falloff function#the scale of the light will diminish over time according to this function", &global_transition_functions_enum },
	FIELD_PAD(8),
	FIELD_PAD(92),
	FIELD_TERMINATOR
};

TAG_GROUP(model, OLD_MODEL_DEFINITION_TAG, OLD_MODEL_DEFINITION_VERSION, 0, FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL)
{
	FIELD_TERMINATOR
};

}

static unsigned long all_ai_tag = 'ai**'; // the name is ours
static unsigned long old_animation_graph_tag = OLD_ANIMATION_GRAPH_TAG;

static tag_group const *temporary_groups[] =
{
	NULL
};

static tag_fix_definition const tag_fixes[NUMBER_OF_TAG_FIXES] =
{
	{ "fix-weapons", "your momma", WEAPON_DEFINITION_TAG, NONE, _tag_fix_load, _tag_fix_must_be_writable, fix_resave_tag },
	{ "convert-accel-screens", "loads all unit graphs and convert the acceleration screen data", UNIT_DEFINITION_TAG, NONE, _tag_fix_load, _tag_fix_checks_out, fix_convert_acceleration_screen },
	{ "update-animations", "loads all animation graphs to do any post-process updating needed", MODEL_ANIMATION_GRAPH_TAG, NONE, _tag_fix_load, _tag_fix_sets_writable, fix_update_animation_graph },
	{ "clear-animation-production-flags", "loads all animation graphs and clears their post process flag", MODEL_ANIMATION_GRAPH_TAG, NONE, _tag_fix_load, _tag_fix_must_be_writable, fix_clear_animation_production_flags },
	{ "print-weapon-labels", "converts old string_id's in weapons to class and label names", WEAPON_DEFINITION_TAG, NONE, _tag_fix_load, _tag_fix_ignores_read_only, print_weapon_labels },
	{ "rename-weapon-labels", "converts old string_id's in weapons to class and label names", WEAPON_DEFINITION_TAG, NONE, _tag_fix_load, _tag_fix_checks_out, fix_rename_weapon_labels },
	{ "find-all-objects-inheriting-markers", "searches through all tags (ugh!) for object tags inheriting parent markers", OBJECT_DEFINITION_TAG, NONE, _tag_fix_load, _tag_fix_ignores_read_only, find_object_inheriting_markers },
	{ "update-scenario-ai-anims", "updates all tag references to old animation tags", all_ai_tag, NONE, _tag_fix_load, _tag_fix_checks_out, fix_animation_references },
	{ "update-scenario-anims", "updates all tag references to old animation tags", SCENARIO_GROUP_TAG, NONE, _tag_fix_load, _tag_fix_checks_out, fix_animation_references },
	{ "update-widget-anims", "updates all tag references to old animation tags", USER_INTERFACE_GLOBALS_DEFINITION_TAG, NONE, _tag_fix_load, _tag_fix_checks_out, fix_animation_references },
	{ "update-weapon-anims", "updates all tag references to old animation tags", WEAPON_DEFINITION_TAG, NONE, _tag_fix_load, _tag_fix_checks_out, fix_animation_references },
	{ "update-sky-anims", "updates all tag references to old animation tags", SKY_DEFINITION_TAG, NONE, _tag_fix_load, _tag_fix_checks_out, fix_animation_references },
	{ "fix-skies", "...", SKY_DEFINITION_TAG, NONE, _tag_fix_load, _tag_fix_checks_out, fix_sky },
	{ "fix-planar-fog", "...", PLANAR_FOG_DEFINITION_TAG, NONE, _tag_fix_load, _tag_fix_must_be_writable, fix_planar_fog },
	{ "update-model-anims", "updates all tag references to old animation tags", MODEL_DEFINITION_TAG, NONE, _tag_fix_load, _tag_fix_checks_out, fix_animation_references },
	{ "blank-render-models", "replaces all render_model tags with blank ones", OLD_MODEL_DEFINITION_TAG, RENDER_MODEL_DEFINITION_TAG, _tag_fix_create, _tag_fix_ignores_read_only, fix_blank_model },
	{ "build-models", "builds model tags from objects", OBJECT_DEFINITION_TAG, NONE, _tag_fix_load, _tag_fix_must_be_writable, fix_build_model_from_object },
	{ "find-blank-models", "finds blank model tags", MODEL_DEFINITION_TAG, NONE, _tag_fix_load, _tag_fix_ignores_read_only, find_blank_model },
	{ "fix-collision-node-bsps", "fixes old collision models with bsps in their nodes", COLLISION_MODEL_DEFINITION_TAG, NONE, _tag_fix_load, _tag_fix_must_be_writable, fix_collision_model_node_bsps },
	{ "rename-collision-models", "renames old *.model_collision_geometry to *.collision_model", COLLISION_MODEL_DEFINITION_TAG, NONE, _tag_fix_load, _tag_fix_must_be_writable, fix_rename_collision_models },
	{ "find-old-objects", "finds objects with old tag references", OBJECT_DEFINITION_TAG, NONE, _tag_fix_load, _tag_fix_ignores_read_only, fix_find_old_object_references },
	{ "create-model-materials", "creates materials for old models", MODEL_DEFINITION_TAG, NONE, _tag_fix_load, _tag_fix_must_be_writable, fix_create_model_materials },
	{ "convert-lights", "convert all old (pre-merge) lights into new lights", LIGHT_DEFINITION_TAG, OLD_LIGHT_DEFINITION_TAG, _tag_fix_convert, _tag_fix_ignores_read_only, fix_convert_light },
	{ "fix-effects", "remove all effect parts with null tag references", EFFECT_DEFINITION_TAG, NONE, _tag_fix_load, _tag_fix_must_be_writable, fix_effect_null_references },
	{ "fix-lights", "ooo oo hho haaaaa! !!", LIGHT_DEFINITION_TAG, NONE, _tag_fix_load, _tag_fix_ignores_read_only, fix_check_light },
	{ "model-shaders", "fixes render_model materials so they reference new shaders", RENDER_MODEL_DEFINITION_TAG, NONE, _tag_fix_load, _tag_fix_must_be_writable, fix_model_shaders },
	{ "structure-shaders", "fixes structure materials so they reference new shaders", STRUCTURE_BSP_TAG, NONE, _tag_fix_load, _tag_fix_must_be_writable, fix_structure_shaders },
	{ "fix-structures-for-fog", "fixes structure bsp cluster->scenario_atmospheric_fog_palette_index", STRUCTURE_BSP_TAG, NONE, _tag_fix_load, _tag_fix_must_be_writable, fix_structure_fog },
	{ "check-vehicles", "reports human plane vehicles", VEHICLE_DEFINITION_TAG, NONE, _tag_fix_load, _tag_fix_ignores_read_only, check_vehicles },
	{ "fix-damage", "converts damage_resistance to damage_info", MODEL_DEFINITION_TAG, NONE, _tag_fix_load, _tag_fix_must_be_writable, fix_damage },
	{ "check-shader-passes", "iterate over shader passes and do something useful", 'spas', NONE, _tag_fix_load, _tag_fix_ignores_read_only, check_shader_pass },
	{ "check-shader-templates", "iterate over shader templates and do something useful", 'stem', NONE, _tag_fix_load, _tag_fix_ignores_read_only, check_shader_template },
	{ "check-light-responses", "iterate over light responses and do something useful", 'slit', NONE, _tag_fix_load, _tag_fix_ignores_read_only, check_shader_light_response },
	{ "check-lens-flares", "iterate over lens flares and do something useful", LENS_FLARE_DEFINITION_TAG, NONE, _tag_fix_load, _tag_fix_must_be_writable, check_lens_flare },
	{ "fix-shader-passes", "iterate over shader passes and do something useful", 'spas', NONE, _tag_fix_load, _tag_fix_must_be_writable, fix_shader_pass },
	{ "fix-shader-templates", "iterate over shader templates and do something useful", 'stem', NONE, _tag_fix_load, _tag_fix_must_be_writable, fix_shader_template },
	{ "fix-light-responses", "iterate over light responses and do something useful", 'slit', NONE, _tag_fix_load, _tag_fix_must_be_writable, fix_shader_light_response },
	{ "fix-decals", "iterate over decals and do something useful", 'deca', NONE, _tag_fix_load, _tag_fix_must_be_writable, fix_decal },
	{ "fix-shaders", "iterate over shaders and do something useful", SHADER_DEFINITION_TAG, NONE, _tag_fix_load, _tag_fix_ignores_read_only, fix_shader },
	{ "fix-bitmaps", "iterate over bitmaps and do something useful", BITMAP_GROUP_TAG, NONE, _tag_fix_load, _tag_fix_ignores_read_only, fix_bitmap },
	{ "fix-model-damage2", "inverts a damage threshold", MODEL_DEFINITION_TAG, NONE, _tag_fix_load, _tag_fix_must_be_writable, fix_model_damage_thresholds },
	{ "fix-physics-models", "upgrading to havok2.2", PHYSICS_MODEL_DEFINITION_TAG, NONE, _tag_fix_load, _tag_fix_must_be_writable, fix_physics_model },
	{ "fix-render-model-compound-nodes", "taco salad LIVES!!", RENDER_MODEL_DEFINITION_TAG, NONE, _tag_fix_load, _tag_fix_must_be_writable, fix_render_model_compound_nodes },
	{ "fix-scenery-objects", "", 'scen', NONE, _tag_fix_load, _tag_fix_ignores_read_only, fix_scenery_object },
	{ "fix-structure-new-visibility", "", STRUCTURE_BSP_TAG, NONE, _tag_fix_load, _tag_fix_must_be_writable, fix_structure_new_visibility },
	{ "check-structure-materials", "", STRUCTURE_BSP_TAG, NONE, _tag_fix_load, _tag_fix_ignores_read_only, check_structure_materials },
	{ "check-unused-variants", "look for models with nonzero pad in variants", MODEL_DEFINITION_TAG, NONE, _tag_fix_load, _tag_fix_ignores_read_only, check_unused_variants },
	{ "fix-time-effects", "perform time conversion on all effects", EFFECT_DEFINITION_TAG, NONE, _tag_fix_load, _tag_fix_ignores_read_only, fix_effect_times },
	{ "fix-time-globals", "perform time conversion on game globals", GAME_GLOBALS_DEFINITION_TAG, NONE, _tag_fix_load, _tag_fix_ignores_read_only, fix_globals_times },
	{ "fix-time-units", "perform time conversion on all units", UNIT_DEFINITION_TAG, NONE, _tag_fix_load, _tag_fix_ignores_read_only, fix_unit_times },
	{ "fix-time-bipeds", "perform time conversion on all bipeds", BIPED_DEFINITION_TAG, NONE, _tag_fix_load, _tag_fix_ignores_read_only, fix_biped_times },
	{ "fix-time-vehicles", "perform time conversion on all vehicles", VEHICLE_DEFINITION_TAG, NONE, _tag_fix_load, _tag_fix_ignores_read_only, fix_vehicle_times },
	{ "fix-time-creatures", "perform time conversion on all creatures", CREATURE_DEFINITION_TAG, NONE, _tag_fix_load, _tag_fix_ignores_read_only, fix_creature_times },
	{ "count-scripts", "count number of script threads required", SCENARIO_GROUP_TAG, NONE, _tag_fix_load, _tag_fix_ignores_read_only, count_scripts },
	{ "remove-weapon-huds", "count number of script threads required", WEAPON_DEFINITION_TAG, NONE, _tag_fix_load, _tag_fix_ignores_read_only, fix_remove_weapon_huds },
	{ "remove-biped-huds", "count number of script threads required", BIPED_DEFINITION_TAG, NONE, _tag_fix_load, _tag_fix_ignores_read_only, remove_unit_huds },
	{ "remove-vehicle-huds", "count number of script threads required", VEHICLE_DEFINITION_TAG, NONE, _tag_fix_load, _tag_fix_ignores_read_only, remove_unit_huds },
	{ "fix-lightmaps", "delete all lightmap groups", STRUCTURE_LIGHTMAP_TAG, NONE, _tag_fix_load, _tag_fix_ignores_read_only, fix_lightmap },
	{ "new-renderer-structure", "fixes structure bsps with data for the new renderer", STRUCTURE_BSP_TAG, NONE, _tag_fix_load, _tag_fix_must_be_writable, fix_new_renderer_structure },
	{ "new-renderer-render-models", "fixes render models with data for the new renderer", RENDER_MODEL_DEFINITION_TAG, NONE, _tag_fix_load, _tag_fix_must_be_writable, fix_new_renderer_render_model },
	{ "fix-particles", "loads and saves all particle tags to get around versioning bug", 'pmov', NONE, _tag_fix_load, _tag_fix_ignores_read_only, fix_particle_movement },
	{ "reimport-structure-bsps", "reimports all checked out structure bsps", STRUCTURE_BSP_TAG, NONE, _tag_fix_load, _tag_fix_must_be_writable, reimport_structure_bsp },
	{ "reimport-collision-models", "reimports all checked out collision models", COLLISION_MODEL_DEFINITION_TAG, NONE, _tag_fix_load, _tag_fix_must_be_writable, reimport_collision_model },
	{ "copy-out-pixel-shaders", "copies out pixel shaders within shader passes to separate files", 'spas', NONE, _tag_fix_load, _tag_fix_ignores_read_only, copy_out_pixel_shaders },
	{ "report-bitmap-formats", "reports the format information for all bitmap tags", BITMAP_GROUP_TAG, NONE, _tag_fix_load, _tag_fix_ignores_read_only, report_bitmap_format },
	{ "make-bitmaps-pc-safe", "fix bitmap tags to not use Xbox specific formats", BITMAP_GROUP_TAG, NONE, _tag_fix_load, _tag_fix_ignores_read_only, make_bitmap_pc_safe },
	{ "unpalettize-lightmaps", "what it says", STRUCTURE_LIGHTMAP_TAG, NONE, _tag_fix_load, _tag_fix_ignores_read_only, unpalettize_lightmap },
	{ "dx9-vertex-shader-refs", "make sure all vertex shaders are referenced out of the dx9 directory", 'spas', NONE, _tag_fix_load, _tag_fix_ignores_read_only, fix_dx9_vertex_shader_references }
};

static s_game_globals *game_globals = NULL;

/* ---------- code */

static void fix_model_materials_in_directory(char const *directory_name, string_id material_name)
{
	unsigned long group_tag = MODEL_DEFINITION_TAG;
	tag_group *group = tag_group_get(group_tag);
	char file_directory_path[k_maximum_filename_length];
	s_file_reference directory_ref;
	bool success = true;

	csstrnzcpy(file_directory_path, "tags\\", sizeof(file_directory_path));
	csstrnzcat(file_directory_path, directory_name, sizeof(file_directory_path));

	success = file_reference_create_from_path(&directory_ref, file_directory_path, true) != NULL;
	if (success)
	{
		success = file_exists(&directory_ref);
	}

	if (success)
	{
		s_find_file_data find_file_data;
		s_file_reference current_file;

		find_files_start(&find_file_data, FLAG(_find_files_enumerate_directories_bit) | FLAG(_find_files_enumerate_files_with_directories_bit), &directory_ref);
		while (find_files_next(&find_file_data, &current_file, NULL))
		{
			char tag_path[k_maximum_filename_length];
			char current_file_name[k_maximum_filename_length];
			char current_suffix[k_maximum_filename_length];
			bool is_directory = file_is_directory(&current_file);

			if (is_directory)
			{
				file_reference_get_name(&current_file, FLAG(_name_parent_directory_bit), current_file_name);
			}
			else
			{
				file_reference_get_name(&current_file, FLAG(_name_filename_bit), current_file_name);
			}
			file_reference_get_name(&current_file, FLAG(_name_extension_bit), current_suffix);

			csstrnzcpy(tag_path, directory_name, sizeof(tag_path));
			csstrnzcat(tag_path, "\\", sizeof(tag_path));
			csstrnzcat(tag_path, current_file_name, sizeof(tag_path));

			if (is_directory)
			{
				if (*current_file_name)
				{
					fix_model_materials_in_directory(tag_path, material_name);
				}
			}
			else if (!csstricmp(current_suffix, group->name))
			{
				bool changed = false;
				long tag_index = tag_load(MODEL_DEFINITION_TAG, tag_path, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_without_children_bit));
				s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, tag_index);

				for (long material_index = 0; material_index < model->materials.count; material_index++)
				{
					s_model_material *material = TAG_BLOCK_GET_ELEMENT(&model->materials, material_index, s_model_material);

					c_global_material_type global_material_type = global_material_name_resolve_internal(game_globals, material->global_material_name);

					s_global_material_definition *global_material = global_get_material_internal(game_globals, global_material_type);

					if (!global_material)
					{
						material->global_material_name = material_name;
						changed = true;
					}
				}

				if (changed && tag_file_read_only(tag_get_group_tag(tag_index), tag_get_name(tag_index)))
				{
					// an original bug: the text is wide, the name is not
					wprintf(c_string_resource(2871).c_str(), tag_get_name(tag_index));
					changed = false;
				}
				else if (changed)
				{
					changed = tag_save(tag_index);
				}

				if (changed)
				{
					wprintf(c_string_resource(2872).c_str(), c_string_converter(tag_get_name(tag_index)).get_wide());
				}
			}
		}
	}
}

void fix_model_materials(char **arguments)
{
	long globals_index = tag_load(GAME_GLOBALS_DEFINITION_TAG, "globals\\globals", FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_without_children_bit));
	string_id material_name;

	game_globals = (s_game_globals *)tag_get(GAME_GLOBALS_DEFINITION_TAG, globals_index);
	material_name = string_id_new(arguments[1]);
	wprintf(c_string_resource(2873).c_str(), c_string_converter(arguments[0]).get_wide(), c_string_converter(arguments[1]).get_wide());
	fix_model_materials_in_directory(arguments[0], material_name);
}

static bool fix_tag_convert_old_version(unsigned long group_tag, unsigned long temporary_group_tag, char const *name, long *old_tag_index, long *new_tag_index)
{
	tag_group *group = tag_group_get(group_tag);
	tag_group *temporary_group = tag_group_get(temporary_group_tag);
	s_file_reference reference;
	bool file_is_open = false;
	bool converted = false;
	bool renamed = false;
	bool result = false;
	unsigned long dwErrorCode = 0;
	char filename[k_maximum_filename_length];

	match_assert(THIS_FILE, 1395, old_tag_index);
	match_assert(THIS_FILE, 1396, new_tag_index);
	match_assert(THIS_FILE, 1397, group);
	match_assert(THIS_FILE, 1398, temporary_group);

	csnzprintf(filename, sizeof(filename), "%s.%s", name, group->name);
	file_reference_create(&reference, _file_reference_application_relative);
	file_reference_add_directory(&reference, tag_files_get_root_directory_path());
	file_reference_set_name(&reference, filename);

	if (file_open(&reference, FLAG(_permission_read_bit) | FLAG(_file_open_silent_bit), &dwErrorCode))
	{
		tag_header header;

		file_is_open = true;

		if (file_read_from_position(&reference, 0, sizeof(header), true, &header))
		{
			byte_swap_data(&tag_header_bs_definition, &header, 1);
			if (header.signature == TAG_HEADER_SIGNATURE_OLD || header.signature == TAG_HEADER_SIGNATURE)
			{
				if (header.group_tag == group_tag)
				{
					if (header.version == temporary_group->version)
					{
						if (!file_read_only(&reference))
						{
							unsigned long local_dwErrorCode = 0;

							file_close(&reference);
							file_is_open = false;
							if (file_open(&reference, FLAG(_permission_read_bit) | FLAG(_permission_write_bit) | FLAG(_file_open_silent_bit), &local_dwErrorCode))
							{
								file_is_open = true;
								header.group_tag = temporary_group_tag;
								byte_swap_data(&tag_header_bs_definition, &header, 1);
								if (file_write_to_position(&reference, 0, sizeof(header), &header))
								{
									converted = true;
								}
							}
							else
							{
								error(_error_silent, c_string_resource(2884).c_str(), c_string_converter(name).get_wide());
							}
						}
						else
						{
							error(_error_silent, c_string_resource(2885).c_str(), c_string_converter(name).get_wide());
						}
					}
					else if (header.version == group->version)
					{
						// already converted
					}
					else
					{
						error(_error_silent, c_string_resource(2886).c_str(), c_string_converter(name).get_wide());
					}
				}
				else
				{
					error(_error_silent, c_string_resource(2887).c_str(), c_string_converter(name).get_wide());
				}
			}
			else
			{
				error(_error_silent, c_string_resource(2888).c_str(), c_string_converter(name).get_wide());
			}
		}
		else
		{
			error(_error_silent, c_string_resource(2889).c_str(), c_string_converter(name).get_wide());
		}
	}
	else
	{
		error(_error_silent, c_string_resource(2890).c_str(), c_string_converter(name).get_wide());
	}

	if (file_is_open)
	{
		file_close(&reference);
	}

	if (converted)
	{
		char new_filename[k_maximum_filename_length];

		csnzprintf(new_filename, sizeof(new_filename), "%s.%s", tag_name_strip_path(name), temporary_group->name);
		if (file_rename(&reference, new_filename))
		{
			renamed = true;

			*old_tag_index = tag_load(temporary_group_tag, name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit) | FLAG(_tag_load_accept_corrupt_data_bit));
			if (*old_tag_index != NONE)
			{
				// loaded
			}
			else
			{
				char original_filename[k_maximum_filename_length];

				error(_error_silent, c_string_resource(2891).c_str(), c_string_converter(name).get_wide());
				csnzprintf(original_filename, sizeof(original_filename), "%s.%s", tag_name_strip_path(name), group->name);
				if (file_rename(&reference, original_filename))
				{
					// back to the old name
				}
				else
				{
					error(_error_silent, c_string_resource(2892).c_str(), c_string_converter(name).get_wide());
				}
			}
		}
		else
		{
			error(_error_silent, c_string_resource(2893).c_str(), c_string_converter(name).get_wide());
		}
	}

	if (*old_tag_index != NONE)
	{
		*new_tag_index = tag_new(group_tag, name);
		if (*new_tag_index != NONE)
		{
			result = true;
		}
		else
		{
			error(_error_silent, c_string_resource(2894).c_str(), c_string_converter(name).get_wide());
		}
	}

	if (result && renamed)
	{
		file_delete(&reference);
	}

	return result;
}

static bool fix_tag_load_both(unsigned long old_group_tag, unsigned long new_group_tag, char const *tag_name, long *old_tag_index, long *new_tag_index)
{
	match_assert(THIS_FILE, 4984, tag_name);
	match_assert(THIS_FILE, 4985, old_tag_index);
	match_assert(THIS_FILE, 4986, new_tag_index);

	bool result = false;

	*old_tag_index = tag_load(old_group_tag, tag_name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit) | FLAG(_tag_load_without_default_bit));
	if (*old_tag_index != NONE)
	{
		*new_tag_index = tag_load(new_group_tag, tag_name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit) | FLAG(_tag_load_accept_corrupt_data_bit) | FLAG(_tag_load_without_default_bit));
		if (*new_tag_index == NONE)
		{
			*new_tag_index = tag_new(new_group_tag, tag_name);
		}

		if (*new_tag_index != NONE)
		{
			if (tool_can_save_tag(*new_tag_index, false))
			{
				result = true;
			}
			else
			{
				error(_error_silent, c_string_resource(2925).c_str(), c_string_converter(tag_name).get_wide());
			}
		}
		else
		{
			error(_error_silent, c_string_resource(2926).c_str(), c_string_converter(tag_name).get_wide());
		}
	}

	return result;
}

static bool fix_blank_model(wchar_t const *name, long tag_index, long old_tag_index)
{
	return true;
}

static bool fix_build_model_from_object(wchar_t const *name, long tag_index, long old_tag_index)
{
	return false;
}

static bool find_blank_model(wchar_t const *name, long tag_index, long old_tag_index)
{
	s_model_definition *model = model_definition_get(tag_index);
	bool has_render_model = resolve_tag_reference(&model->render_model) && model->render_model.index != NONE;
	bool has_collision_model = resolve_tag_reference(&model->collision_model) && model->collision_model.index != NONE;

	if (!has_render_model)
	{
		if (!has_collision_model)
		{
			error(_error_silent, c_string_resource(2897).c_str(), c_string_converter(name).get_wide());
		}
		else
		{
			error(_error_silent, c_string_resource(2898).c_str(), c_string_converter(name).get_wide());
		}
	}
	else if (!has_collision_model)
	{
		error(_error_silent, c_string_resource(2899).c_str(), c_string_converter(name).get_wide());
	}

	return true;
}

static bool fix_collision_model_node_bsps(wchar_t const *name, long tag_index, long old_tag_index)
{
	return true;
}

static bool fix_rename_collision_models(wchar_t const *name, long tag_index, long old_tag_index)
{
	bool result = false;

	return result;
}

static bool fix_find_old_object_references(wchar_t const *name, long tag_index, long old_tag_index)
{
	object_definition *object = object_definition_get(tag_index);

	return false;
}

static bool fix_create_model_materials(wchar_t const *name, long tag_index, long old_tag_index)
{
	bool result = false;

	return result;
}

static bool fix_convert_light(wchar_t const *name, long tag_index, long old_tag_index)
{
	return true;
}

static bool fix_damage(wchar_t const *name, long tag_index, long old_tag_index)
{
	bool result = false;

	return result;
}

static bool fix_shader_light_response(wchar_t const *name, long tag_index, long old_tag_index)
{
	return true;
}

static bool fix_effect_null_references(wchar_t const *name, long tag_index, long old_tag_index)
{
	effect_definition *effect = effect_definition_get(tag_index);
	long event_count = effect->events.count;

	for (long event_index = 0; event_index < event_count; event_index++)
	{
		effect_event_definition *event = TAG_BLOCK_GET_ELEMENT(&effect->events, event_index, effect_event_definition);

		long part_count = event->parts.count;

		for (long part_index = part_count - 1; part_index >= 0; part_index--)
		{
			effect_part_definition *part = TAG_BLOCK_GET_ELEMENT(&event->parts, part_index, effect_part_definition);

			if (part->reference.group_tag == NONE)
			{
				tag_block_delete_element(&event->parts, part_index);
			}
		}
	}

	tag_save(tag_index);

	return true;
}

static bool fix_check_light(wchar_t const *name, long tag_index, long old_tag_index)
{
	static FILE *file = NULL;
	light_definition *light = (light_definition *)tag_get(LIGHT_DEFINITION_TAG, tag_index);

	if (!file)
	{
		fopen_s(&file, REPORT_FILE_NAME, "w");
	}

	fprintf(file, "light \"%s\" has gel \"%s\"\n", name, light->gel.map.name);
	fflush(file);

	return true;
}

static bool fix_model_shaders(wchar_t const *name, long tag_index, long old_tag_index)
{
	render_model_definition *model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, tag_index);

	for (long material_index = 0; material_index < model->materials.count; material_index++)
	{
		geometry_material *material = TAG_BLOCK_GET_ELEMENT(&model->materials, material_index, geometry_material);

		if (!*material->shader.name && *material->old_shader.name && tag_exists(SHADER_DEFINITION_TAG, material->old_shader.name))
		{
			tag_reference_set(&material->shader, SHADER_DEFINITION_TAG, material->old_shader.name);
			tag_reference_set(&material->old_shader, NONE, "");
		}
	}

	return tag_save(tag_index);
}

static bool fix_structure_shaders(wchar_t const *name, long tag_index, long old_tag_index)
{
	structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, tag_index);

	for (long material_index = 0; material_index < structure->materials.count; material_index++)
	{
		geometry_material *material = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2549, structure)->materials, material_index, geometry_material);

		if (!*material->shader.name && *material->old_shader.name && tag_exists(SHADER_DEFINITION_TAG, material->old_shader.name))
		{
			tag_reference_set(&material->shader, SHADER_DEFINITION_TAG, material->old_shader.name);
			tag_reference_set(&material->old_shader, NONE, "");
		}
	}

	return tag_save(tag_index);
}

static bool fix_structure_fog(wchar_t const *name, long tag_index, long old_tag_index)
{
	structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, tag_index);

	for (long cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
	{
		structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2575, structure)->clusters, cluster_index, structure_cluster);

		cluster->scenario_atmospheric_fog_index = NONE;
	}

	return tag_save(tag_index);
}

static bool check_vehicles(wchar_t const *name, long tag_index, long old_tag_index)
{
	vehicle_definition *vehicle = (vehicle_definition *)tag_get(VEHICLE_DEFINITION_TAG, tag_index);

	if (vehicle->vehicle.type == _vehicle_type_human_plane)
	{
		wprintf(c_string_resource(2919).c_str(), c_string_converter(name).get_wide(), vehicle->vehicle.speed.maximum_forward_speed);
	}

	return false;
}

static bool check_shader_pass(wchar_t const *name, long tag_index, long old_tag_index)
{
	static FILE *file = NULL;
	s_shader_pass_definition *shader_pass = (s_shader_pass_definition *)tag_get('spas', tag_index);

	if (!file)
	{
		fopen_s(&file, OUTPUT_FILE_NAME, "w");
	}

	for (long parameter_index = 0; parameter_index < shader_pass->parameters.count; parameter_index++)
	{
		s_shader_pass_parameter *parameter = TAG_BLOCK_GET_ELEMENT(&shader_pass->parameters, parameter_index, s_shader_pass_parameter);

		if (parameter->type == 0 && (!*parameter->default_bitmap.name || !tag_exists(BITMAP_GROUP_TAG, parameter->default_bitmap.name)))
		{
			fprintf(file, "shader pass '%s' parameter \"%s\" has no default bitmap\n", tag_get_name(tag_index), string_id_get_string_const(parameter->name));
			fflush(file);
		}
	}

	return true;
}

static bool check_shader_template(wchar_t const *name, long tag_index, long old_tag_index)
{
	static char pass_names[k_maximum_pass_names][k_pass_name_length];
	static long pass_name_count = 0;
	static FILE *file = NULL;
	s_shader_template_definition *shader_template = (s_shader_template_definition *)tag_get('stem', tag_index);

	if (!file)
	{
		fopen_s(&file, OUTPUT_FILE_NAME, "w");
	}

	if (file)
	{
		fprintf(file, "SHADER TEMPLATE '%s'\n", name);
	}

	long level_index;
	s_shader_template_level_of_detail *level;
	long pass_index;
	long name_index;

	for (level_index = 0; level_index < shader_template->levels_of_detail.count; level_index++)
	{
		level = TAG_BLOCK_GET_ELEMENT(&shader_template->levels_of_detail, level_index, s_shader_template_level_of_detail);

		for (pass_index = 0; pass_index < level->passes.count; pass_index++)
		{
			s_shader_template_pass_reference *pass = TAG_BLOCK_GET_ELEMENT(&level->passes, pass_index, s_shader_template_pass_reference);
			bool found = false;

			for (name_index = 0; name_index < pass_name_count; name_index++)
			{
				if (!strcmp(pass_names[name_index], pass->shader_pass.name))
				{
					found = true;
					break;
				}
			}

			if (!found)
			{
				match_assert(THIS_FILE, 2857, pass_name_count<100);
				csstrnzcpy(pass_names[pass_name_count], pass->shader_pass.name, k_pass_name_length);
				pass_name_count++;
			}
		}

		for (name_index = 0; name_index < pass_name_count; name_index++)
		{
			fprintf(file, "'%s'\n", pass_names[name_index]);
			fflush(file);
		}
	}

	return true;
}

static bool check_shader_light_response(wchar_t const *name, long tag_index, long old_tag_index)
{
	static char pass_names[k_maximum_pass_names][k_pass_name_length];
	static long pass_name_count = 0;
	static FILE *file = NULL;
	s_shader_light_response *light_response = (s_shader_light_response *)tag_get('slit', tag_index);

	if (!file)
	{
		fopen_s(&file, OUTPUT_FILE_NAME, "w");
	}

	if (file)
	{
		fprintf(file, "SHADER LIGHT RESPONSE '%s'\n", name);
	}

	long level_index;
	s_shader_template_level_of_detail *level;
	long pass_index;
	long name_index;

	for (level_index = 0; level_index < light_response->levels_of_detail.count; level_index++)
	{
		level = TAG_BLOCK_GET_ELEMENT(&light_response->levels_of_detail, level_index, s_shader_template_level_of_detail);

		for (pass_index = 0; pass_index < level->passes.count; pass_index++)
		{
			s_shader_template_pass_reference *pass = TAG_BLOCK_GET_ELEMENT(&level->passes, pass_index, s_shader_template_pass_reference);
			bool found = false;

			for (name_index = 0; name_index < pass_name_count; name_index++)
			{
				if (!strcmp(pass_names[name_index], pass->shader_pass.name))
				{
					found = true;
					break;
				}
			}

			if (!found)
			{
				match_assert(THIS_FILE, 2923, pass_name_count<100);
				csstrnzcpy(pass_names[pass_name_count], pass->shader_pass.name, k_pass_name_length);
				pass_name_count++;
			}
		}

		for (name_index = 0; name_index < pass_name_count; name_index++)
		{
			fprintf(file, "'%s'\n", pass_names[name_index]);
			fflush(file);
		}
	}

	return true;
}

static bool check_lens_flare(wchar_t const *name, long tag_index, long old_tag_index)
{
	static FILE *file = NULL;
	s_lens_flare_definition *lens_flare = (s_lens_flare_definition *)tag_get(LENS_FLARE_DEFINITION_TAG, tag_index);

	if (!file)
	{
		fopen_s(&file, REPORT_FILE_NAME, "w");
	}

	fprintf(file, "checking '%s'...\n", tag_get_name(tag_index));
	fflush(file);

	if (lens_flare->occlusion_radius == 50.0f && !TEST_FLAG(lens_flare->flags, 0))
	{
		fprintf(file, "\tSUN!!");
		fflush(file);
		SET_FLAG(lens_flare->flags, 0, true);
	}

	for (long reflection_index = 0; reflection_index < lens_flare->reflections.count; reflection_index++)
	{
		s_lens_flare_reflection *reflection = TAG_BLOCK_GET_ELEMENT(&lens_flare->reflections, reflection_index, s_lens_flare_reflection);

		if (reflection->tint_color.red == 0.0f && reflection->tint_color.green == 0.0f && reflection->tint_color.blue == 0.0f)
		{
			fprintf(file, "\tCOLOR=BLACK!! reflection %d", reflection_index);
			fflush(file);
			reflection->tint_color = global_real_argb_white->rgb;
		}

		if (reflection->radius_lower_bounds <= 0.0f && reflection->radius_upper_bounds <= 0.0f)
		{
			fprintf(file, "\tINVALID RADIUS!! reflection %d", reflection_index);
			fflush(file);
		}

		if (reflection->brightness_lower_bounds <= 0.0f && reflection->brightness_upper_bounds <= 0.0f)
		{
			fprintf(file, "\tINVALID BRIGHTNESS!! reflection %d", reflection_index);
			fflush(file);
		}
	}

	tag_save(tag_index);

	return true;
}

static bool fix_sky(wchar_t const *name, long tag_index, long old_tag_index)
{
	void *sky = tag_get(SKY_DEFINITION_TAG, tag_index);

	wprintf(c_string_resource(2921).c_str(), tag_get_name(tag_index));
	tag_save(tag_index);

	return true;
}

static bool fix_planar_fog(wchar_t const *name, long tag_index, long old_tag_index)
{
	s_planar_fog_definition *planar_fog = (s_planar_fog_definition *)tag_get(PLANAR_FOG_DEFINITION_TAG, tag_index);

	SET_FLAG(planar_fog->flags, 0, true);
	tag_save(tag_index);

	return true;
}

static bool fix_decal(wchar_t const *name, long tag_index, long old_tag_index)
{
	static s_decal_kind x_decal_shizzit[k_maximum_decal_kinds];
	static long decal_kind_count = 0;
	static FILE *file = NULL;
	decal_definition *decal = (decal_definition *)tag_get('deca', tag_index);

	if (!file)
	{
		fopen_s(&file, REPORT_FILE_NAME, "w");
	}

	decal->radius_overlap_rejection = 0.75f;
	decal->maximum_overlapping_count = 8;
	tag_save(tag_index);

	for (long i = 0; i <= decal_kind_count; i++)
	{
		if (i < decal_kind_count &&
			x_decal_shizzit[i].radius_overlap_rejection == decal->radius_overlap_rejection &&
			x_decal_shizzit[i].maximum_overlapping_count == decal->maximum_overlapping_count)
		{
			fprintf(file, "DECAL \"%s\" SAME AS %d\n", name, i);
			fflush(file);
			break;
		}
		else if (i == decal_kind_count)
		{
			fprintf(file, "DECAL \"%s\" multiplier=%f, count=%d\n", name, decal->radius_overlap_rejection, decal->maximum_overlapping_count);
			fflush(file);
			match_assert(THIS_FILE, 3237, i<NUMBEROF(x_decal_shizzit));
			x_decal_shizzit[i].radius_overlap_rejection = decal->radius_overlap_rejection;
			x_decal_shizzit[i].maximum_overlapping_count = decal->maximum_overlapping_count;
			decal_kind_count++;
			break;
		}
	}

	return true;
}

static bool fix_shader(wchar_t const *name, long tag_index, long old_tag_index)
{
	static FILE *file = NULL;
	s_shader_definition *shader = (s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, tag_index);
	long index;
	long template_index;

	if (!file)
	{
		fopen_s(&file, REPORT_FILE_NAME, "w");
	}

	template_index = tag_load('stem', shader->shader_template.name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit) | FLAG(_tag_load_without_default_bit));
	if (template_index != NONE)
	{
		s_shader_template_definition *shader_template = (s_shader_template_definition *)tag_get('stem', template_index);

		for (long property_index = 0; property_index < shader_template->properties.count; property_index++)
		{
			s_shader_template_property *property = TAG_BLOCK_GET_ELEMENT(&shader_template->properties, property_index, s_shader_template_property);

			if (property->type == _shader_template_property_active_camo_bump_map)
			{
				if (property->parameter_name)
				{
					for (long parameter_index = 0; parameter_index < shader->parameters.count; parameter_index++)
					{
						s_shader_parameter *parameter = TAG_BLOCK_GET_ELEMENT(&shader->parameters, parameter_index, s_shader_parameter);

						if (parameter->name == property->parameter_name)
						{
							if (parameter->type == 0)
							{
								long bitmap_group_index = tag_load(BITMAP_GROUP_TAG, parameter->bitmap.name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit) | FLAG(_tag_load_without_default_bit));

								if (bitmap_group_index != NONE)
								{
									bitmap_group *group = bitmap_group_get(bitmap_group_index);

									if (group->usage == _bitmap_group_usage_height_map_blue_255)
									{
										// as it should be
									}
									else
									{
										fprintf(file, "shader \"%s\" has bad active-camo bump map! (\"%s\")\n", name, parameter->bitmap.name);
										fflush(file);
									}
								}
								else
								{
									fprintf(file, "shader \"%s\" has no active-camo bump map parameter! (using default in template)\n", name);
									fflush(file);
								}
							}
							else
							{
								fprintf(file, "shader \"%s\" has wrong TYPE of active-camo bump map parameter! (what the hell?)\n", name);
								fflush(file);
							}

							break;
						}
					}
				}
				else
				{
					fprintf(file, "shader template \"%s\" has empty active-camo bump map property! (what the hell?)\n", shader->shader_template.name);
					fflush(file);
				}

				break;
			}
		}
	}

	// nothing is left in these two
	for (index = 0; index < shader->parameters.count; index++)
	{
	}

	for (index = shader->parameters.count - 1; index >= 0; index--)
	{
	}

	return true;
}

static bool fix_shader_template(wchar_t const *name, long tag_index, long old_tag_index)
{
	static FILE *file = NULL;
	s_shader_template_definition *shader_template = (s_shader_template_definition *)tag_get('stem', tag_index);
	long unused = 0; // never read
	long category_index;
	unsigned long parameter_bitvector[20];

	if (!file)
	{
		fopen_s(&file, REPORT_FILE_NAME, "w");
	}

	csmemset(parameter_bitvector, 0, sizeof(parameter_bitvector));

	for (category_index = 0; category_index < shader_template->categories.count; category_index++)
	{
		s_shader_template_category *category = TAG_BLOCK_GET_ELEMENT(&shader_template->categories, category_index, s_shader_template_category);

		for (long parameter_index = category->parameters.count - 1; parameter_index >= 0; parameter_index--)
		{
			s_shader_template_parameter *parameter = TAG_BLOCK_GET_ELEMENT(&category->parameters, parameter_index, s_shader_template_parameter);

			if (!strcmp(string_id_get_string_const(parameter->name), "ambient_factor"))
			{
				wprintf(c_string_resource(2923).c_str(), c_string_converter(name).get_wide());
				tag_block_delete_element(&category->parameters, parameter_index);
			}
		}
	}

	// nothing is left in these two
	for (category_index = 0; category_index < shader_template->categories.count; category_index++)
	{
	}

	for (category_index = 0; category_index < shader_template->categories.count; category_index++)
	{
	}

	tag_save(tag_index);

	return true;
}

static bool fix_shader_pass(wchar_t const *name, long tag_index, long old_tag_index)
{
	static FILE *file = NULL;
	s_shader_pass_definition *shader_pass = (s_shader_pass_definition *)tag_get('spas', tag_index);
	long index;
	long parameter_index;
	unsigned long parameter_bitvector[20];

	if (!file)
	{
		fopen_s(&file, REPORT_FILE_NAME, "w");
	}

	csmemset(parameter_bitvector, 0, sizeof(parameter_bitvector));

	for (index = 0; index < shader_pass->implementations.count; index++)
	{
		s_shader_pass_implementation *implementation = TAG_BLOCK_GET_ELEMENT(&shader_pass->implementations, index, s_shader_pass_implementation);

		SET_FLAG(implementation->flags, 0, false);
	}

	// nothing is left in these two
	for (index = 0; index < shader_pass->implementations.count; index++)
	{
	}

	for (parameter_index = shader_pass->parameters.count - 1; parameter_index >= 0; parameter_index--)
	{
	}

	tag_save(tag_index);

	return true;
}

/* The report has two columns, the first one is filled up with dots. */
#define DESCRIBE_BITMAP() \
	if (!described) \
	{ \
		described = true; \
		csnzprintf(s, sizeof(s), "\"%s\" #%d (%s, %dx%d, %dkB)", name, bitmap_index, bitmap_format_get_string(bitmap->format), bitmap->width, bitmap->height, (bitmap_get_pixel_data_size(bitmap) + 1023) / 1024); \
		while (strlen(s) < k_bitmap_description_columns) \
		{ \
			strncat_s(s, ".", sizeof(s)); \
		} \
	}

struct s_bitmap_component_range
{
	long minimum;
	long maximum;
};

static bool fix_bitmap(wchar_t const *name, long tag_index, long old_tag_index)
{
	static FILE *file = NULL;
	bitmap_group const *group = bitmap_group_get(tag_index);

	if (!file)
	{
		fopen_s(&file, REPORT_FILE_NAME, "w");
	}

	for (long bitmap_index = 0; bitmap_index < group->bitmaps.count; bitmap_index++)
	{
		bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4722, group)->bitmaps, bitmap_index, bitmap_data);
		bool uncompressed = true; // the same for all formats; the name is ours
		bool has_color = false;
		bool has_alpha = false;
		bool is_32_bit = false;
		bool described = false;
		char s[k_bitmap_description_length];

		switch (bitmap->format)
		{
			case _bitmap_format_a8:
			case _bitmap_format_y8:
			case _bitmap_format_ay8:
			case _bitmap_format_dxt1:
			case _bitmap_format_dxt3:
			case _bitmap_format_dxt5:
				uncompressed = true;
				break;
			case _bitmap_format_a8y8:
				uncompressed = true;
				has_alpha = true;
				break;
			case _bitmap_format_r5g6b5:
			case _bitmap_format_a1r5g5b5:
			case _bitmap_format_a4r4g4b4:
				uncompressed = true;
				has_alpha = true;
				has_color = true;
				break;
			case _bitmap_format_x8r8g8b8:
			case _bitmap_format_a8r8g8b8:
				uncompressed = true;
				has_color = true;
				has_alpha = true;
				is_32_bit = true;
				break;
		}

		if (!bitmap_verify(bitmap, false))
		{
			if (!described)
			{
				described = true;
				csnzprintf(s, sizeof(s), "\"%s\" #%d (%s, %dx%d)", name, bitmap_index, bitmap_format_get_string(bitmap->format), bitmap->width, bitmap->height);
				while (strlen(s) < k_bitmap_description_columns)
				{
					strncat_s(s, ".", sizeof(s));
				}
			}

			fprintf(file, "%sAPPEARS TO BE INVALID!!\n", s);
		}
		else if (bitmap->base_address && bitmap->type == _bitmap_type_2d && (bitmap->width > 4 || bitmap->height > 4) &&
			(uncompressed || has_color || has_alpha || is_32_bit))
		{
			bitmap_data *copy = bitmap_2d_new(bitmap->width, bitmap->height, 0, _bitmap_format_a8r8g8b8, 0);
			long const maximum_error = k_bitmap_maximum_error;

			if (copy && copy->base_address)
			{
				unsigned long const *pixels = (unsigned long const *)bitmap_2d_address(copy, 0, 0, 0);
				s_bitmap_component_range r_bounds = { 255, 0 };
				s_bitmap_component_range g_bounds = { 255, 0 };
				s_bitmap_component_range b_bounds = { 255, 0 };
				s_bitmap_component_range a_bounds = { 255, 0 };
				long luminance_error = 0;
				long alpha_error = 0;

				extract_pixels_from_mipmap(bitmap, copy, 0);

				for (long pixel_index = 0; pixel_index < bitmap->width * bitmap->height; pixel_index++)
				{
					unsigned long pixel = pixels[pixel_index];

					r_bounds.minimum = MIN(PIXEL32_RED(pixel), r_bounds.minimum);
					r_bounds.maximum = MAX(PIXEL32_RED(pixel), r_bounds.maximum);

					g_bounds.minimum = MIN(PIXEL32_GREEN(pixel), g_bounds.minimum);
					g_bounds.maximum = MAX(PIXEL32_GREEN(pixel), g_bounds.maximum);

					b_bounds.minimum = MIN(PIXEL32_BLUE(pixel), b_bounds.minimum);
					b_bounds.maximum = MAX(PIXEL32_BLUE(pixel), b_bounds.maximum);

					a_bounds.minimum = MIN(PIXEL32_ALPHA(pixel), a_bounds.minimum);
					a_bounds.maximum = MAX(PIXEL32_ALPHA(pixel), a_bounds.maximum);

					luminance_error = MAX(ABS((long)(PIXEL32_RED(pixel) - PIXEL32_GREEN(pixel))), luminance_error);
					luminance_error = MAX(ABS((long)(PIXEL32_GREEN(pixel) - PIXEL32_BLUE(pixel))), luminance_error);
					luminance_error = MAX(ABS((long)(PIXEL32_BLUE(pixel) - PIXEL32_RED(pixel))), luminance_error);
					alpha_error = MAX(ABS((long)(PIXEL32_RED(pixel) - PIXEL32_ALPHA(pixel))), alpha_error);
					alpha_error = MAX(ABS((long)(PIXEL32_GREEN(pixel) - PIXEL32_ALPHA(pixel))), alpha_error);
					alpha_error = MAX(ABS((long)(PIXEL32_BLUE(pixel) - PIXEL32_ALPHA(pixel))), alpha_error);
				}

				if (ABS(r_bounds.minimum - r_bounds.maximum) <= maximum_error &&
					ABS(g_bounds.minimum - g_bounds.maximum) <= maximum_error &&
					ABS(b_bounds.minimum - b_bounds.maximum) <= maximum_error)
				{
					if (ABS(a_bounds.minimum - a_bounds.maximum) <= maximum_error)
					{
						DESCRIBE_BITMAP();
						fprintf(file, "%sshould be CONSTANT COLOR RGBA={%d,%d,%d,%d}, err={%d,%d,%d,%d})\n", s,
							r_bounds.minimum, g_bounds.minimum, b_bounds.minimum, a_bounds.minimum,
							r_bounds.maximum - r_bounds.minimum, g_bounds.maximum - g_bounds.minimum, b_bounds.maximum - b_bounds.minimum, a_bounds.maximum - a_bounds.minimum);
					}
					else if (bitmap->format != _bitmap_format_a8)
					{
						DESCRIBE_BITMAP();
						fprintf(file, "%sshould be CONSTANT COLOR RGB={%d,%d,%d}, err={%d,%d,%d}, ALPHA=[%d,%d]\n", s,
							r_bounds.minimum, g_bounds.minimum, b_bounds.minimum,
							r_bounds.maximum - r_bounds.minimum, g_bounds.maximum - g_bounds.minimum, b_bounds.maximum - b_bounds.minimum,
							a_bounds.minimum, a_bounds.maximum);
					}
				}
				else if (has_alpha && alpha_error <= maximum_error)
				{
					DESCRIBE_BITMAP();
					fprintf(file, "%sshould be COMBINED ALPHA-LUMINANCE (LUMINANCE error= %d, LUMINANCE-to-ALPHA error= %d)\n", s, luminance_error, alpha_error);
				}
				else if (has_color && luminance_error <= maximum_error)
				{
					DESCRIBE_BITMAP();
					if (a_bounds.minimum >= 255 - maximum_error && a_bounds.maximum >= 255 - maximum_error)
					{
						fprintf(file, "%sshould be LUMINANCE w/ NO ALPHA (LUMINANCE error= %d, ALPHA=[%d,%d])\n", s, luminance_error, a_bounds.minimum, a_bounds.maximum);
					}
					else
					{
						fprintf(file, "%sshould be SEPARATE ALPHA-LUMINANCE (LUMINANCE error= %d, ALPHA=[%d,%d])\n", s, luminance_error, a_bounds.minimum, a_bounds.maximum);
					}
				}
				else if (is_32_bit && bitmap->width > 32 && bitmap->height > 32)
				{
					DESCRIBE_BITMAP();
					fprintf(file, "%s32-bit COLOR BITMAP larger than 32x32!!\n", s);
				}

				bitmap_delete(copy);
				copy = NULL;
			}
		}
		else if (bitmap->base_address && bitmap->type == _bitmap_type_cube_map && bitmap->width > 4 && group->usage == _bitmap_group_usage_default && bitmap->format != _bitmap_format_dxt1)
		{
			DESCRIBE_BITMAP();
			fprintf(file, "%sCUBE MAP SHOULD BE DXT1\n", s);
		}

		fflush(file);
	}

	return true;
}

static bool fix_model_damage_thresholds(wchar_t const *name, long tag_index, long old_tag_index)
{
	s_model_definition *model = model_definition_get(tag_index);

	if (model->damage_info.count > 0)
	{
		s_model_damage_info *damage_info = TAG_BLOCK_GET_ELEMENT(&model->damage_info, 0, s_model_damage_info);
		long section_count = damage_info->damage_sections.count;

		for (long section_index = 0; section_index < section_count; section_index++)
		{
			s_model_damage_section *section = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_sections, section_index, s_model_damage_section);
			long response_count = section->instantaneous_health_responses.count;

			for (long response_index = 0; response_index < response_count; response_index++)
			{
				s_instantaneous_damage_response *response = TAG_BLOCK_GET_ELEMENT(&section->instantaneous_health_responses, response_index, s_instantaneous_damage_response);

				response->damage_threshold = 1.0f - response->damage_threshold;
			}
		}
	}

	return true;
}

static bool fix_rename_weapon_labels(wchar_t const *name, long tag_index, long old_tag_index)
{
	bool result = false;

	if (tag_index != NONE)
	{
		weapon_definition *weapon = (weapon_definition *)tag_get(WEAPON_DEFINITION_TAG, tag_index);

		weapon->weapon.weapon_name = weapon->weapon.old_label.m_id;
		weapon->weapon.weapon_class_name = string_id_new("fixed");

		if (weapon->weapon.weapon_name == string_id_new("hp") ||
			weapon->weapon.weapon_name == string_id_new("pp") ||
			weapon->weapon.weapon_name == string_id_new("ne") ||
			weapon->weapon.weapon_name == string_id_new("b"))
		{
			weapon->weapon.weapon_class_name = string_id_new("pistol");
		}
		else if (weapon->weapon.weapon_name == string_id_new("ar") ||
			weapon->weapon.weapon_name == string_id_new("pr") ||
			weapon->weapon.weapon_name == string_id_new("sg") ||
			weapon->weapon.weapon_name == string_id_new("sr") ||
			weapon->weapon.weapon_name == string_id_new("f") ||
			weapon->weapon.weapon_name == string_id_new("smg"))
		{
			weapon->weapon.weapon_class_name = string_id_new("rifle");
		}
		else if (weapon->weapon.weapon_name == string_id_new("rl") ||
			weapon->weapon.weapon_name == string_id_new("fr"))
		{
			weapon->weapon.weapon_class_name = string_id_new("missile");
		}
		else if (weapon->weapon.weapon_name == string_id_new("bs") ||
			weapon->weapon.weapon_name == string_id_new("ft"))
		{
			weapon->weapon.weapon_class_name = string_id_new("support");
		}
		else if (weapon->weapon.weapon_name == string_id_new("fb"))
		{
			weapon->weapon.weapon_class_name = string_id_new("blade");
		}
		else if (weapon->weapon.weapon_name == string_id_new("hfr"))
		{
			weapon->weapon.weapon_class_name = string_id_new("unarmed");
		}

		result = true;
	}

	return result;
}

static bool print_weapon_labels(wchar_t const *name, long tag_index, long old_tag_index)
{
	bool result = false;

	if (tag_index != NONE)
	{
		weapon_definition *weapon = (weapon_definition *)tag_get(WEAPON_DEFINITION_TAG, tag_index);
		char const *weapon_name = string_id_get_string_const(weapon->weapon.weapon_name);

		// an original bug: the text is wide, the second name is not
		wprintf(c_string_resource(2927).c_str(), c_string_converter(weapon_name).get_wide(), tag_get_name(tag_index));
		result = true;
	}

	return result;
}

static bool fix_physics_model(wchar_t const *name, long tag_index, long old_tag_index)
{
	bool extracted = false;
	s_physics_model_definition *physics_model = physics_model_definition_get(tag_index);
	tag_import_info *import_info = TAG_BLOCK_GET_ELEMENT(&physics_model->import_info, 0, tag_import_info);

	wprintf(c_string_resource(2928).c_str(), import_info->build);
	wprintf(c_string_resource(2929).c_str(), c_string_converter(import_info->version).get_wide());
	wprintf(c_string_resource(2930).c_str(), c_string_converter(import_info->import_date).get_wide());
	wprintf(c_string_resource(2931).c_str(), c_string_converter(import_info->culprit).get_wide());
	wprintf(c_string_resource(2932).c_str(), c_string_converter(import_info->import_time).get_wide());
	wprintf(c_string_resource(2933).c_str(), import_info->files.count);

	for (long file_index = 0; file_index < import_info->files.count; file_index++)
	{
		tag_import_file *import_file = TAG_BLOCK_GET_ELEMENT(&import_info->files, file_index, tag_import_file);
		s_file_reference file;
		unsigned long error_code;

		wprintf(c_string_resource(2870).c_str());
		wprintf(c_string_resource(2934).c_str(), c_string_converter(import_file->path).get_wide());
		wprintf(c_string_resource(2935).c_str(), c_string_converter(import_file->modification_date).get_wide());
		wprintf(c_string_resource(2936).c_str(), import_file->checksum);
		wprintf(c_string_resource(2937).c_str(), import_file->size);
		wprintf(c_string_resource(2938).c_str(), import_file->zipped_data.size);

		file_reference_create_from_path(&file, import_file->path, false);
		file_create_parent_directories_if_not_present(&file);
		if (file_create(&file) &&
			file_open(&file, FLAG(_permission_write_bit), &error_code) &&
			tag_import_extract_to_file(&physics_model->import_info, file_index, &file))
		{
			wprintf(c_string_resource(2939).c_str());
			extracted = true;
		}
		else
		{
			wprintf(c_string_resource(2940).c_str());
		}

		file_close(&file);
	}

	if (extracted)
	{
		char local_tag_name[k_maximum_filename_length];
		wchar_t *argv[2];
		char *separator;
		wchar_t local_tag_name_wide[260];

		csstrnzcpy(local_tag_name, tag_get_name(tag_index), sizeof(local_tag_name));
		separator = strrchr(local_tag_name, '\\');
		if (separator)
		{
			*separator = '\0';
		}

		if (!MultiByteToWideChar(CP_UTF8, 0, local_tag_name, NONE, local_tag_name_wide, NUMBEROF(local_tag_name_wide)))
		{
			match_assert(THIS_FILE, 5313, false);
		}

		argv[0] = local_tag_name_wide;
		argv[1] = NULL;
		import_physics_model(argv);
	}

	return false;
}

/* The nodes and weights of a compound node replace those of the vertices that refer to it. */
static bool fix_render_model_compound_nodes(wchar_t const *name, long tag_index, long old_tag_index)
{
	render_model_definition *model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, tag_index);
	bool changed = false;

	for (long region_index = 0; region_index < model->regions.count; region_index++)
	{
		render_model_region *region = TAG_BLOCK_GET_ELEMENT(&model->regions, region_index, render_model_region);

		for (long permutation_index = 0; permutation_index < region->permutations.count; permutation_index++)
		{
			render_model_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, render_model_permutation);

			for (long level_index = 0; level_index < NUMBER_OF_GEOMETRY_DETAIL_LEVELS; level_index++)
			{
				long section_index = permutation->section_indices[level_index];

				if (section_index != NONE)
				{
					long section_group_index = model->section_group_indices[level_index];
					render_model_section_group *section_group = section_group_index < model->section_groups.count ? TAG_BLOCK_GET_ELEMENT(&model->section_groups, section_group_index, render_model_section_group) : NULL;
					render_model_section *section = TAG_BLOCK_GET_ELEMENT(&model->sections, section_index, render_model_section);
					render_model_section_data *section_data = TAG_BLOCK_GET_ELEMENT(&section->section_data, 0, render_model_section_data);

					geometry_section *geometry = &section_data->section;

					for (long vertex_index = 0; vertex_index < geometry->raw_vertices.count; vertex_index++)
					{
						geometry_vertex *vertex = TAG_BLOCK_GET_ELEMENT(&geometry->raw_vertices, vertex_index, geometry_vertex);

						if (vertex->point.adjusted_compound_node_index != NONE)
						{
							long compound_node_index = vertex->point.adjusted_compound_node_index;
							byte *node_map = NULL;

							if (section_data->node_map.count > 0)
							{
								node_map = TAG_BLOCK_GET_ELEMENT(&section_data->node_map, 0, byte);
								match_assert(THIS_FILE, 5369, compound_node_index>=0 && compound_node_index<section_data->node_map.count);
								compound_node_index = node_map[compound_node_index];
							}

							compound_node_index -= model->nodes.count;
							if (section_group)
							{
								render_model_compound_node *compound_node = TAG_BLOCK_GET_ELEMENT(&section_group->compound_nodes, compound_node_index, render_model_compound_node);

								for (long node_num = 0; node_num < NUMBEROF(vertex->point.node_indices_NEW); node_num++)
								{
									long node_index = compound_node->node_indices[node_num];

									if (node_index != UNSIGNED_CHAR_MAX)
									{
										if (node_map)
										{
											bool found = false;

											for (long map_index = 0; map_index < section_data->node_map.count; map_index++)
											{
												if (node_map[map_index] == node_index)
												{
													node_index = map_index;
													found = true;
													break;
												}
											}

											match_assert(THIS_FILE, 5404, found);
										}

										vertex->point.node_indices_NEW[node_num] = node_index;
										match_assert(THIS_FILE, 5409, node_num >= 0 && node_num < 3);

										// a compound node has only three weights: the fourth one is read from behind it
										if (node_num < NUMBEROF(vertex->point.node_weights))
										{
											vertex->point.node_weights[node_num] = compound_node->node_weights[node_num];
										}
									}
									else
									{
										vertex->point.node_indices_NEW[node_num] = NONE;
									}
								}
							}

							changed = true;
						}
					}
				}
			}
		}
	}

	if (changed)
	{
		tag_save(tag_index);
	}

	return false;
}

static bool fix_scenery_object(wchar_t const *name, long tag_index, long old_tag_index)
{
	scenery_definition *scenery = (scenery_definition *)tag_get(SCENERY_DEFINITION_TAG, tag_index);

	if (TEST_FLAG(scenery->scenery.flags, 0))
	{
		long crate_index = tag_load(CRATE_DEFINITION_TAG, tag_get_name(tag_index), FLAG(_tag_load_for_editing_bit));

		if (crate_index == NONE)
		{
			crate_index = tag_new(CRATE_DEFINITION_TAG, tag_get_name(tag_index));
		}

		if (crate_index != NONE)
		{
			crate_definition *crate = (crate_definition *)tag_get(CRATE_DEFINITION_TAG, crate_index);

			crate->object.flags = scenery->object.flags;
			crate->object.bounding_radius = scenery->object.bounding_radius;
			crate->object.bounding_offset = scenery->object.bounding_offset;
			crate->object.acceleration_scale = scenery->object.acceleration_scale;
			crate->object.lightmap_shadow_mode = scenery->object.lightmap_shadow_mode;
			crate->object.sweetener_size = scenery->object.sweetener_size;
			crate->object.default_model_variant = scenery->object.default_model_variant;

			if (scenery->object.model.name_length > 0)
			{
				tag_reference_set(&crate->object.model, scenery->object.model.group_tag, scenery->object.model.name);
			}

			if (scenery->object.modifier_shader.name_length > 0)
			{
				tag_reference_set(&crate->object.modifier_shader, scenery->object.modifier_shader.group_tag, scenery->object.modifier_shader.name);
			}

			if (scenery->object.creation_effect.name_length > 0)
			{
				tag_reference_set(&crate->object.creation_effect, scenery->object.creation_effect.group_tag, scenery->object.creation_effect.name);
			}

			if (scenery->object.material_effects.name_length > 0)
			{
				tag_reference_set(&crate->object.material_effects, scenery->object.material_effects.group_tag, scenery->object.material_effects.name);
			}

			crate->object.apply_collision_damage_scale = scenery->object.apply_collision_damage_scale;
			crate->object.minimum_game_acceleration = scenery->object.minimum_game_acceleration;
			crate->object.maximum_game_acceleration = scenery->object.maximum_game_acceleration;
			crate->object.minimum_game_scale = scenery->object.minimum_game_scale;
			crate->object.maximum_game_scale = scenery->object.maximum_game_scale;
			crate->object.minimum_absolute_acceleration = scenery->object.minimum_absolute_acceleration;
			crate->object.maximum_absolute_acceleration = scenery->object.maximum_absolute_acceleration;
			crate->object.minimum_absolute_scale = scenery->object.minimum_absolute_scale;
			crate->object.maximum_absolute_scale = scenery->object.maximum_absolute_scale;
			crate->object.hud_text_message_index = scenery->object.hud_text_message_index;

			// the elements of the blocks belong to both tags after this
			csmemcpy(&crate->object.attachments, &scenery->object.attachments, sizeof(tag_block));
			csmemcpy(&crate->object.widgets, &scenery->object.widgets, sizeof(tag_block));
			csmemcpy(&crate->object.functions, &scenery->object.functions, sizeof(tag_block));
			csmemcpy(&crate->object.change_colors, &scenery->object.change_colors, sizeof(tag_block));
			csmemcpy(&crate->object.predicted_resources, &scenery->object.predicted_resources, sizeof(tag_block));

			tag_save(crate_index);
		}
	}

	return false;
}

static bool fix_clear_animation_production_flags(wchar_t const *name, long tag_index, long old_tag_index)
{
	bool result = false;

	if (tag_index != NONE)
	{
		c_model_animation_graph *graph = c_model_animation_graph::get_writable(tag_index);

		for (long animation_index = 0; animation_index < graph->resources.animations.count; animation_index++)
		{
			c_model_animation *animation = graph->get_local_writable_animation(animation_index);

			SET_FLAG(animation->production_flags, 1, false);
		}

		result = true;
	}

	return result;
}

static bool fix_update_animation_graph(wchar_t const *name, long tag_index, long old_tag_index)
{
	bool result = false;

	if (tag_index != NONE)
	{
		c_model_animation_graph *graph = c_model_animation_graph::get_writable(tag_index);
		static string_id stand_name = string_id_new("stand");
		static string_id alert_name = string_id_new("alert");
		static string_id aim_still_name = string_id_new("aim_still");
		static string_id aim_moving_name = string_id_new("aim_moving");
		c_animation_mode const *combat_mode = graph->find_mode(_string_id_combat);
		c_animation_mode const *patrol_mode = graph->find_mode(_string_id_patrol);
		bool renamed = false;

		for (long mode_index = 0; mode_index < graph->contents.modes.count; mode_index++)
		{
			c_animation_mode *mode = (c_animation_mode *)tag_block_get_element(&graph->contents.modes, mode_index);

			if (mode->name == stand_name)
			{
				if (!combat_mode)
				{
					mode->name = _string_id_combat;
					renamed = true;
					error(_error_category_animation, _error_silent, c_string_resource(2941).c_str(), c_string_converter(tag_get_name(tag_index)).get_wide());
				}
				else
				{
					error(_error_category_animation, _error_silent, c_string_resource(2942).c_str(), c_string_converter(tag_get_name(tag_index)).get_wide());
				}
			}

			if (mode->name == alert_name)
			{
				if (!patrol_mode)
				{
					mode->name = _string_id_patrol;
					renamed = true;
					error(_error_category_animation, _error_silent, c_string_resource(2943).c_str(), c_string_converter(tag_get_name(tag_index)).get_wide());
				}
				else
				{
					error(_error_category_animation, _error_silent, c_string_resource(2944).c_str(), c_string_converter(tag_get_name(tag_index)).get_wide());
				}
			}

			for (long class_index = 0; class_index < mode->weapon_class.count; class_index++)
			{
				c_weapon_class *weapon_class = (c_weapon_class *)tag_block_get_element(&mode->weapon_class, class_index);

				for (long type_index = 0; type_index < weapon_class->types.count; type_index++)
				{
					c_weapon_type *weapon_type = (c_weapon_type *)tag_block_get_element(&weapon_class->types, type_index);

					for (long overlay_index = 0; overlay_index < weapon_type->overlays.count; overlay_index++)
					{
						s_animation_entry *overlay = (s_animation_entry *)tag_block_get_element(&weapon_type->overlays, overlay_index);

						if (overlay->name == aim_still_name)
						{
							c_animation_id aim_screen = weapon_type->find_overlay(_string_id_aim_still_up);

							if (!aim_screen.valid())
							{
								overlay->name = _string_id_aim_still_up;
								renamed = true;
								error(_error_category_animation, _error_silent, c_string_resource(2945).c_str(), c_string_converter(tag_get_name(tag_index)).get_wide(), c_string_converter(string_id_get_string_const(mode->name)).get_wide(), c_string_converter(string_id_get_string_const(weapon_class->name)).get_wide(), c_string_converter(string_id_get_string_const(weapon_type->name)).get_wide());
							}
							else
							{
								error(_error_category_animation, _error_silent, c_string_resource(2946).c_str(), c_string_converter(tag_get_name(tag_index)).get_wide(), c_string_converter(string_id_get_string_const(mode->name)).get_wide(), c_string_converter(string_id_get_string_const(weapon_class->name)).get_wide(), c_string_converter(string_id_get_string_const(weapon_type->name)).get_wide());
							}
						}

						if (overlay->name == aim_moving_name)
						{
							c_animation_id aim_screen = weapon_type->find_overlay(_string_id_aim_move_up);

							if (!aim_screen.valid())
							{
								overlay->name = _string_id_aim_move_up;
								renamed = true;
								error(_error_category_animation, _error_silent, c_string_resource(2947).c_str(), c_string_converter(tag_get_name(tag_index)).get_wide(), c_string_converter(string_id_get_string_const(mode->name)).get_wide(), c_string_converter(string_id_get_string_const(weapon_class->name)).get_wide(), c_string_converter(string_id_get_string_const(weapon_type->name)).get_wide());
							}
							else
							{
								error(_error_category_animation, _error_silent, c_string_resource(2948).c_str(), c_string_converter(tag_get_name(tag_index)).get_wide(), c_string_converter(string_id_get_string_const(mode->name)).get_wide(), c_string_converter(string_id_get_string_const(weapon_class->name)).get_wide(), c_string_converter(string_id_get_string_const(weapon_type->name)).get_wide());
							}
						}
					}
				}
			}
		}

		if (renamed)
		{
			graph->sort_contents();
		}

		for (long animation_index = 0; animation_index < graph->resources.animations.count; animation_index++)
		{
			c_model_animation *animation = graph->get_local_writable_animation(animation_index);
			c_animation_graph_tokens token_string(string_id_get_string_const(animation->name));

			token_string.convert_old_names();
			if (token_string.get_name() != animation->name)
			{
				c_animation_id new_id = graph->find_animation(token_string.get_name());

				if (new_id.valid())
				{
					error(_error_category_animation, _error_silent, c_string_resource(2949).c_str(), c_string_converter(tag_get_name(tag_index)).get_wide(), c_string_converter(string_id_get_string_const(animation->name)).get_wide(), c_string_converter(string_id_get_string_const(token_string.get_name())).get_wide());
				}
				else
				{
					error(_error_category_animation, _error_silent, c_string_resource(2950).c_str(), c_string_converter(tag_get_name(tag_index)).get_wide(), c_string_converter(string_id_get_string_const(animation->name)).get_wide(), c_string_converter(string_id_get_string_const(token_string.get_name())).get_wide());
					animation->name = token_string.get_name();
				}
			}
		}

		graph->recompress_animations(tag_index, graph->resources.compression_codec_version != 6, true);
		result = true;
	}

	return result;
}

static bool fix_structure_new_visibility(wchar_t const *name, long tag_index, long old_tag_index)
{
	bool extracted = false;
	bool is_jms;
	char filename[k_maximum_filename_length];
	structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, tag_index);

	if (structure->import_info.count > 0)
	{
		tag_import_info *import_info = TAG_BLOCK_GET_ELEMENT(&structure->import_info, 0, tag_import_info);

		for (long file_index = 0; file_index < import_info->files.count; file_index++)
		{
			tag_import_file *import_file = TAG_BLOCK_GET_ELEMENT(&import_info->files, file_index, tag_import_file);
			s_file_reference file;
			unsigned long error_code;

			wprintf(c_string_resource(2870).c_str());
			wprintf(c_string_resource(2951).c_str(), c_string_converter(import_file->path).get_wide());
			file_reference_create_from_path(&file, import_file->path, false);
			file_create_parent_directories_if_not_present(&file);

			if (csstristr(import_file->path, "jms"))
			{
				is_jms = true;
			}
			else
			{
				is_jms = false;
			}

			if (file_create(&file) &&
				file_open(&file, FLAG(_permission_write_bit), &error_code) &&
				tag_import_extract_to_file(&structure->import_info, file_index, &file))
			{
				csstrnzcpy(filename, import_file->path, sizeof(filename));
				extracted = true;
			}
			else
			{
				filename[0] = '\n';
				wprintf(c_string_resource(2952).c_str());
			}

			file_close(&file);
		}
	}

	if (extracted)
	{
		wchar_t filename_wide[260];
		wchar_t *argv[2];

		if (!MultiByteToWideChar(CP_UTF8, 0, filename, NONE, filename_wide, NUMBEROF(filename_wide)))
		{
			match_assert(THIS_FILE, 5760, false);
		}

		argv[0] = wcsstr(filename_wide, L"scenarios");
		argv[1] = NULL;
		if (!argv[0])
		{
			argv[0] = wcsstr(filename_wide, L"test");
		}

		if (!argv[0])
		{
			wprintf(c_string_resource(2953).c_str());
			fflush(stdout);
		}

		if (is_jms)
		{
			import_structure_from_jms(argv);
		}
		else
		{
			structure_new_from_ass(argv);
		}
	}

	return false;
}

/* Finds the materials whose names have more than three words. */
static bool check_structure_materials(wchar_t const *name, long tag_index, long old_tag_index)
{
	bool extracted = false; // never read
	bool is_jms;
	char filename[k_maximum_filename_length];
	structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, tag_index);

	if (structure->import_info.count > 0)
	{
		tag_import_info *import_info = TAG_BLOCK_GET_ELEMENT(&structure->import_info, 0, tag_import_info);

		for (long file_index = 0; file_index < import_info->files.count; file_index++)
		{
			tag_import_file *import_file = TAG_BLOCK_GET_ELEMENT(&import_info->files, file_index, tag_import_file);
			s_file_reference file;
			unsigned long error_code;
			unsigned long size;
			char *buffer;
			char *text;

			wprintf(c_string_resource(2870).c_str());
			file_reference_create_from_path(&file, import_file->path, false);
			file_create_parent_directories_if_not_present(&file);

			if (csstristr(import_file->path, "jms"))
			{
				is_jms = true;
			}
			else
			{
				is_jms = false;
			}

			if (file_create(&file) &&
				file_open(&file, FLAG(_permission_read_bit) | FLAG(_permission_write_bit), &error_code) &&
				tag_import_extract_to_file(&structure->import_info, file_index, &file))
			{
				csstrnzcpy(filename, import_file->path, sizeof(filename));
				extracted = true;
			}
			else
			{
				filename[0] = '\n';
				wprintf(c_string_resource(2952).c_str());
			}

			// the buffer is neither terminated nor freed, and the file stays open
			file_get_size(&file, &size);
			buffer = (char *)match_malloc(THIS_FILE, 5862, size);
			file_set_position(&file, 0, false);
			file_read(&file, size, true, buffer);

			text = buffer;
			while (!is_jms)
			{
				char *material = strstr(text, ";MATERIAL");

				if (!material)
				{
					break;
				}

				char *material_name = strstr(material, "\"");

				if (!material_name)
				{
					continue;
				}

				char *second_quote = strstr(material_name + 1, "\"");

				match_assert(THIS_FILE, 5881, second_quote);

				if (!second_quote)
				{
					continue;
				}

				while (isspace(second_quote[-1]))
				{
					second_quote--;
				}

				*second_quote = '\0';
				material_name++;
				text = second_quote + 1;

				long space_count = 0;
				char *character = material_name;

				while (character)
				{
					character = strchr(character, ' ');

					if (!character || character > second_quote)
					{
						break;
					}

					space_count++;
					character++;
				}

				if (space_count <= 1)
				{
					// a name without collection
				}
				else if (space_count == 2)
				{
					// a collection and a name
				}
				else
				{
					wprintf(c_string_resource(2954).c_str(), c_string_converter(name).get_wide(), c_string_converter(material_name).get_wide());
				}
			}
		}
	}

	return false;
}

static bool check_unused_variants(wchar_t const *name, long tag_index, long old_tag_index)
{
	s_model_definition *model = model_definition_get(tag_index);

	for (long variant_index = 0; variant_index < model->variants.count; variant_index++)
	{
		s_model_variant *variant = TAG_BLOCK_GET_ELEMENT(&model->variants, variant_index, s_model_variant);

		if (csmemcmp(variant->unused24, g_zero_buffer, sizeof(variant->unused24)))
		{
			error(_error_silent, c_string_resource(2955).c_str(), c_string_converter(tag_get_name(tag_index)).get_wide(), variant_index, c_string_converter(string_id_get_string_const(variant->name)).get_wide(), ((long const *)variant->unused24)[0], ((long const *)variant->unused24)[1], ((long const *)variant->unused24)[2], ((long const *)variant->unused24)[3], ((long const *)variant->unused24)[4], ((long const *)variant->unused24)[5]);
		}
	}

	return false;
}

static bool fix_resave_tag(wchar_t const *name, long tag_index, long old_tag_index)
{
	bool result = false;

	if (tag_index != NONE)
	{
		result = true;
	}

	return result;
}

static bool fix_convert_acceleration_screen(wchar_t const *name, long tag_index, long old_tag_index)
{
	bool result = false;

	if (tag_index != NONE)
	{
		unit_definition *unit = unit_definition_get(tag_index);

		unit_seat_acceleration_convert(&unit->unit.acceleration, &unit->unit.acceleration.scale);
		result = true;
	}

	return result;
}

static bool fix_effect_times(wchar_t const *name, long tag_index, long old_tag_index)
{
	bool result = false;

	if (tag_index != NONE)
	{
		effect_definition *effect = effect_definition_get(tag_index);

		for (long event_index = 0; event_index < effect->events.count; event_index++)
		{
			effect_event_definition *event = TAG_BLOCK_GET_ELEMENT(&effect->events, event_index, effect_event_definition);

			for (long part_index = 0; part_index < event->parts.count; part_index++)
			{
				effect_part_definition *part = TAG_BLOCK_GET_ELEMENT(&event->parts, part_index, effect_part_definition);

				part->velocity_lower_bound *= TICKS_PER_SECOND;
				part->velocity_upper_bound *= TICKS_PER_SECOND;
				part->angular_velocity_lower_bound *= TICKS_PER_SECOND;
				part->angular_velocity_upper_bound *= TICKS_PER_SECOND;
			}
		}

		result = true;
	}

	return result;
}

static bool fix_globals_times(wchar_t const *name, long tag_index, long old_tag_index)
{
	bool result = false;

	if (tag_index != NONE)
	{
		s_game_globals *game_globals = (s_game_globals *)tag_get(GAME_GLOBALS_DEFINITION_TAG, tag_index);

		result = true;

		if (game_globals->ai_globals.count > 0)
		{
			s_ai_globals_definition *ai_globals = TAG_BLOCK_GET_ELEMENT(&game_globals->ai_globals, 0, s_ai_globals_definition);

			for (long jump_index = 0; jump_index < (long)NUMBEROF(ai_globals->jump_speeds); jump_index++)
			{
				ai_globals->jump_speeds[jump_index] *= TICKS_PER_SECOND;
			}
		}
		else
		{
			error(_error_silent, c_string_resource(2956).c_str());
			result = false;
		}

		if (game_globals->player_information.count > 0)
		{
			s_game_globals_player_information *player_information = TAG_BLOCK_GET_ELEMENT(&game_globals->player_information, 0, s_game_globals_player_information);

			player_information->run_acceleration *= TICKS_PER_SECOND;
			player_information->sneak_acceleration *= TICKS_PER_SECOND;
			player_information->airborne_acceleration *= TICKS_PER_SECOND;
		}
		else
		{
			error(_error_silent, c_string_resource(2957).c_str());
			result = false;
		}
	}

	return result;
}

/* the names of this and of fix_character_physics_times are ours */
static void fix_seat_acceleration_times(unit_seat_acceleration *acceleration)
{
	scale_vector3d(&acceleration->scale, TICKS_PER_SECOND, &acceleration->scale);
}

static bool fix_unit_times(wchar_t const *name, long tag_index, long old_tag_index)
{
	bool result = false;

	if (tag_index != NONE)
	{
		unit_definition *unit_definition = unit_definition_get(tag_index);

		fix_seat_acceleration_times(&unit_definition->unit.acceleration);

		for (long seat_index = 0; seat_index < unit_definition->unit.seats.count; seat_index++)
		{
			unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 6423, unit_definition)->unit.seats, seat_index, unit_seat);

			fix_seat_acceleration_times(&seat->acceleration);
		}

		result = true;
	}

	return result;
}

static void fix_character_physics_times(s_character_physics_definition *physics)
{
	s_character_physics_flying_definition *flying = &physics->flying;

	flying->flying_angular_acceleration *= TICKS_PER_SECOND;
}

static bool fix_biped_times(wchar_t const *name, long tag_index, long old_tag_index)
{
	bool result = false;

	if (tag_index != NONE)
	{
		biped_definition *biped = biped_definition_get(tag_index);

		fix_character_physics_times(&biped->biped.physics);
		biped->biped.jump_velocity *= TICKS_PER_SECOND;
		result = true;
	}

	return result;
}

static void fix_vehicle_physics_times(s_havok_vehicle_physics_definition *physics)
{
	physics->ground_damp_factor *= TICKS_PER_SECOND;

	for (long point_index = 0; point_index < physics->anti_gravity_points.count; point_index++)
	{
		s_anti_gravity_point_definition *point = TAG_BLOCK_GET_ELEMENT(&physics->anti_gravity_points, point_index, s_anti_gravity_point_definition);

		point->antigrav_damp_fraction *= TICKS_PER_SECOND;
	}
}

static bool fix_vehicle_times(wchar_t const *name, long tag_index, long old_tag_index)
{
	bool result = false;

	if (tag_index != NONE)
	{
		vehicle_definition *vehicle_definition = (struct vehicle_definition *)tag_get(VEHICLE_DEFINITION_TAG, tag_index);

		fix_vehicle_physics_times(&vehicle_definition->vehicle.physics);
		vehicle_definition->vehicle.engine_moment *= TICKS_PER_SECOND;

		for (long gear_index = 0; gear_index < vehicle_definition->vehicle.gears.count; gear_index++)
		{
			s_vehicle_gear *gear = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 6505, vehicle_definition)->vehicle.gears, gear_index, s_vehicle_gear);

			for (long curve_index = 0; curve_index < 2; curve_index++)
			{
				s_toruqe_curve *curve = curve_index == 0 ? &gear->loaded : &gear->cruising;

				curve->min_torque *= SQR(TICKS_PER_SECOND);
				curve->max_torque *= SQR(TICKS_PER_SECOND);
				curve->torque_at_max_angular_velocity *= SQR(TICKS_PER_SECOND);
				curve->torque_at_2x_max_angular_velocity *= SQR(TICKS_PER_SECOND);
			}
		}

		vehicle_definition->vehicle.speed.maximum_forward_speed *= TICKS_PER_SECOND;
		vehicle_definition->vehicle.speed.maximum_reverse_speed *= TICKS_PER_SECOND;
		vehicle_definition->vehicle.speed.acceleration *= SQR(TICKS_PER_SECOND);
		vehicle_definition->vehicle.speed.deceleration *= SQR(TICKS_PER_SECOND);
		vehicle_definition->vehicle.slide.maximum_forward_speed *= TICKS_PER_SECOND;
		vehicle_definition->vehicle.slide.maximum_reverse_speed *= TICKS_PER_SECOND;
		vehicle_definition->vehicle.slide.acceleration *= SQR(TICKS_PER_SECOND);
		vehicle_definition->vehicle.slide.deceleration *= SQR(TICKS_PER_SECOND);
		vehicle_definition->vehicle.turn_rate *= TICKS_PER_SECOND;
		result = true;
	}

	return result;
}

static bool fix_creature_times(wchar_t const *name, long tag_index, long old_tag_index)
{
	bool result = false;

	if (tag_index != NONE)
	{
		creature_definition *creature = (creature_definition *)tag_get(CREATURE_DEFINITION_TAG, tag_index);

		fix_character_physics_times(&creature->creature.physics);
		result = true;
	}

	return result;
}

static bool count_scripts(wchar_t const *name, long tag_index, long old_tag_index)
{
	bool result = false;

	if (tag_index != NONE)
	{
		scenario *scenario_definition = (scenario *)tag_get(SCENARIO_GROUP_TAG, tag_index);
		long script_counts[NUMBER_OF_HS_SCRIPT_TYPES];
		long script_index;
		long thread_count = 0;

		csmemset(script_counts, 0, sizeof(script_counts));

		for (script_index = 0; script_index < scenario_definition->hs_scripts.count; script_index++)
		{
			hs_script *script = TAG_BLOCK_GET_ELEMENT(&scenario_definition->hs_scripts, script_index, hs_script);

			match_assert(THIS_FILE, 6576, script->script_type>=0 && script->script_type<NUMBER_OF_HS_SCRIPT_TYPES);
			script_counts[script->script_type]++;

			if (script->script_type == 0 || script->script_type == 1 || script->script_type == 2)
			{
				thread_count++;
			}
		}

		// the number of stub scripts is printed with %s
		wprintf(c_string_resource(2958).c_str(), tag_get_name(tag_index), thread_count, script_counts[0], script_counts[1], script_counts[2], script_counts[3], script_counts[4], script_counts[5]);
		result = true;
	}

	return result;
}

/* Nothing is removed any more, the interfaces are only looked at. */
static bool fix_remove_weapon_huds(wchar_t const *name, long tag_index, long old_tag_index)
{
	bool result = false;

	if (tag_index != NONE)
	{
		result = true;
	}

	return result;
}

static bool remove_unit_huds(wchar_t const *name, long tag_index, long old_tag_index)
{
	bool result = false;

	if (tag_index != NONE)
	{
		unit_definition *unit_def = unit_definition_get(tag_index);
		long interface_count = unit_def->unit.new_hud_interfaces.count;
		long interface_index;

		// in 2007 it only looks at them
		for (interface_index = 0; interface_index < interface_count; interface_index++)
		{
			unit_hud_reference *reference = TAG_BLOCK_GET_ELEMENT(&unit_def->unit.new_hud_interfaces, interface_index, unit_hud_reference);
		}

		long seat_count = unit_def->unit.seats.count;

		for (long seat_index = 0; seat_index < seat_count; seat_index++)
		{
			unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 6647, unit_def)->unit.seats, seat_index, unit_seat);

			interface_count = seat->new_hud_interfaces.count;
			for (interface_index = 0; interface_index < interface_count; interface_index++)
			{
				unit_hud_reference *reference = TAG_BLOCK_GET_ELEMENT(&seat->new_hud_interfaces, interface_index, unit_hud_reference);
			}
		}

		result = true;
	}

	return result;
}

/* The names of these two are ours. */
static bool fix_new_renderer_structure(wchar_t const *name, long tag_index, long old_tag_index)
{
	bool result = false;

	if (tag_index != NONE)
	{
		result = true;
	}

	return result;
}

static bool fix_new_renderer_render_model(wchar_t const *name, long tag_index, long old_tag_index)
{
	bool result = false;

	if (tag_index != NONE)
	{
		result = true;
	}

	return result;
}

static bool fix_lightmap(wchar_t const *name, long tag_index, long old_tag_index)
{
	bool result = false;

	if (tag_index != NONE)
	{
		structure_lightmap *lightmap = (structure_lightmap *)tag_get(STRUCTURE_LIGHTMAP_TAG, tag_index);

		tag_block_resize(&lightmap->groups, 0);
		result = true;
	}

	return result;
}

static bool fix_particle_movement(wchar_t const *name, long tag_index, long old_tag_index)
{
	c_particle_movement_definition const *movement = c_particle_movement_definition::get(tag_index);

	if (TEST_FLAG(movement->get_flags(), c_particle_movement_definition::_flag_collide_with_structure))
	{
		wprintf(c_string_resource(2959).c_str(), c_string_converter(tag_get_name(tag_index)).get_wide());
	}

	if (movement->get_flags() & (FLAG(c_particle_movement_definition::_flag_collide_with_scenery) | FLAG(c_particle_movement_definition::_flag_collide_with_vehicles) | FLAG(c_particle_movement_definition::_flag_collide_with_bipeds)))
	{
		wprintf(c_string_resource(2960).c_str(), c_string_converter(tag_get_name(tag_index)).get_wide());
	}

	if (TEST_FLAG(movement->get_flags(), c_particle_movement_definition::_flag_collide_with_media))
	{
		wprintf(c_string_resource(2961).c_str(), c_string_converter(tag_get_name(tag_index)).get_wide());
	}

	return tag_index != NONE;
}

static bool export_import_info_files(tag_block const *import_info_block, bool *has_jms_file)
{
	bool success = true;

	if (has_jms_file)
	{
		*has_jms_file = false;
	}

	if (import_info_block->count > 0)
	{
		tag_import_info *import_info = TAG_BLOCK_GET_ELEMENT(import_info_block, 0, tag_import_info);

		if (import_info->files.count > 0)
		{
			for (long file_index = 0; file_index < import_info->files.count; file_index++)
			{
				tag_import_file *import_file = TAG_BLOCK_GET_ELEMENT(&import_info->files, file_index, tag_import_file);
				s_file_reference file;
				unsigned long error_code;

				if (has_jms_file && csstristr(import_file->path, ".jms"))
				{
					*has_jms_file = true;
				}

				file_reference_create_from_path(&file, import_file->path, false);
				file_create_parent_directories_if_not_present(&file);
				if (file_create(&file) &&
					file_open(&file, FLAG(_permission_write_bit), &error_code) &&
					tag_import_extract_to_file(import_info_block, file_index, &file))
				{
					// written
				}
				else
				{
					error(_error_silent, c_string_resource(2962).c_str(), c_string_converter(import_file->path).get_wide());
					success = false;
				}

				file_close(&file);
			}
		}
		else
		{
			error(_error_silent, c_string_resource(2963).c_str());
			success = false;
		}
	}
	else
	{
		error(_error_silent, c_string_resource(2964).c_str());
		success = false;
	}

	return success;
}

static bool reimport_structure_bsp(wchar_t const *name, long tag_index, long old_tag_index)
{
	structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, tag_index);
	bool found_jms_file;

	if (export_import_info_files(&structure->import_info, &found_jms_file))
	{
		wchar_t munged_name[k_maximum_filename_length];
		wchar_t *argv[2];

		csstrnzcpy(munged_name, name, NUMBEROF(munged_name));
		argv[0] = munged_name;
		argv[1] = wcsrchr(munged_name, L'\\');
		if (argv[1])
		{
			if (found_jms_file)
			{
				import_structure(argv);
			}
			else
			{
				structure_new(argv);
			}
		}
		else
		{
			error(_error_silent, c_string_resource(2965).c_str(), c_string_converter(name).get_wide());
		}
	}

	return false;
}

static bool reimport_collision_model(wchar_t const *name, long tag_index, long old_tag_index)
{
	collision_model_definition *collision_model = (collision_model_definition *)tag_get(COLLISION_MODEL_DEFINITION_TAG, tag_index);

	if (export_import_info_files(&collision_model->import_info, NULL))
	{
		wchar_t munged_name[k_maximum_filename_length];
		wchar_t *argv[2];

		csstrnzcpy(munged_name, name, NUMBEROF(munged_name));
		argv[0] = munged_name;
		argv[1] = wcsrchr(munged_name, L'\\');
		if (argv[1])
		{
			*argv[1] = L'\0';
			argv[1]++;
			import_collision_model(argv);
		}
	}

	return false;
}

static bool find_object_inheriting_markers(wchar_t const *name, long tag_index, long old_tag_index)
{
	bool result = false;

	if (tag_index != NONE)
	{
		object_definition *object = object_definition_get(tag_index);

		if (object->object.flags.test(_object_is_extension_of_parent_bit))
		{
			result = true;
		}
	}

	return result;
}

static bool fix_animation_references(wchar_t const *name, long tag_index, long old_tag_index)
{
	if (tag_index != NONE)
	{
		recursive_field_iterator field_iter(tag_index);

		field_iter.add_scan_type(_field_tag_reference);
		while (field_iter.next())
		{
			tag_reference *reference = (tag_reference *)field_iter.get().address;

			if (reference && reference->group_tag != NONE && reference->name_length > 0 && reference->group_tag == old_animation_graph_tag)
			{
				reference->group_tag = MODEL_ANIMATION_GRAPH_TAG;
			}
		}
	}

	return true;
}

/* 2007 has nothing in it. The name is ours, like those of the functions behind the four new fixes that follow. */
static bool copy_out_pixel_shaders(wchar_t const *name, long tag_index, long old_tag_index)
{
	return false;
}

static bool report_bitmap_format(wchar_t const *name, long tag_index, long old_tag_index)
{
	static FILE *file = NULL;
	bitmap_group const *group = bitmap_group_get(tag_index);

	if (!file)
	{
		fopen_s(&file, "bitmaps.csv", "w");
	}

	if (!file)
	{
		return true;
	}

	// here and in the next function an original bug: the name is wide, the text is not
	fprintf(file, "\"%s\",", name);

	switch (group->type)
	{
		case _bitmap_group_type_2d_textures:
			fprintf(file, "\"_bitmap_group_type_2d_textures\"");
			break;
		case _bitmap_group_type_3d_textures:
			fprintf(file, "\"_bitmap_group_type_3d_textures\"");
			break;
		case _bitmap_group_type_cube_maps:
			fprintf(file, "\"_bitmap_group_type_cube_maps\"");
			break;
		case _bitmap_group_type_sprites:
			fprintf(file, "\"_bitmap_group_type_sprites\"");
			break;
		case _bitmap_group_type_interface_bitmaps:
			fprintf(file, "\"_bitmap_group_type_interface_bitmaps\"");
			break;
		default:
			fprintf(file, "%d", group->type);
			break;
	}

	fprintf(file, ",");

	switch (group->format)
	{
		case _bitmap_group_format_compressed_color_key_transparency:
			fprintf(file, "\"_bitmap_group_format_compressed_color_key_transparency\"");
			break;
		case _bitmap_group_format_compressed_explicit_alpha:
			fprintf(file, "\"_bitmap_group_format_compressed_explicit_alpha\"");
			break;
		case _bitmap_group_format_compressed_interpolated_alpha:
			fprintf(file, "\"_bitmap_group_format_compressed_interpolated_alpha\"");
			break;
		case _bitmap_group_format_16bit_color:
			fprintf(file, "\"_bitmap_group_format_16bit_color\"");
			break;
		case _bitmap_group_format_32bit_color:
			fprintf(file, "\"_bitmap_group_format_32bit_color\"");
			break;
		case _bitmap_group_format_monochrome:
			fprintf(file, "\"_bitmap_group_format_monochrome\"");
			break;
		default:
			fprintf(file, "%d", group->format);
			break;
	}

	fprintf(file, ",");

	switch (group->usage)
	{
		case _bitmap_group_usage_alpha_blend:
			fprintf(file, "\"_bitmap_group_usage_alpha_blend\"");
			break;
		case _bitmap_group_usage_default:
			fprintf(file, "\"_bitmap_group_usage_default\"");
			break;
		case _bitmap_group_usage_height_map:
			fprintf(file, "\"_bitmap_group_usage_height_map\"");
			break;
		case _bitmap_group_usage_detail_map:
			fprintf(file, "\"_bitmap_group_usage_detail_map\"");
			break;
		case _bitmap_group_usage_light_map:
			fprintf(file, "\"_bitmap_group_usage_light_map\"");
			break;
		case _bitmap_group_usage_vector_map:
			fprintf(file, "\"_bitmap_group_usage_vector_map\"");
			break;
		case _bitmap_group_usage_height_map_blue_255:
			fprintf(file, "\"_bitmap_group_usage_height_map_2d_BLUE_255\"");
			break;
		case _bitmap_group_usage_embm:
			fprintf(file, "\"_bitmap_group_usage_embm\"");
			break;
		case _bitmap_group_usage_height_map_a8l8:
			fprintf(file, "\"_bitmap_group_usage_height_map_2d_A8L8\"");
			break;
		case _bitmap_group_usage_height_map_g8b8:
			fprintf(file, "\"_bitmap_group_usage_height_map_2d_G8B8\"");
			break;
		case _bitmap_group_usage_height_map_g8b8_with_alpha:
			fprintf(file, "\"_bitmap_group_usage_height_map_2d_G8B8_keep_ALPHA_green_to_RED\"");
			break;
		default:
			fprintf(file, "%d", group->usage);
			break;
	}

	fprintf(file, ",");

	switch (group->force_format)
	{
		case _bitmap_group_force_format_default:
			fprintf(file, "\"_bitmap_group_force_default_format\"");
			break;
		case _bitmap_group_force_format_g8b8:
			fprintf(file, "\"_bitmap_group_force_g8b8_format\"");
			break;
		case _bitmap_group_force_format_dxt1:
			fprintf(file, "\"_bitmap_group_force_dxt1_format\"");
			break;
		case _bitmap_group_force_format_dxt3:
			fprintf(file, "\"_bitmap_group_force_dxt3_format\"");
			break;
		case _bitmap_group_force_format_dxt5:
			fprintf(file, "\"_bitmap_group_force_dxt5_format\"");
			break;
		case _bitmap_group_force_format_ay8:
			fprintf(file, "\"_bitmap_group_force_ay8_format\"");
			break;
		case _bitmap_group_force_format_a4r4g4b4:
			fprintf(file, "\"_bitmap_group_force_a4r4g4b4_format\"");
			break;
		default:
			fprintf(file, "%d", group->force_format);
			break;
	}

	fprintf(file, "\n");

	for (short bitmap_index = 0; bitmap_index < group->bitmaps.count; bitmap_index++)
	{
		bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 7118, group)->bitmaps, bitmap_index, bitmap_data);

		fprintf(file, ",%d,", bitmap_index);

		switch (bitmap->format)
		{
			case _bitmap_format_a8:
				fprintf(file, "\"_bitmap_format_a8\"");
				break;
			case _bitmap_format_y8:
				fprintf(file, "\"_bitmap_format_y8\"");
				break;
			case _bitmap_format_ay8:
				fprintf(file, "\"_bitmap_format_ay8\"");
				break;
			case _bitmap_format_a8y8:
				fprintf(file, "\"_bitmap_format_a8y8\"");
				break;
			case _bitmap_format_unused1:
				fprintf(file, "\"_bitmap_format_i4\"");
				break;
			case _bitmap_format_unused2:
				fprintf(file, "\"_bitmap_format_a4\"");
				break;
			case _bitmap_format_r5g6b5:
				fprintf(file, "\"_bitmap_format_r5g6b5\"");
				break;
			case _bitmap_format_unused3:
				fprintf(file, "\"_bitmap_format_unused3\"");
				break;
			case _bitmap_format_a1r5g5b5:
				fprintf(file, "\"_bitmap_format_a1r5g5b5\"");
				break;
			case _bitmap_format_a4r4g4b4:
				fprintf(file, "\"_bitmap_format_a4r4g4b4\"");
				break;
			case _bitmap_format_x8r8g8b8:
				fprintf(file, "\"_bitmap_format_x8r8g8b8\"");
				break;
			case _bitmap_format_a8r8g8b8:
				fprintf(file, "\"_bitmap_format_a8r8g8b8\"");
				break;
			case _bitmap_format_unused4:
				fprintf(file, "\"_bitmap_format_a1\"");
				break;
			case _bitmap_format_unused5:
				fprintf(file, "\"_bitmap_format_unused5\"");
				break;
			case _bitmap_format_dxt1:
				fprintf(file, "\"_bitmap_format_dxt1\"");
				break;
			case _bitmap_format_dxt3:
				fprintf(file, "\"_bitmap_format_dxt3\"");
				break;
			case _bitmap_format_dxt5:
				fprintf(file, "\"_bitmap_format_dxt5\"");
				break;
			case _bitmap_format_p8_bump:
				fprintf(file, "\"_bitmap_format_p8_bump\"");
				break;
			case _bitmap_format_p8:
				fprintf(file, "\"_bitmap_format_p8\"");
				break;
			case _bitmap_format_argbfp32:
				fprintf(file, "\"_bitmap_format_argbfp32\"");
				break;
			case _bitmap_format_rgbfp32:
				fprintf(file, "\"_bitmap_format_rgbfp32\"");
				break;
			case _bitmap_format_rgbfp16:
				fprintf(file, "\"_bitmap_format_rgbfp16\"");
				break;
			case _bitmap_format_v8u8:
				fprintf(file, "\"_bitmap_format_v8u8\"");
				break;
			case _bitmap_format_g8b8:
				fprintf(file, "\"_bitmap_format_g8b8\"");
				break;
			default:
				fprintf(file, "%d", bitmap->format);
				break;
		}

		fprintf(file, "\n");
	}

	return true;
}

static bool make_bitmap_pc_safe(wchar_t const *name, long tag_index, long old_tag_index)
{
	static FILE *file = NULL;
	bitmap_group *group = bitmap_group_get(tag_index);

	if (!file)
	{
		fopen_s(&file, "fixed-bitmaps.txt", "w");
	}

	if (!file)
	{
		error(_error_silent, c_string_resource(2968).c_str());

		return false;
	}

	bool xbox_format = false;

	if (group->force_format == _bitmap_group_force_format_g8b8)
	{
		xbox_format = true;
	}
	else if (group->force_format == _bitmap_group_force_format_ay8)
	{
		xbox_format = true;
	}

	for (short bitmap_index = 0; bitmap_index < group->bitmaps.count; bitmap_index++)
	{
		bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 7190, group)->bitmaps, bitmap_index, bitmap_data);

		if (TEST_FLAG(bitmap->flags, _bitmap_swizzled_bit))
		{
			error(_error_silent, c_string_resource(2969).c_str(), c_string_converter(name).get_wide());
		}

		switch (bitmap->format)
		{
			case _bitmap_format_ay8:
				xbox_format = true;
				break;
			case _bitmap_format_g8b8:
				xbox_format = true;
				break;
			case _bitmap_format_p8:
				xbox_format = true;
				break;
			case _bitmap_format_p8_bump:
				xbox_format = true;
				break;
		}
	}

	if (xbox_format)
	{
		if (group->import_width == 0 && group->import_height == 0)
		{
			error(_error_silent, c_string_resource(2970).c_str(), c_string_converter(name).get_wide());

			return false;
		}

		wprintf(c_string_resource(2971).c_str(), c_string_converter(name).get_wide());
		fprintf(file, "%s\n", name);
		fflush(file);

		// the bitmaps are made anew from the picture that they were imported from
		bitmap_data *plate = bitmap_2d_new(group->import_width, group->import_height, 0, _bitmap_format_a8r8g8b8, 0);
		void *compressed_plate = tag_data_get_pointer(&group->import_bitmap, 0, group->import_bitmap.size);
		unsigned long plate_size = data_decompressed_size(compressed_plate, group->import_bitmap.size);
		unsigned long decompressed_size;

		if (plate_size != bitmap_get_pixel_data_size(plate))
		{
			error(_error_silent, c_string_resource(2972).c_str(), c_string_converter(name).get_wide());
		}

		data_decompress(compressed_plate, group->import_bitmap.size, plate->base_address, &decompressed_size, plate_size);

		// the old one stays until its names are copied
		tag_rename(tag_index, "");

		long new_tag_index;
		bitmap_group *new_group;
		char tag_name_char[260];

		if (!WideCharToMultiByte(CP_UTF8, 0, name, NONE, tag_name_char, sizeof(tag_name_char), NULL, NULL))
		{
			match_assert(THIS_FILE, 7257, false);
		}

		new_tag_index = tag_load(BITMAP_GROUP_TAG, tag_name_char, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));
		new_group = bitmap_group_get(new_tag_index);
		tag_block_resize(&new_group->sequences, 0);
		tag_block_resize(&new_group->bitmaps, 0);

		if (tool_can_save_tag(new_tag_index, true))
		{
			if (bitmaps_extract_from_plate(plate, new_group, NULL))
			{
				if (new_group->bitmaps.count > 0)
				{
					copy_sequence_names(new_tag_index, tag_index);
				}

				tag_save(new_tag_index);
			}
			else
			{
				error(_error_silent, c_string_resource(2973).c_str(), c_string_converter(name).get_wide());
			}

			tag_unload(new_tag_index);
		}
		else
		{
			error(_error_silent, c_string_resource(2974).c_str(), c_string_converter(name).get_wide());
		}

		tag_unload(tag_index);
		bitmap_delete(plate);
	}

	return false;
}

/* finds out which palette each bitmap of a lightmap is used with */
static bool lightmap_get_bitmap_palettes(tag_block const *render_infos, long *palette_indices, long bitmap_count)
{
	bool success = true;

	for (long render_info_index = 0; success && render_info_index < render_infos->count; render_info_index++)
	{
		lightmap_geometry_render_info *render_info = TAG_BLOCK_GET_ELEMENT(render_infos, render_info_index, lightmap_geometry_render_info);

		if (render_info->bitmap_index == NONE)
		{
			continue;
		}

		if (render_info->palette_index == NONE)
		{
			error(_error_silent, c_string_resource(2975).c_str());
			success = false;
		}

		if (success && render_info->bitmap_index >= bitmap_count)
		{
			error(_error_silent, c_string_resource(2976).c_str());
			success = false;
		}
		else
		{
			palette_indices[render_info->bitmap_index] = render_info->palette_index;
		}
	}

	return success;
}

static bool lightmap_bitmap_unpalettize(bitmap_group *lightmap_bitmap_group, bitmap_group *new_bitmap_group, long bitmap_index, unsigned long const *palette)
{
	bool success = true;
	bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 7342, lightmap_bitmap_group)->bitmaps, bitmap_index, bitmap_data);

	SET_FLAG(bitmap->flags, _bitmap_swizzled_bit, false);

	if (success)
	{
		if (bitmap->format != _bitmap_format_p8)
		{
			long new_bitmap_index = bitmap_group_add_bitmap(new_bitmap_group, bitmap->width, bitmap->height, bitmap->depth, _bitmap_type_2d, bitmap->format, 1);

			if (new_bitmap_index == NONE)
			{
				error(_error_silent, c_string_resource(2977).c_str());
				success = false;
			}

			match_assert(THIS_FILE, 7366, bitmap_index == new_bitmap_index);

			if (success)
			{
				bitmap_data *new_bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 7370, new_bitmap_group)->bitmaps, new_bitmap_index, bitmap_data);
				long pixel_size = bitmap_get_pixel_data_size(bitmap);

				match_assert(THIS_FILE, 7373, pixel_size == bitmap_get_pixel_data_size(new_bitmap));

				csmemcpy(new_bitmap->base_address, bitmap->base_address, pixel_size);
			}
		}
		else
		{
			long new_bitmap_index = bitmap_group_add_bitmap(new_bitmap_group, bitmap->width, bitmap->height, bitmap->depth, _bitmap_type_2d, _bitmap_format_a8r8g8b8, 1);

			if (new_bitmap_index == NONE)
			{
				error(_error_silent, c_string_resource(2977).c_str());
				success = false;
			}

			match_assert(THIS_FILE, 7395, bitmap_index == new_bitmap_index);

			if (success)
			{
				bitmap_data *new_bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 7399, new_bitmap_group)->bitmaps, new_bitmap_index, bitmap_data);
				long width = bitmap->width;
				long height = bitmap->height;

				for (long y = 0; y < height; y++)
				{
					for (long x = 0; x < width; x++)
					{
						byte color_index = *(byte *)bitmap_2d_address(bitmap, (short)x, (short)y, 0);
						unsigned long color = palette[color_index];

						// the palette has red and blue the other way round
						unsigned long red = color & 0xFF;
						unsigned long green = (color >> 8) & 0xFF;
						unsigned long blue = (color >> 16) & 0xFF;
						unsigned long alpha = (color >> 24) & 0xFF;
						unsigned long pixel = PIXEL32_FROM_ARGB(alpha, red, green, blue);

						*(unsigned long *)bitmap_2d_address(new_bitmap, (short)x, (short)y, 0) = pixel;
					}
				}
			}
		}
	}

	return success;
}

static bool unpalettize_lightmap(wchar_t const *name, long tag_index, long old_tag_index)
{
	bool success = true;
	structure_lightmap *lightmap = (structure_lightmap *)tag_get(STRUCTURE_LIGHTMAP_TAG, tag_index);
	long group_index;
	long index;

	for (group_index = 0; success && group_index < lightmap->groups.count; group_index++)
	{
		structure_lightmap_group *group = TAG_BLOCK_GET_ELEMENT(&lightmap->groups, group_index, structure_lightmap_group);
		bool has_bitmap_group = resolve_tag_reference(&group->bitmap_group) && group->bitmap_group.index != NONE;

		if (has_bitmap_group)
		{
			bitmap_group *lightmap_bitmap_group = bitmap_group_get(group->bitmap_group.index);
			long *palette_indices = new long[lightmap_bitmap_group->bitmaps.count]; // not freed

			for (index = 0; index < lightmap_bitmap_group->bitmaps.count; index++)
			{
				palette_indices[index] = NONE;
			}

			if (!lightmap_get_bitmap_palettes(&group->cluster_render_infos, palette_indices, lightmap_bitmap_group->bitmaps.count) ||
				!lightmap_get_bitmap_palettes(&group->instance_render_infos, palette_indices, lightmap_bitmap_group->bitmaps.count))
			{
				success = false;
			}

			if (success)
			{
				long old_bitmap_group_index = group->bitmap_group.index;

				tag_rename(old_bitmap_group_index, "");

				long new_bitmap_group_index = tag_load(BITMAP_GROUP_TAG, group->bitmap_group.name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));
				bitmap_group *new_bitmap_group = bitmap_group_get(new_bitmap_group_index);

				tag_block_resize(&new_bitmap_group->bitmaps, 0);

				for (long bitmap_index = 0; success && bitmap_index < lightmap_bitmap_group->bitmaps.count; bitmap_index++)
				{
					unsigned long const *palette = (unsigned long const *)tag_block_get_element(&group->section_palettes, palette_indices[bitmap_index]);

					success = lightmap_bitmap_unpalettize(lightmap_bitmap_group, new_bitmap_group, bitmap_index, palette);
				}

				if (success)
				{
					tag_save(new_bitmap_group_index);
				}

				tag_unload(old_bitmap_group_index);
			}
		}
		else
		{
			success = false;
			error(_error_silent, c_string_resource(2978).c_str(), c_string_converter(name).get_wide());
		}
	}

	return false;
}

static bool fix_dx9_vertex_shader_references(wchar_t const *name, long tag_index, long old_tag_index)
{
	bool result = false;
	wchar_t const *shader_pass_name = name; // never read

	if (tag_index != NONE)
	{
		s_shader_pass_definition *shader_pass = (s_shader_pass_definition *)tag_get('spas', tag_index);

		for (long implementation_index = 0; implementation_index < shader_pass->implementations.count; implementation_index++)
		{
			s_shader_pass_implementation *implementation = TAG_BLOCK_GET_ELEMENT(&shader_pass->implementations, implementation_index, s_shader_pass_implementation);
			char shader_name[1024];
			char *directory;

			if (!*implementation->vertex_shader.name)
			{
				continue;
			}

			match_assert(THIS_FILE, 7526, strlen(implementation->vertex_shader.name) < sizeof(shader_name));
			csnzprintf(shader_name, sizeof(shader_name), "%s", implementation->vertex_shader.name);
			wprintf(c_string_resource(2979).c_str(), c_string_converter(shader_name).get_wide());

			while ((directory = strstr(shader_name, "xbox")) != NULL)
			{
				csmemcpy(directory, "dx9", 3);
				directory += 3;
				csmemmove(directory, directory + 1, strlen(directory));
			}

			tag_reference_set(&implementation->vertex_shader, 'vrtx', shader_name);
		}

		tag_save(tag_index);
		result = true;
	}

	return result;
}

void fix_tags(char **arguments)
{
	tag_fix_definition const *fix = NULL;
	long fix_index;

	for (fix_index = 0; fix_index < NUMBER_OF_TAG_FIXES; fix_index++)
	{
		if (!csstricmp(arguments[0], tag_fixes[fix_index].name))
		{
			fix = &tag_fixes[fix_index];
			break;
		}
	}

	if (!fix)
	{
		wprintf(c_string_resource(2874).c_str());
		for (fix_index = 0; fix_index < NUMBER_OF_TAG_FIXES; fix_index++)
		{
			// an original bug: the text is wide, the description is not
			wprintf(c_string_resource(2875).c_str(), c_string_converter(tag_fixes[fix_index].name).get_wide(), tag_fixes[fix_index].description);
		}
	}

	if (fix)
	{
		tag_groups_temporary_register(NUMBEROF(temporary_groups) - 1, temporary_groups);

		void *index = tag_file_index_build(NULL, NULL, NULL, false);

		if (index)
		{
			tag_file_index_iterator iterator;
			tag_file_index_file file;

			tag_file_index_iterator_new(&iterator, index, fix->group_tag, NULL, false);
			while (tag_file_index_iterator_next(&iterator, &file))
			{
				long tag_index = NONE;
				long old_tag_index = NONE;
				bool success = true;
				bool fixed = false;

				switch (fix->mode)
				{
					case _tag_fix_create:
						tag_index = tag_new(fix->other_group_tag, file.name);
						success = tag_index != NONE;
						break;

					case _tag_fix_load:
						tag_index = tag_load(file.group_tag, file.name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit) | FLAG(_tag_load_accept_corrupt_data_bit));
						success = tag_index != NONE;
						break;

					case _tag_fix_convert:
						success = fix_tag_convert_old_version(fix->group_tag, fix->other_group_tag, file.name, &old_tag_index, &tag_index);
						break;

					case _tag_fix_load_both:
						success = fix_tag_load_both(fix->group_tag, fix->other_group_tag, file.name, &old_tag_index, &tag_index);
						break;
				}

				wchar_t name_wide[260];

				if (!MultiByteToWideChar(CP_UTF8, 0, file.name, NONE, name_wide, NUMBEROF(name_wide)))
				{
					match_assert(THIS_FILE, 1276, false);
				}

				if (!success)
				{
					error(_error_silent, c_string_resource(2877).c_str(), c_string_converter(file.name).get_wide());
				}
				else if (fix->read_only_mode == _tag_fix_must_be_writable && tag_index != NONE && tag_read_only(tag_index))
				{
					error(_error_silent, c_string_resource(2878).c_str(), c_string_converter(file.name).get_wide());
				}
				else if (fix->proc(name_wide, tag_index, old_tag_index))
				{
					error(_error_silent, c_string_resource(2879).c_str(), c_string_converter(file.name).get_wide());
					fixed = true;
				}
				else
				{
					error(_error_silent, c_string_resource(2880).c_str(), c_string_converter(file.name).get_wide());
				}

				if (old_tag_index != NONE)
				{
					tag_unload(old_tag_index);
				}

				if (tag_index != NONE && fixed)
				{
					if (fix->read_only_mode == _tag_fix_sets_writable && tag_read_only(tag_index))
					{
						if (!tag_file_set_writeable(file.group_tag, file.name, true))
						{
							error(_error_silent, c_string_resource(2881).c_str(), c_string_converter(file.name).get_wide());
							fixed = false;
						}
					}
					else if (fix->read_only_mode == _tag_fix_checks_out)
					{
						s_file_reference reference;

						// 2004 checked the file out of the source control here
						if (tag_file_get_file_reference(&reference, file.group_tag, file.name))
						{
							char path[k_maximum_filename_length];

							file_reference_get_fullpath(&reference, path);
						}
						else
						{
							error(_error_silent, c_string_resource(2883).c_str(), c_string_converter(file.name).get_wide());
							fixed = false;
						}
					}

					if (fixed)
					{
						tag_save(tag_index);
					}
				}

				tag_groups_unload_all();
			}

			tag_file_index_free(index);
		}
		else
		{
			error(_error_silent, c_string_resource(2861).c_str());
		}

		tag_groups_temporary_register(0, NULL);
	}
}
