/* ---------- headers */

#include "cseries/cseries.h"
#include "tool/fix_tag_group.h"
#include "animations/animation_graph_definitions.h"
#include "bitmaps/bitmap_group.h"
#include "cseries/cseries_errors.h"
#include "effects/effect_definitions.h"
#include "geometry/geometry_definitions_new.h"
#include "math/periodic_functions.h"
#include "math/real_math.h"
#include "memory/byte_swapping.h"
#include "models/model_definitions.h"
#include "models/render_model_definitions.h"
#include "objects/damage_resistances.h"
#include "objects/light_definitions.h"
#include "objects/object_definitions.h"
#include "shaders/old_shader_definitions.h"
#include "shaders/shader_definitions.h"
#include "shaders/shaders.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/files.h"
#include "tag_files/single_tag_file.h"
#include "tag_files/tag_file_index.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/vehicle_definitions.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "fix_tag_group.cpp"

enum
{
	OLD_LIGHT_DEFINITION_TAG = 'lxxx',
	OLD_LIGHT_DEFINITION_VERSION = 3,
	OLD_MODEL_DEFINITION_TAG = 'blah',
	OLD_MODEL_DEFINITION_VERSION = 0xf00
};

/* what happens to a tag before it is fixed */
enum tag_fix_mode
{
	_tag_fix_none = 0,
	_tag_fix_load,
	_tag_fix_create,
	_tag_fix_convert
};

enum
{
	NUMBER_OF_TAG_FIXES = 17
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

/* the numbers that are printed */
enum
{
	NUMBER_OF_LIGHT_FALLOFF_FUNCTIONS = 4
};

/* ---------- macros */

#define SHADER_GET_STENCILSHADOW(shader) (&((shader_stencilshadow *)shader_get_and_verify_type(shader, _shader_type_stencilshadow))->stencilshadow)
#define SHADER_GET_ENVIRONMENT(shader) (&((shader_environment *)shader_get_and_verify_type(shader, _shader_type_environment))->environment)
#define SHADER_GET_MODEL(shader) (&((shader_model *)shader_get_and_verify_type(shader, _shader_type_model))->model)

/* ---------- types */

typedef bool (*tag_fix_proc)(char const *name, long tag_index, long old_tag_index);

struct tag_fix_definition
{
	char const *name;
	char const *description;
	unsigned long group_tag;
	unsigned long other_group_tag;
	tag_fix_mode mode;
	bool must_be_writable;
	tag_fix_proc proc;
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

/* damage_resistance.materials: the damage_material of Halo 1, which has a type */
struct old_damage_resistance_material
{
	char name[32];
	unsigned long flags;
	short type;
	word pad;
	real shield_leak_fraction;
	real shield_damage_multiplier;
	real shield_unused[3];
	real body_damage_multiplier;
	long body_unused[2];
};

/* ---------- prototypes */

static bool fix_blank_model(char const *name, long tag_index, long old_tag_index);
static bool fix_build_model_from_object(char const *name, long tag_index, long old_tag_index);
static bool find_blank_model(char const *name, long tag_index, long old_tag_index);
static bool fix_collision_model_node_bsps(char const *name, long tag_index, long old_tag_index);
static bool fix_rename_collision_models(char const *name, long tag_index, long old_tag_index);
static bool fix_find_old_object_references(char const *name, long tag_index, long old_tag_index);
static bool fix_create_model_materials(char const *name, long tag_index, long old_tag_index);
static bool fix_old_model_shader(char const *name, long tag_index, long old_tag_index);
static bool fix_convert_light(char const *name, long tag_index, long old_tag_index);
static bool fix_effect_null_references(char const *name, long tag_index, long old_tag_index);
static bool fix_check_light(char const *name, long tag_index, long old_tag_index);
static bool fix_create_new_shaders(char const *name, long tag_index, long old_tag_index);
static bool find_object_region_functions(char const *name, long tag_index, long old_tag_index);
static bool fix_model_shaders(char const *name, long tag_index, long old_tag_index);
static bool fix_structure_shaders(char const *name, long tag_index, long old_tag_index);
static bool check_vehicles(char const *name, long tag_index, long old_tag_index);

/* ---------- globals */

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

static tag_group const *temporary_groups[] =
{
	NULL
};

static tag_fix_definition const tag_fixes[NUMBER_OF_TAG_FIXES] =
{
	{ "blank-animation2-graphs", "creates a blank animation2_graph for every old animation_graph with blank ones", MODEL_ANIMATION_GRAPH_TAG, ANIMATION2_GRAPH_DEFINITION_TAG, _tag_fix_create, false, fix_blank_model },
	{ "blank-render-models", "replaces all render_model tags with blank ones", OLD_MODEL_DEFINITION_TAG, RENDER_MODEL_DEFINITION_TAG, _tag_fix_create, false, fix_blank_model },
	{ "build-models", "builds model tags from objects", OBJECT_DEFINITION_TAG, NONE, _tag_fix_load, true, fix_build_model_from_object },
	{ "find-blank-models", "finds blank model tags", MODEL_DEFINITION_TAG, NONE, _tag_fix_load, false, find_blank_model },
	{ "fix-collision-node-bsps", "fixes old collision models with bsps in their nodes", COLLISION_MODEL_DEFINITION_TAG, NONE, _tag_fix_load, true, fix_collision_model_node_bsps },
	{ "rename-collision-models", "renames old *.model_collision_geometry to *.collision_model", COLLISION_MODEL_DEFINITION_TAG, NONE, _tag_fix_load, true, fix_rename_collision_models },
	{ "find-old-objects", "finds objects with old tag references", OBJECT_DEFINITION_TAG, NONE, _tag_fix_load, false, fix_find_old_object_references },
	{ "create-model-materials", "creates materials for old models", MODEL_DEFINITION_TAG, NONE, _tag_fix_load, true, fix_create_model_materials },
	{ "old-model-shaders", "builds shader_stencilshadow tags from shader_model tags", SHADER_MODEL_DEFINITION_TAG, NONE, _tag_fix_load, false, fix_old_model_shader },
	{ "convert-lights", "convert all old (pre-merge) lights into new lights", LIGHT_DEFINITION_TAG, OLD_LIGHT_DEFINITION_TAG, _tag_fix_convert, false, fix_convert_light },
	{ "fix-effects", "remove all effect parts with null tag references", EFFECT_DEFINITION_TAG, NONE, _tag_fix_load, true, fix_effect_null_references },
	{ "check-lights", "checks all light definitions", LIGHT_DEFINITION_TAG, NONE, _tag_fix_load, false, fix_check_light },
	{ "create-new-shaders", "from the ashes of the old arise the new [shaders]", OLD_SHADER_DEFINITION_TAG, NONE, _tag_fix_load, false, fix_create_new_shaders },
	{ "find-region-functions", "finds any objects with functions referring to region damage", OBJECT_DEFINITION_TAG, NONE, _tag_fix_load, false, find_object_region_functions },
	{ "model-shaders", "fixes render_model materials so they reference new shaders", RENDER_MODEL_DEFINITION_TAG, NONE, _tag_fix_load, true, fix_model_shaders },
	{ "structure-shaders", "fixes structure materials so they reference new shaders", STRUCTURE_BSP_TAG, NONE, _tag_fix_load, true, fix_structure_shaders },
	{ "check-vehicles", "reports human plane vehicles", VEHICLE_DEFINITION_TAG, NONE, _tag_fix_load, false, check_vehicles }
};

static long light_specular_contrast_counts[NUMBER_OF_LIGHT_FALLOFF_FUNCTIONS];
static long light_diffuse_contrast_counts[NUMBER_OF_LIGHT_FALLOFF_FUNCTIONS];
static long light_falloff_geometry_counts[NUMBER_OF_LIGHT_FALLOFF_GEOMETRIES];
static long light_falloff_function_counts[NUMBER_OF_LIGHT_FALLOFF_FUNCTIONS];

/* ---------- code */

static bool fix_tag_convert_old_version(long group_tag, long temporary_group_tag, char const *name, long *old_tag_index, long *new_tag_index)
{
	tag_group *group = tag_group_get(group_tag);
	tag_group *temporary_group = tag_group_get(temporary_group_tag);
	bool result = false;
	bool converted = false;
	bool renamed = false;
	bool file_is_open;
	unsigned long dwErrorCode = 0;
	file_reference reference;
	char filename[k_maximum_filename_length];

	match_assert(THIS_FILE, 652, old_tag_index);
	match_assert(THIS_FILE, 653, new_tag_index);
	match_assert(THIS_FILE, 654, group);
	match_assert(THIS_FILE, 655, temporary_group);

	_snprintf(filename, sizeof(filename), "%s.%s", name, group->name);
	file_reference_create(&reference, _file_reference_application_relative);
	file_reference_add_directory(&reference, tag_files_get_root_directory_path());
	file_reference_set_name(&reference, filename);

	file_is_open = file_open(&reference, FLAG(_permission_read_bit) | FLAG(_file_open_silent_bit), &dwErrorCode);
	if (file_is_open)
	{
		tag_header header;

		if (file_read_from_position(&reference, 0, sizeof(header), true, &header))
		{
			byte_swap_data(&tag_header_bs_definition, &header, 1);
			if (header.signature == TAG_HEADER_SIGNATURE_OLD)
			{
				if (header.group_tag == group_tag)
				{
					if (header.version == temporary_group->version)
					{
						if (!file_read_only(&reference))
						{
							unsigned long local_dwErrorCode = 0;

							file_close(&reference);
							if (file_open(&reference, FLAG(_permission_read_bit) | FLAG(_permission_write_bit) | FLAG(_file_open_silent_bit), &local_dwErrorCode))
							{
								header.group_tag = temporary_group_tag;
								byte_swap_data(&tag_header_bs_definition, &header, 1);
								if (file_write_to_position(&reference, 0, sizeof(header), &header))
								{
									converted = true;
								}
							}
							else
							{
								error(_error_silent, "### ERROR cannot open tag file '%s' to write to it", name);
								file_is_open = false;
							}
						}
						else
						{
							error(_error_silent, "### tag file '%s' is read-only (maybe you need to check it out)", name);
						}
					}
					else if (header.version != group->version)
					{
						error(_error_silent, "### ERROR tag file '%s' has an old version and cannot be converted", name);
					}
				}
				else
				{
					error(_error_silent, "### ERROR tag file '%s' is not an old light definition", name);
				}
			}
			else
			{
				error(_error_silent, "### ERROR tag file '%s' appears not to be a tag file", name);
			}
		}
		else
		{
			error(_error_silent, "### ERROR cannot read from tag file '%s'", name);
		}
	}
	else
	{
		error(_error_silent, "### ERROR cannot open tag file '%s' to read it", name);
	}

	if (file_is_open)
	{
		file_close(&reference);
	}

	if (converted)
	{
		_snprintf(filename, sizeof(filename), "%s.%s", tag_name_strip_path(name), temporary_group->name);
		if (file_rename(&reference, filename))
		{
			renamed = true;

			*old_tag_index = tag_load(temporary_group_tag, name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit) | FLAG(_tag_load_accept_corrupt_data_bit));
			if (*old_tag_index == NONE)
			{
				char original_filename[k_maximum_filename_length];

				error(_error_silent, "### ERROR tag file '%s' could not be loaded for conversion", name);
				_snprintf(original_filename, sizeof(original_filename), "%s.%s", tag_name_strip_path(name), group->name);
				if (!file_rename(&reference, original_filename))
				{
					error(_error_silent, "### ERROR tag file '%s' got renamed but not fixed, then not renamed back again, aieee!!!", name);
				}
			}
		}
		else
		{
			error(_error_silent, "### ERROR cannot rename tag file '%s'", name);
		}
	}

	if (*old_tag_index != NONE)
	{
		*new_tag_index = tag_new(group_tag, name);
		if (*new_tag_index != NONE)
		{
			result = true;

			if (renamed)
			{
				file_delete(&reference);
			}
		}
		else
		{
			error(_error_silent, "### ERROR cannot create tag file '%s'", name);
		}
	}

	return result;
}

static bool fix_blank_model(char const *name, long tag_index, long old_tag_index)
{
	return true;
}

static bool fix_build_model_from_object(char const *name, long tag_index, long old_tag_index)
{
	return false;
}

static bool find_blank_model(char const *name, long tag_index, long old_tag_index)
{
	s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, tag_index);
	bool has_render_model = resolve_tag_reference(&model->render_model) && model->render_model.index != NONE;
	bool has_collision_model = resolve_tag_reference(&model->collision_model) && model->collision_model.index != NONE;

	if (!has_render_model && !has_collision_model)
	{
		error(_error_silent, "### WARNING found blank model '%s'", name);
	}
	else if (!has_render_model)
	{
		error(_error_silent, "### WARNING collision-only model '%s'", name);
	}
	else if (!has_collision_model)
	{
		error(_error_silent, "### WARNING render-only model '%s'", name);
	}

	return true;
}

static bool fix_collision_model_node_bsps(char const *name, long tag_index, long old_tag_index)
{
	return true;
}

static bool fix_rename_collision_models(char const *name, long tag_index, long old_tag_index)
{
	return false;
}

static bool fix_find_old_object_references(char const *name, long tag_index, long old_tag_index)
{
	tag_get(OBJECT_DEFINITION_TAG, tag_index);

	return false;
}

static bool fix_create_model_materials(char const *name, long tag_index, long old_tag_index)
{
	s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, tag_index);
	bool fixed = false;

	if (model->old_damage_info.count > 0)
	{
		damage_resistance *resistance = TAG_BLOCK_GET_ELEMENT(&model->old_damage_info, 0, damage_resistance);

		if (resistance->materials.count > 0 && !model->materials.count)
		{
			if (tag_block_resize(&model->materials, resistance->materials.count))
			{
				long material_index;

				for (material_index = 0; material_index < resistance->materials.count; material_index++)
				{
					s_model_material *material = TAG_BLOCK_GET_ELEMENT(&model->materials, material_index, s_model_material);
					old_damage_resistance_material *old_material = TAG_BLOCK_GET_ELEMENT(&resistance->materials, material_index, old_damage_resistance_material);

					material->name = string_id_new(old_material->name);
					material->old_material_type = old_material->type;
				}

				fixed = true;
			}
			else
			{
				error(_error_silent, "### ERROR unable to resize model '%s' material block to %d", name, resistance->materials.count);
			}
		}

		error(_error_silent, "model '%s' has a damage resistance (%d materials) and %d model materials", name, resistance->materials.count, model->materials.count);
	}

	return fixed;
}

static bool fix_old_model_shader(char const *name, long tag_index, long old_tag_index)
{
	_shader_model *model = SHADER_GET_MODEL((shader *)tag_get(OLD_SHADER_DEFINITION_TAG, tag_index));
	char new_name[512];
	long new_tag_index;
	_shader_stencilshadow *stencilshadow;

	_snprintf(new_name, sizeof(new_name), "%s", name);
	new_tag_index = tag_new(SHADER_STENCILSHADOW_DEFINITION_TAG, new_name);
	stencilshadow = SHADER_GET_STENCILSHADOW((shader *)tag_get(OLD_SHADER_DEFINITION_TAG, new_tag_index));

	tag_reference_set(&stencilshadow->base_map, BITMAP_GROUP_TAG, model->base_map.name);
	tag_reference_set(&stencilshadow->detail_map, BITMAP_GROUP_TAG, model->detail_map.name);
	tag_reference_set(&stencilshadow->environment_map, BITMAP_GROUP_TAG, model->reflection_map.name);

	stencilshadow->bump_map_scale.i = 1.0f;
	stencilshadow->bump_map_scale.j = 1.0f;

	if (model->reflection_map.index != NONE)
	{
		if (model->reflection_view_perpendicular_color.alpha == 0.0f &&
			model->reflection_view_perpendicular_color.red == 0.0f &&
			model->reflection_view_perpendicular_color.green == 0.0f &&
			model->reflection_view_perpendicular_color.blue == 0.0f &&
			model->reflection_view_parallel_color.alpha == 0.0f &&
			model->reflection_view_parallel_color.red == 0.0f &&
			model->reflection_view_parallel_color.green == 0.0f &&
			model->reflection_view_parallel_color.blue == 0.0f)
		{
			stencilshadow->environment_map_view_perpendicular_color = global_real_argb_white->rgb;
			stencilshadow->environment_map_view_parallel_color = global_real_argb_white->rgb;
			stencilshadow->environment_map_view_perpendicular_brightness = 1.0f;
			stencilshadow->environment_map_view_parallel_brightness = 1.0f;
		}
		else
		{
			stencilshadow->environment_map_view_perpendicular_color = model->reflection_view_perpendicular_color.rgb;
			stencilshadow->environment_map_view_parallel_color = model->reflection_view_parallel_color.rgb;
			stencilshadow->environment_map_view_perpendicular_brightness = model->reflection_view_perpendicular_color.alpha;
			stencilshadow->environment_map_view_parallel_brightness = model->reflection_view_parallel_color.alpha;
		}

		stencilshadow->specular_view_perpendicular_color = stencilshadow->environment_map_view_perpendicular_color;
		stencilshadow->specular_view_parallel_color = stencilshadow->environment_map_view_parallel_color;
		stencilshadow->specular_view_perpendicular_brightness = stencilshadow->environment_map_view_perpendicular_brightness;
		stencilshadow->specular_view_parallel_brightness = stencilshadow->environment_map_view_parallel_brightness;
	}

	if (model->detail_map_scale != 0.0f)
	{
		stencilshadow->detail_map_scale.i = model->detail_map_scale;
		if (model->detail_map_v_scale != 0.0f)
		{
			stencilshadow->detail_map_scale.j = model->detail_map_v_scale;
		}
		else
		{
			stencilshadow->detail_map_scale.j = model->detail_map_scale;
		}
	}
	else
	{
		stencilshadow->detail_map_scale.i = 1.0f;
		stencilshadow->detail_map_scale.j = 1.0f;
	}

	tag_save(new_tag_index);

	return true;
}

static bool fix_convert_light(char const *name, long tag_index, long old_tag_index)
{
	old_light_definition *old_light = (old_light_definition *)tag_get(OLD_LIGHT_DEFINITION_TAG, old_tag_index);
	light_definition *light = light_definition_get(tag_index);

	SET_FLAG(light->flags, _light_no_illumination_bit, !TEST_FLAG(old_light->flags, _old_light_dynamic_bit));
	SET_FLAG(light->flags, _light_no_specular_bit, TEST_FLAG(old_light->flags, _old_light_no_specular_bit));
	SET_FLAG(light->flags, _light_ignore_parent_object_bit, TEST_FLAG(old_light->flags, _old_light_dont_light_own_object_bit));
	SET_FLAG(light->flags, _light_render_first_person_only_bit, TEST_FLAG(old_light->flags, _old_light_supersize_in_first_person_bit));
	SET_FLAG(light->flags, _light_is_first_person_flashlight_bit, TEST_FLAG(old_light->flags, _old_light_first_person_flashlight_bit));
	SET_FLAG(light->flags, _light_dont_fade_active_camouflage_bit, TEST_FLAG(old_light->flags, _old_light_dont_fade_active_camouflage_bit));

	light->geometry.geometry_type = _light_type_spherical;
	light->geometry.size_modifier_lower_bound = old_light->geometry.radius_modifier_lower_bound;
	light->geometry.size_modifier_upper_bound = old_light->geometry.radius_modifier_upper_bound;
	light->geometry.spherical.diffuse_radius = old_light->geometry.radius;
	light->geometry.spherical.specular_radius = old_light->geometry.radius;

	light->color.interpolation_flags = old_light->color.interpolation_flags;
	light->color.diffuse_lower_bound = old_light->color.lower_bound.rgb;
	light->color.diffuse_upper_bound = old_light->color.upper_bound.rgb;
	light->color.specular_lower_bound = old_light->color.lower_bound.rgb;
	light->color.specular_upper_bound = old_light->color.upper_bound.rgb;
	light->color.brightness_lower_bound = 1.0f;
	light->color.brightness_upper_bound = 1.0f;

	tag_reference_set(&light->gel.map, old_light->gel.map.group_tag, old_light->gel.map.name);
	light->gel.specular_mask = 0;
	tag_reference_set(&light->lens_flare, old_light->lens_flare.reference.group_tag, old_light->lens_flare.reference.name);

	light->effect.duration = old_light->effect.duration;
	light->effect.falloff_function = old_light->effect.falloff_function;

	return true;
}

static bool fix_effect_null_references(char const *name, long tag_index, long old_tag_index)
{
	effect_definition *effect = (effect_definition *)tag_get(EFFECT_DEFINITION_TAG, tag_index);
	long event_count = effect->events.count;
	long event_index;

	for (event_index = 0; event_index < event_count; event_index++)
	{
		effect_event_definition *event = TAG_BLOCK_GET_ELEMENT(&effect->events, event_index, effect_event_definition);
		long part_index;

		for (part_index = event->parts.count - 1; part_index >= 0; part_index--)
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

static bool fix_check_light(char const *name, long tag_index, long old_tag_index)
{
	light_definition *light = light_definition_get(tag_index);

	light_falloff_function_counts[light->falloff.falloff_function]++;
	light_falloff_geometry_counts[light->falloff.falloff_geometry]++;
	light_diffuse_contrast_counts[light->falloff.diffuse_contrast]++;
	light_specular_contrast_counts[light->falloff.specular_contrast]++;

	printf("falloff functions: %d/%d/%d/%d\n", light_falloff_function_counts[0], light_falloff_function_counts[1], light_falloff_function_counts[2], light_falloff_function_counts[3]);
	printf("falloff geometries: %d/%d/%d\n", light_falloff_geometry_counts[0], light_falloff_geometry_counts[1], light_falloff_geometry_counts[2]);
	printf("diffuse contrast functions: %d/%d/%d/%d\n", light_diffuse_contrast_counts[0], light_diffuse_contrast_counts[1], light_diffuse_contrast_counts[2], light_diffuse_contrast_counts[3]);
	printf("specular contrast functions: %d/%d/%d/%d\n", light_specular_contrast_counts[0], light_specular_contrast_counts[1], light_specular_contrast_counts[2], light_specular_contrast_counts[3]);
	printf("\n");

	return true;
}

static void set_shader_bitmap(long shader_index, long template_index, char const *parameter_name, char const *bitmap_name)
{
	match_assert(THIS_FILE, 1451, parameter_name);
	match_assert(THIS_FILE, 1452, bitmap_name);

	if (*bitmap_name)
	{
		s_shader_definition *shader = (s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, shader_index);
		string_id name = string_id_new(parameter_name);
		long category_index = NONE;
		long parameter_index = shader_template_find_default_parameter_by_name(template_index, _shader_parameter_type_bitmap, name, &category_index);

		if (parameter_index != NONE)
		{
			s_shader_template_definition *shader_template = (s_shader_template_definition *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, template_index);
			s_shader_template_category *category = TAG_BLOCK_GET_ELEMENT(&shader_template->categories, category_index, s_shader_template_category);
			s_shader_template_parameter *template_parameter = TAG_BLOCK_GET_ELEMENT(&category->parameters, parameter_index, s_shader_template_parameter);

			if (strncmp(template_parameter->default_bitmap.name, bitmap_name, 31))
			{
				long new_parameter_index = tag_block_add_element(&shader->parameters);
				s_shader_parameter *parameter = TAG_BLOCK_GET_ELEMENT(&shader->parameters, new_parameter_index, s_shader_parameter);

				parameter->name = name;
				parameter->type = _shader_parameter_type_bitmap;
				tag_reference_set(&parameter->bitmap, BITMAP_GROUP_TAG, bitmap_name);
			}
		}
		else
		{
			error(_error_silent, "### WARNING shader '%s' didn't have parameter '%s'", tag_get_name(shader_index), parameter_name);
		}
	}
}

static void set_shader_value(long shader_index, long template_index, char const *parameter_name, real value)
{
	match_assert(THIS_FILE, 1498, parameter_name);

	s_shader_definition *shader = (s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, shader_index);
	string_id name = string_id_new(parameter_name);
	long category_index = NONE;
	long parameter_index = shader_template_find_default_parameter_by_name(template_index, _shader_parameter_type_value, name, &category_index);

	if (parameter_index != NONE)
	{
		s_shader_template_definition *shader_template = (s_shader_template_definition *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, template_index);
		s_shader_template_category *category = TAG_BLOCK_GET_ELEMENT(&shader_template->categories, category_index, s_shader_template_category);
		s_shader_template_parameter *template_parameter = TAG_BLOCK_GET_ELEMENT(&category->parameters, parameter_index, s_shader_template_parameter);

		if (template_parameter->default_value != value)
		{
			long new_parameter_index = tag_block_add_element(&shader->parameters);
			s_shader_parameter *parameter = TAG_BLOCK_GET_ELEMENT(&shader->parameters, new_parameter_index, s_shader_parameter);

			parameter->name = name;
			parameter->type = _shader_parameter_type_value;
			parameter->value = value;
		}
	}
	else
	{
		error(_error_silent, "### WARNING shader '%s' didn't have parameter '%s'", tag_get_name(shader_index), parameter_name);
	}
}

static void set_shader_color(long shader_index, long template_index, char const *parameter_name, real_rgb_color const *color)
{
	match_assert(THIS_FILE, 1544, parameter_name);
	match_assert(THIS_FILE, 1545, color);

	s_shader_definition *shader = (s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, shader_index);
	string_id name = string_id_new(parameter_name);
	long category_index = NONE;
	long parameter_index = shader_template_find_default_parameter_by_name(template_index, _shader_parameter_type_color, name, &category_index);

	if (parameter_index != NONE)
	{
		s_shader_template_definition *shader_template = (s_shader_template_definition *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, template_index);
		s_shader_template_category *category = TAG_BLOCK_GET_ELEMENT(&shader_template->categories, category_index, s_shader_template_category);
		s_shader_template_parameter *template_parameter = TAG_BLOCK_GET_ELEMENT(&category->parameters, parameter_index, s_shader_template_parameter);

		if (csmemcmp(&template_parameter->default_color, color, sizeof(template_parameter->default_color)))
		{
			long new_parameter_index = tag_block_add_element(&shader->parameters);
			s_shader_parameter *parameter = TAG_BLOCK_GET_ELEMENT(&shader->parameters, new_parameter_index, s_shader_parameter);

			parameter->name = name;
			parameter->type = _shader_parameter_type_color;
			parameter->color = *color;
		}
	}
	else
	{
		error(_error_silent, "### WARNING shader '%s' didn't have parameter '%s'", tag_get_name(shader_index), parameter_name);
	}
}

static bool fix_create_new_shaders(char const *name, long tag_index, long old_tag_index)
{
	shader *old_shader = (shader *)tag_get(OLD_SHADER_DEFINITION_TAG, tag_index);

	if (old_shader->base.type == _shader_type_stencilshadow)
	{
		long template_index;

		resolve_tag_reference(&SHADER_GET_STENCILSHADOW(old_shader)->new_shader_template);
		template_index = SHADER_GET_STENCILSHADOW(old_shader)->new_shader_template.index;
		if (template_index != NONE)
		{
			_shader_stencilshadow *stencilshadow = SHADER_GET_STENCILSHADOW(old_shader);
			long new_tag_index;
			s_shader_definition *new_shader;

			tag_get(SHADER_TEMPLATE_DEFINITION_TAG, template_index);
			new_tag_index = tag_new(SHADER_DEFINITION_TAG, name);
			new_shader = (s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, new_tag_index);
			tag_reference_set(&new_shader->shader_template, SHADER_TEMPLATE_DEFINITION_TAG, stencilshadow->new_shader_template.name);

			set_shader_bitmap(new_tag_index, template_index, "bump_map", stencilshadow->bump_map.name);
			set_shader_value(new_tag_index, template_index, "bump_scale_x", stencilshadow->bump_map_scale.i);
			set_shader_value(new_tag_index, template_index, "bump_scale_y", stencilshadow->bump_map_scale.j);
			set_shader_bitmap(new_tag_index, template_index, "base_map", stencilshadow->base_map.name);
			set_shader_bitmap(new_tag_index, template_index, "change_color_map", stencilshadow->change_color_map.name);
			set_shader_bitmap(new_tag_index, template_index, "detail_map", stencilshadow->detail_map.name);
			set_shader_value(new_tag_index, template_index, "detail_scale_x", stencilshadow->detail_map_scale.i);
			set_shader_value(new_tag_index, template_index, "detail_scale_y", stencilshadow->detail_map_scale.j);

			{
				real_rgb_color specular_color = stencilshadow->specular_view_perpendicular_color;
				real_rgb_color specular_glancing_color = stencilshadow->specular_view_parallel_color;
				specular_color.red *= stencilshadow->specular_view_perpendicular_brightness;
				specular_color.green *= stencilshadow->specular_view_perpendicular_brightness;
				specular_color.blue *= stencilshadow->specular_view_perpendicular_brightness;
				specular_glancing_color.red *= stencilshadow->specular_view_parallel_brightness;
				specular_glancing_color.green *= stencilshadow->specular_view_parallel_brightness;
				specular_glancing_color.blue *= stencilshadow->specular_view_parallel_brightness;
				set_shader_color(new_tag_index, template_index, "specular_color", &specular_color);
				set_shader_color(new_tag_index, template_index, "specular_glancing_color", &specular_glancing_color);
			}

			set_shader_bitmap(new_tag_index, template_index, "environment_map", stencilshadow->environment_map.name);
			set_shader_color(new_tag_index, template_index, "env_tint_color", &stencilshadow->environment_map_view_perpendicular_color);
			set_shader_color(new_tag_index, template_index, "env_glancing_tint_color", &stencilshadow->environment_map_view_parallel_color);
			set_shader_value(new_tag_index, template_index, "env_tint_brightness", stencilshadow->environment_map_view_perpendicular_brightness);
			set_shader_value(new_tag_index, template_index, "env_glancing_tint_brightness", stencilshadow->environment_map_view_parallel_brightness);
			set_shader_bitmap(new_tag_index, template_index, "self_illum_map", stencilshadow->self_illumination_map.name);
			set_shader_color(new_tag_index, template_index, "self_illum_color", &stencilshadow->self_illumination_color);

			tag_save(new_tag_index);
		}
	}
	else if (old_shader->base.type == _shader_type_environment)
	{
		long template_index;

		resolve_tag_reference(&SHADER_GET_ENVIRONMENT(old_shader)->new_shader_template);
		template_index = SHADER_GET_ENVIRONMENT(old_shader)->new_shader_template.index;
		if (template_index != NONE)
		{
			_shader_environment *environment = SHADER_GET_ENVIRONMENT(old_shader);
			long new_tag_index = tag_new(SHADER_DEFINITION_TAG, name);
			s_shader_definition *new_shader = (s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, new_tag_index);

			tag_reference_set(&new_shader->shader_template, SHADER_TEMPLATE_DEFINITION_TAG, environment->new_shader_template.name);

			if (environment->diffuse.bump_map_flags)
			{
				error(_error_silent, "### WARNING shader '%s' has bump map flags", tag_get_name(tag_index));
			}
			set_shader_bitmap(new_tag_index, template_index, "bump_map", environment->diffuse.bump_map.name);
			set_shader_value(new_tag_index, template_index, "bump_scale_x", environment->diffuse.bump_map_scale);
			set_shader_value(new_tag_index, template_index, "bump_scale_y", environment->diffuse.bump_map_scale);
			set_shader_bitmap(new_tag_index, template_index, "base_map", environment->diffuse.base_map.name);
			set_shader_bitmap(new_tag_index, template_index, "detail_map", environment->diffuse.primary_detail_map.name);
			set_shader_value(new_tag_index, template_index, "detail_scale_x", environment->diffuse.primary_detail_map_scale);
			set_shader_value(new_tag_index, template_index, "detail_scale_y", environment->diffuse.primary_detail_map_scale);
			if (*environment->diffuse.secondary_detail_map.name || *environment->diffuse.micro_detail_map.name)
			{
				error(_error_silent, "### WARNING shader '%s' has secondary and/or micro detail maps", tag_get_name(tag_index));
			}

			{
				real_rgb_color specular_color = environment->specular.view_perpendicular_color;
				real_rgb_color specular_glancing_color = environment->specular.view_parallel_color;
				specular_color.red *= environment->specular.brightness;
				specular_color.green *= environment->specular.brightness;
				specular_color.blue *= environment->specular.brightness;
				specular_glancing_color.red *= environment->specular.brightness;
				specular_glancing_color.green *= environment->specular.brightness;
				specular_glancing_color.blue *= environment->specular.brightness;
				set_shader_color(new_tag_index, template_index, "specular_color", &specular_color);
				set_shader_color(new_tag_index, template_index, "specular_glancing_color", &specular_glancing_color);
			}

			set_shader_bitmap(new_tag_index, template_index, "environment_map", environment->reflection.map.name);
			set_shader_color(new_tag_index, template_index, "env_tint_color", &environment->specular.view_perpendicular_color);
			set_shader_color(new_tag_index, template_index, "env_glancing_tint_color", &environment->specular.view_parallel_color);
			set_shader_value(new_tag_index, template_index, "env_tint_brightness", environment->reflection.view_perpendicular_brightness);
			set_shader_value(new_tag_index, template_index, "env_glancing_tint_brightness", environment->reflection.view_parallel_brightness);

			tag_save(new_tag_index);
		}
	}

	return true;
}

static bool find_object_region_functions(char const *name, long tag_index, long old_tag_index)
{
	object_definition *object = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, tag_index);
	long function_index;

	for (function_index = 0; function_index < NUMBER_OF_OUTGOING_OBJECT_FUNCTIONS; function_index++)
	{
		short function_mode = object->object.function_modes[function_index];

		if (function_mode >= _object_function_first_region_damage && function_mode <= _object_function_last_region_damage)
		{
			error(_error_silent, "object_definition %s function %d refers to region #%d", name, function_index, function_mode - _object_function_first_region_damage + 1);
		}
	}

	return false;
}

static bool fix_model_shaders(char const *name, long tag_index, long old_tag_index)
{
	render_model_definition *model = render_model_definition_get(tag_index);
	long material_index;

	for (material_index = 0; material_index < model->materials.count; material_index++)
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

static bool fix_structure_shaders(char const *name, long tag_index, long old_tag_index)
{
	structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, tag_index);
	long material_index;

	for (material_index = 0; material_index < structure->materials.count; material_index++)
	{
		geometry_material *material = TAG_BLOCK_GET_ELEMENT(&structure->materials, material_index, geometry_material);

		if (!*material->shader.name && *material->old_shader.name && tag_exists(SHADER_DEFINITION_TAG, material->old_shader.name))
		{
			tag_reference_set(&material->shader, SHADER_DEFINITION_TAG, material->old_shader.name);
			tag_reference_set(&material->old_shader, NONE, "");
		}
	}

	return tag_save(tag_index);
}

static bool check_vehicles(char const *name, long tag_index, long old_tag_index)
{
	vehicle_definition *vehicle = vehicle_definition_get(tag_index);

	if (vehicle->vehicle.type == _vehicle_type_human_plane)
	{
		printf("### %s %f\n", name, vehicle->vehicle.speed.maximum_forward_speed);
	}

	return false;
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
		printf("usage: tool fix-tags <action> where action is one of:\n");
		for (fix_index = 0; fix_index < NUMBER_OF_TAG_FIXES; fix_index++)
		{
			printf("  %-24s%s\n", tag_fixes[fix_index].name, tag_fixes[fix_index].description);
		}
	}
	else
	{
		void *index;

		tag_groups_temporary_register(NUMBEROF(temporary_groups) - 1, temporary_groups);

		index = tag_file_index_build(NULL, NULL, NULL, false);
		if (index)
		{
			tag_file_index_iterator iterator;
			tag_file_index_file file;

			tag_file_index_iterator_new(&iterator, index, fix->group_tag, NULL, false);
			while (tag_file_index_iterator_next(&iterator, &file))
			{
				long tag_index = NONE;
				long old_tag_index = NONE;
				bool fixed = false;
				bool success = true;

				switch (fix->mode)
				{
				case _tag_fix_load:
					tag_index = tag_load(file.group_tag, file.name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit) | FLAG(_tag_load_accept_corrupt_data_bit));
					success = tag_index != NONE;
					break;

				case _tag_fix_create:
					tag_index = tag_new(fix->other_group_tag, file.name);
					success = tag_index != NONE;
					break;

				case _tag_fix_convert:
					success = fix_tag_convert_old_version(fix->group_tag, fix->other_group_tag, file.name, &old_tag_index, &tag_index);
					break;
				}

				if (!success)
				{
					error(_error_silent, "ERROR PROCESSING '%s'", file.name);
				}
				else if (fix->must_be_writable && tag_index != NONE && tag_read_only(tag_index))
				{
					error(_error_silent, "NOT WRITABLE '%s'", file.name);
				}
				else if (fix->proc(file.name, tag_index, old_tag_index))
				{
					error(_error_silent, "FIXED '%s'", file.name);
					fixed = true;
				}
				else
				{
					error(_error_silent, "SKIPPED '%s'", file.name);
				}

				if (old_tag_index != NONE)
				{
					tag_unload(old_tag_index);
				}

				if (tag_index != NONE)
				{
					if (fixed)
					{
						tag_save(tag_index);
					}
					tag_unload(tag_index);
				}
			}

			tag_file_index_free(index);
		}
		else
		{
			error(_error_silent, "### ERROR couldn't build tag index!");
		}

		tag_groups_temporary_register(0, NULL);
	}
}
