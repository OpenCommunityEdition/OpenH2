#ifndef __IMPORT_CLASSES_H__
#define __IMPORT_CLASSES_H__
#pragma once

/* ---------- headers */

#include "tool/import_class.h"
#include "tag_files/tag_groups.h"

/* ---------- macros */

// only tool has the procedures; the other programs just need to know the verbs and their arguments
#ifndef IMPORT_CLASS_PROC
#define IMPORT_CLASS_PROC(proc) NULL
#endif

#define NUMBER_OF_IMPORT_CLASSES NUMBEROF(import_classes)

/* ---------- globals */

extern enum_definition sound_class_enum;

char const k_import_render_model_explanation[] = "Directory containing the '\\render' directory you wish to import from";

static import_class_argument render_arguments[] =
{
	{ _import_argument_source_directory, "source directory", "render", k_import_render_model_explanation }
};

static import_class render_import_class =
{
	"render",
	IMPORT_CLASS_PROC(import_render_model),
	render_arguments,
	NUMBEROF(render_arguments),
	true
};

static import_class_argument render_verbose_arguments[] =
{
	{ _import_argument_source_directory, "source directory", "render", k_import_render_model_explanation }
};

static import_class render_verbose_import_class =
{
	"render verbose",
	IMPORT_CLASS_PROC(import_render_model_verbose),
	render_verbose_arguments,
	NUMBEROF(render_verbose_arguments),
	true
};

static import_class_argument render_accurate_arguments[] =
{
	{ _import_argument_source_directory, "source directory", "render", k_import_render_model_explanation }
};

static import_class render_accurate_import_class =
{
	"render accurate",
	IMPORT_CLASS_PROC(import_render_model_accurate),
	render_accurate_arguments,
	NUMBEROF(render_accurate_arguments),
	true
};

static import_class_argument render_overwrite_arguments[] =
{
	{ _import_argument_source_directory, "source directory", "render", k_import_render_model_explanation }
};

static import_class render_overwrite_import_class =
{
	"render overwrite",
	IMPORT_CLASS_PROC(import_render_model_overwrite),
	render_overwrite_arguments,
	NUMBEROF(render_overwrite_arguments),
	true
};

static import_class_argument render_prt_arguments[] =
{
	{ _import_argument_source_directory, "source directory", "render", k_import_render_model_explanation }
};

static import_class render_prt_import_class =
{
	"render prt",
	IMPORT_CLASS_PROC(import_render_model_prt),
	render_prt_arguments,
	NUMBEROF(render_prt_arguments),
	true
};

char const k_extract_render_model_data_explanation[] = "Directory containing the *.render_model tag you wish to extract JMS files from";

static import_class_argument extract_render_data_arguments[] =
{
	{ _import_argument_tag_file, "render model", "render", k_extract_render_model_data_explanation }
};

static import_class extract_render_data_import_class =
{
	"extract render data",
	IMPORT_CLASS_PROC(extract_render_model_data),
	extract_render_data_arguments,
	NUMBEROF(extract_render_data_arguments),
	true
};

char const import_jmi_file_definition[] = "*.jmi|*.jmi|Jmi files have no folder restrictions";

char const import_jmi_explanation[] = "JMI file you wish to bulk import from";

static import_class_argument import_decorator_set_arguments[] =
{
	{ _import_argument_data_file, "jmi file", import_jmi_file_definition, import_jmi_explanation }
};

static import_class import_decorator_set_import_class =
{
	"import decorator set",
	IMPORT_CLASS_PROC(import_decorator_set),
	import_decorator_set_arguments,
	NUMBEROF(import_decorator_set_arguments),
	true
};

static import_class_argument import_particle_model_arguments[] =
{
	{ _import_argument_data_file, "jmi file", import_jmi_file_definition, import_jmi_explanation }
};

static import_class import_particle_model_import_class =
{
	"import particle model",
	IMPORT_CLASS_PROC(import_particle_model),
	import_particle_model_arguments,
	NUMBEROF(import_particle_model_arguments),
	true
};

char const k_import_collision_model_and_physics_explanation[] = "Directory containing the '\\collision' directory you wish to import from";

static import_class_argument collision_arguments[] =
{
	{ _import_argument_source_directory, "source directory", "collision", k_import_collision_model_and_physics_explanation }
};

static import_class collision_import_class =
{
	"collision",
	IMPORT_CLASS_PROC(import_collision_model),
	collision_arguments,
	NUMBEROF(collision_arguments),
	false
};

static import_class_argument old_physics_arguments[] =
{
	{ _import_argument_source_directory, "source directory", "collision", k_import_collision_model_and_physics_explanation }
};

static import_class old_physics_import_class =
{
	"old physics",
	IMPORT_CLASS_PROC(verify_collision_directory),
	old_physics_arguments,
	NUMBEROF(old_physics_arguments),
	false
};

char const k_import_physics_model_explanation[] = "Directory containing the '\\physics' directory you wish to import from";

static import_class_argument physics_arguments[] =
{
	{ _import_argument_source_directory, "source directory", "physics", k_import_physics_model_explanation }
};

static import_class physics_import_class =
{
	"physics",
	IMPORT_CLASS_PROC(import_physics_model),
	physics_arguments,
	NUMBEROF(physics_arguments),
	false
};

static import_class_argument model_animation_reset_compression_arguments[] =
{
	{ _import_argument_tag_file, "model animation graph", "model animation graph", "pick an animation graph to reset compression levels" }
};

static import_class model_animation_reset_compression_import_class =
{
	"model animation reset compression",
	IMPORT_CLASS_PROC(model_animation_reset_compression),
	model_animation_reset_compression_arguments,
	NUMBEROF(model_animation_reset_compression_arguments),
	false
};

char const import_animations_uncompressed_explanation[] = "Directory containing the '\\animations' directory you wish to import from";

static import_class_argument model_animations_arguments[] =
{
	{ _import_argument_source_directory, "source directory", "animations", import_animations_uncompressed_explanation }
};

static import_class model_animations_import_class =
{
	"model animations",
	IMPORT_CLASS_PROC(import_model_animations),
	model_animations_arguments,
	NUMBEROF(model_animations_arguments),
	false
};

static import_class_argument model_animations_uncompressed_arguments[] =
{
	{ _import_argument_source_directory, "source directory", "animations", import_animations_uncompressed_explanation }
};

static import_class model_animations_uncompressed_import_class =
{
	"model animations uncompressed",
	IMPORT_CLASS_PROC(import_model_animations_uncompressed),
	model_animations_uncompressed_arguments,
	NUMBEROF(model_animations_uncompressed_arguments),
	false
};

static import_class_argument model_animations_verbose_arguments[] =
{
	{ _import_argument_source_directory, "source directory", "animations", import_animations_uncompressed_explanation }
};

static import_class model_animations_verbose_import_class =
{
	"model animations verbose",
	IMPORT_CLASS_PROC(import_model_animations_verbose),
	model_animations_verbose_arguments,
	NUMBEROF(model_animations_verbose_arguments),
	false
};

static import_class_argument model_animations_reset_arguments[] =
{
	{ _import_argument_source_directory, "source directory", "animations", import_animations_uncompressed_explanation }
};

static import_class model_animations_reset_import_class =
{
	"model animations reset",
	IMPORT_CLASS_PROC(import_model_animations_reset),
	model_animations_reset_arguments,
	NUMBEROF(model_animations_reset_arguments),
	false
};

char const fp_model_animations_character_directory_explanation[] = "Directory containing the '\\render' directory of the fp character";

char const fp_model_animations_weapon_directory_explanation[] = "Directory containing the '\\render' directory of the matching weapon";

static import_class_argument fp_model_animations_arguments[] =
{
	{ _import_argument_source_directory, "source directory", "animations", import_animations_uncompressed_explanation },
	{ _import_argument_source_directory, "character directory", "render", fp_model_animations_character_directory_explanation },
	{ _import_argument_source_directory, "weapon directory", "render", fp_model_animations_weapon_directory_explanation }
};

static import_class fp_model_animations_import_class =
{
	"fp model animations",
	IMPORT_CLASS_PROC(import_first_person_model_animations),
	fp_model_animations_arguments,
	NUMBEROF(fp_model_animations_arguments),
	false
};

static import_class_argument fp_model_animations_uncompressed_arguments[] =
{
	{ _import_argument_source_directory, "source directory", "animations", import_animations_uncompressed_explanation },
	{ _import_argument_source_directory, "character directory", "render", fp_model_animations_character_directory_explanation },
	{ _import_argument_source_directory, "weapon directory", "render", fp_model_animations_weapon_directory_explanation }
};

static import_class fp_model_animations_uncompressed_import_class =
{
	"fp model animations uncompressed",
	IMPORT_CLASS_PROC(import_first_person_model_animations_uncompressed),
	fp_model_animations_uncompressed_arguments,
	NUMBEROF(fp_model_animations_uncompressed_arguments),
	false
};

static import_class_argument fp_model_animations_verbose_arguments[] =
{
	{ _import_argument_source_directory, "source directory", "animations", import_animations_uncompressed_explanation },
	{ _import_argument_source_directory, "character directory", "render", fp_model_animations_character_directory_explanation },
	{ _import_argument_source_directory, "weapon directory", "render", fp_model_animations_weapon_directory_explanation }
};

static import_class fp_model_animations_verbose_import_class =
{
	"fp model animations verbose",
	IMPORT_CLASS_PROC(import_first_person_model_animations_verbose),
	fp_model_animations_verbose_arguments,
	NUMBEROF(fp_model_animations_verbose_arguments),
	false
};

static import_class_argument fp_model_animations_reset_arguments[] =
{
	{ _import_argument_source_directory, "source directory", "animations", import_animations_uncompressed_explanation },
	{ _import_argument_source_directory, "character directory", "render", fp_model_animations_character_directory_explanation },
	{ _import_argument_source_directory, "weapon directory", "render", fp_model_animations_weapon_directory_explanation }
};

static import_class fp_model_animations_reset_import_class =
{
	"fp model animations reset",
	IMPORT_CLASS_PROC(import_model_animations_reset),
	fp_model_animations_reset_arguments,
	NUMBEROF(fp_model_animations_reset_arguments),
	false
};

static import_class_argument model_animation_status_arguments[] =
{
	{ _import_argument_relative_directory, "source directory", NULL, NULL }
};

static import_class model_animation_status_import_class =
{
	"model animation status",
	IMPORT_CLASS_PROC(model_animation_status),
	model_animation_status_arguments,
	NUMBEROF(model_animation_status_arguments),
	false
};

static import_class_argument model_animation_count_arguments[] =
{
	{ _import_argument_relative_directory, "source directory", NULL, NULL }
};

static import_class model_animation_count_import_class =
{
	"model animation count",
	IMPORT_CLASS_PROC(model_animation_count),
	model_animation_count_arguments,
	NUMBEROF(model_animation_count_arguments),
	false
};

static import_class_argument reimport_model_animations_arguments[] =
{
	{ _import_argument_none }
};

static import_class reimport_model_animations_import_class =
{
	"reimport model animations",
	IMPORT_CLASS_PROC(reimport_model_animations),
	reimport_model_animations_arguments,
	0,
	false
};

char const import_structure_jms_file_definition[] = "*.jms|*\\structure\\*.jms|Structure jms files must reside in a 'structure' sub-directory, for example, 'foo\\structure\\bar.jms'";

char const import_structure_jms_explanation[] = "JMS file you wish to create a structure from";

static import_class_argument structure_from_jms_arguments[] =
{
	{ _import_argument_data_file, "jms file", import_structure_jms_file_definition, import_structure_jms_explanation },
	{ _import_argument_flag, "use release", NULL, NULL }
};

static import_class structure_from_jms_import_class =
{
	"structure from jms",
	IMPORT_CLASS_PROC(import_structure_from_jms),
	structure_from_jms_arguments,
	NUMBEROF(structure_from_jms_arguments),
	false
};

static import_class_argument structure_verbose_from_jms_arguments[] =
{
	{ _import_argument_data_file, "jms file", import_structure_jms_file_definition, import_structure_jms_explanation }
};

static import_class structure_verbose_from_jms_import_class =
{
	"structure verbose from jms",
	IMPORT_CLASS_PROC(import_structure_verbose_from_jms),
	structure_verbose_from_jms_arguments,
	NUMBEROF(structure_verbose_from_jms_arguments),
	false
};

static import_class_argument structure_compatible_from_jms_arguments[] =
{
	{ _import_argument_data_file, "jms file", import_structure_jms_file_definition, import_structure_jms_explanation }
};

static import_class structure_compatible_from_jms_import_class =
{
	"structure compatible from jms",
	IMPORT_CLASS_PROC(import_structure_compatible_from_jms),
	structure_compatible_from_jms_arguments,
	NUMBEROF(structure_compatible_from_jms_arguments),
	false
};

static import_class_argument structure_arguments[] =
{
	{ _import_argument_relative_directory, "scenario directory", NULL, NULL },
	{ _import_argument_string, "bsp name", NULL, NULL }
};

static import_class structure_import_class =
{
	"~structure",
	IMPORT_CLASS_PROC(import_structure),
	structure_arguments,
	NUMBEROF(structure_arguments),
	false
};

static import_class_argument structure_verbose_arguments[] =
{
	{ _import_argument_relative_directory, "scenario directory", NULL, NULL },
	{ _import_argument_string, "bsp name", NULL, NULL }
};

static import_class structure_verbose_import_class =
{
	"~structure verbose",
	IMPORT_CLASS_PROC(import_structure_verbose),
	structure_verbose_arguments,
	NUMBEROF(structure_verbose_arguments),
	false
};

static import_class_argument structure_overwrite_arguments[] =
{
	{ _import_argument_relative_directory, "scenario directory", NULL, NULL },
	{ _import_argument_string, "bsp name", NULL, NULL }
};

static import_class structure_overwrite_import_class =
{
	"~structure overwrite",
	IMPORT_CLASS_PROC(import_structure_overwrite),
	structure_overwrite_arguments,
	NUMBEROF(structure_overwrite_arguments),
	false
};

static import_class_argument structure_compatible_arguments[] =
{
	{ _import_argument_relative_directory, "scenario directory", NULL, NULL },
	{ _import_argument_string, "bsp name", NULL, NULL }
};

static import_class structure_compatible_import_class =
{
	"~structure compatible",
	IMPORT_CLASS_PROC(import_structure_compatible),
	structure_compatible_arguments,
	NUMBEROF(structure_compatible_arguments),
	false
};

static import_class_argument structure_new_arguments[] =
{
	{ _import_argument_relative_directory, "scenario directory", NULL, NULL },
	{ _import_argument_string, "bsp name", NULL, NULL }
};

static import_class structure_new_import_class =
{
	"~structure new",
	IMPORT_CLASS_PROC(structure_new),
	structure_new_arguments,
	NUMBEROF(structure_new_arguments),
	false
};

static import_class_argument structure_verbose_new_arguments[] =
{
	{ _import_argument_relative_directory, "scenario directory", NULL, NULL },
	{ _import_argument_string, "bsp name", NULL, NULL }
};

static import_class structure_verbose_new_import_class =
{
	"~structure verbose new",
	IMPORT_CLASS_PROC(structure_verbose_new),
	structure_verbose_new_arguments,
	NUMBEROF(structure_verbose_new_arguments),
	false
};

char const import_structure_ass_file_definition[] = "*.ass|*\\structure\\*.ass|Structure ass files must reside in a 'structure' sub-directory, for example, 'foo\\structure\\bar.ass'";

char const import_structure_ass_explanation[] = "ASS file you wish to create a structure from";

static import_class_argument structure_new_from_ass_arguments[] =
{
	{ _import_argument_data_file, "ass file", import_structure_ass_file_definition, import_structure_ass_explanation },
	{ _import_argument_flag, "use release", NULL, NULL }
};

static import_class structure_new_from_ass_import_class =
{
	"structure new from ass",
	IMPORT_CLASS_PROC(structure_new_from_ass),
	structure_new_from_ass_arguments,
	NUMBEROF(structure_new_from_ass_arguments),
	false
};

static import_class_argument structure_new_verbose_from_ass_arguments[] =
{
	{ _import_argument_data_file, "ass file", import_structure_ass_file_definition, import_structure_ass_explanation }
};

static import_class structure_new_verbose_from_ass_import_class =
{
	"structure new verbose from ass",
	IMPORT_CLASS_PROC(structure_new_verbose_from_ass),
	structure_new_verbose_from_ass_arguments,
	NUMBEROF(structure_new_verbose_from_ass_arguments),
	false
};

static import_class_argument structure_plane_debug_generate_arguments[] =
{
	{ _import_argument_data_file, "ass file", import_structure_ass_file_definition, import_structure_ass_explanation }
};

static import_class structure_plane_debug_generate_import_class =
{
	"structure plane debug generate",
	IMPORT_CLASS_PROC(structure_plane_debug_generate),
	structure_plane_debug_generate_arguments,
	NUMBEROF(structure_plane_debug_generate_arguments),
	false
};

static import_class_argument structure_plane_debug_arguments[] =
{
	{ _import_argument_data_file, "ass file", import_structure_ass_file_definition, import_structure_ass_explanation }
};

static import_class structure_plane_debug_import_class =
{
	"structure plane debug",
	IMPORT_CLASS_PROC(structure_plane_debug),
	structure_plane_debug_arguments,
	NUMBEROF(structure_plane_debug_arguments),
	false
};

static import_class_argument lightmaps_debug_arguments[] =
{
	{ _import_argument_tag_file, "scenario", "*.scenario", NULL },
	{ _import_argument_string, "bsp name", NULL, NULL },
	{ _import_argument_options, "quality setting", "checkerboard|draft_low|draft_medium|draft_high|draft_super|direct_only|low|medium|high|super", NULL },
	{ _import_argument_unused8, "begin light index", NULL, NULL },
	{ _import_argument_unused8, "end light index", NULL, NULL }
};

static import_class lightmaps_debug_import_class =
{
	"lightmaps_debug",
	IMPORT_CLASS_PROC(generate_lightmaps_debug),
	lightmaps_debug_arguments,
	NUMBEROF(lightmaps_debug_arguments),
	true
};

static import_class_argument lightmaps_arguments[] =
{
	{ _import_argument_tag_file, "scenario", "*.scenario", NULL },
	{ _import_argument_string, "bsp name", NULL, NULL },
	{ _import_argument_options, "quality setting", "checkerboard|draft_low|draft_medium|draft_high|draft_super|direct_only|low|medium|high|super", NULL }
};

static import_class lightmaps_import_class =
{
	"lightmaps",
	IMPORT_CLASS_PROC(generate_lightmaps),
	lightmaps_arguments,
	NUMBEROF(lightmaps_arguments),
	true
};

static import_class_argument lightprobes_arguments[] =
{
	{ _import_argument_tag_file, "scenario", "*.scenario", NULL },
	{ _import_argument_string, "bsp name", NULL, NULL },
	{ _import_argument_options, "quality setting", "checkerboard|draft_low|draft_medium|draft_high|draft_super|direct_only|low|medium|high|super", NULL }
};

static import_class lightprobes_import_class =
{
	"lightprobes",
	IMPORT_CLASS_PROC(generate_light_probes),
	lightprobes_arguments,
	NUMBEROF(lightprobes_arguments),
	true
};

static import_class_argument lightmap_slave_arguments[] =
{
	{ _import_argument_tag_file, "scenario", "*.scenario", NULL },
	{ _import_argument_string, "bsp name", NULL, NULL },
	{ _import_argument_options, "quality setting", "checkerboard|draft_low|draft_medium|draft_high|draft_super|low|medium|high|super", NULL },
	{ _import_argument_unused8, "slave index", NULL, NULL },
	{ _import_argument_unused8, "slave count", NULL, NULL }
};

static import_class lightmap_slave_import_class =
{
	"lightmap_slave",
	IMPORT_CLASS_PROC(generate_lightmaps_slave),
	lightmap_slave_arguments,
	NUMBEROF(lightmap_slave_arguments),
	true
};

static import_class_argument lightmap_merge_arguments[] =
{
	{ _import_argument_tag_file, "scenario", "*.scenario", NULL },
	{ _import_argument_string, "bsp name", NULL, NULL },
	{ _import_argument_unused8, "slave count", NULL, NULL }
};

static import_class lightmap_merge_import_class =
{
	"lightmap_merge",
	IMPORT_CLASS_PROC(generate_lightmaps_merge),
	lightmap_merge_arguments,
	NUMBEROF(lightmap_merge_arguments),
	true
};

static import_class_argument lightmap_rendermodel_arguments[] =
{
	{ _import_argument_tag_file, "render model", "*.render_model", NULL }
};

static import_class lightmap_rendermodel_import_class =
{
	"lightmap_rendermodel",
	IMPORT_CLASS_PROC(generate_render_model_lightmaps),
	lightmap_rendermodel_arguments,
	NUMBEROF(lightmap_rendermodel_arguments),
	true
};

static import_class_argument structure_analyze_arguments[] =
{
	{ _import_argument_tag_file, "scenario_structure_bsp", "*.scenario_structure_bsp", NULL }
};

static import_class structure_analyze_import_class =
{
	"structure analyze",
	IMPORT_CLASS_PROC(analyze_structure_argv),
	structure_analyze_arguments,
	NUMBEROF(structure_analyze_arguments),
	true
};

char const import_bitmaps_explanation[] = "Directory containing the TIFF files you wish to import";

static import_class_argument bitmaps_arguments[] =
{
	{ _import_argument_source_directory, "source-directory", NULL, import_bitmaps_explanation }
};

static import_class bitmaps_import_class =
{
	"bitmaps",
	IMPORT_CLASS_PROC(import_bitmaps),
	bitmaps_arguments,
	NUMBEROF(bitmaps_arguments),
	true
};

static import_class_argument bitmaps_with_type_arguments[] =
{
	{ _import_argument_source_directory, "source-directory", NULL, import_bitmaps_explanation },
	{ _import_argument_options, "type", "2dtextures|3dtextures|cubemaps|sprites|interface", NULL }
};

static import_class bitmaps_with_type_import_class =
{
	"bitmaps with type",
	IMPORT_CLASS_PROC(import_bitmaps_with_type),
	bitmaps_with_type_arguments,
	NUMBEROF(bitmaps_with_type_arguments),
	true
};

static import_class_argument bitmaps_debug_arguments[] =
{
	{ _import_argument_source_directory, "source directory", NULL, import_bitmaps_explanation }
};

static import_class bitmaps_debug_import_class =
{
	"bitmaps debug",
	IMPORT_CLASS_PROC(import_bitmaps_debug),
	bitmaps_debug_arguments,
	NUMBEROF(bitmaps_debug_arguments),
	true
};

static import_class_argument monitor_bitmaps_arguments[] =
{
	{ _import_argument_none }
};

static import_class monitor_bitmaps_import_class =
{
	"~monitor bitmaps",
	IMPORT_CLASS_PROC(monitor_changed_bitmaps),
	monitor_bitmaps_arguments,
	0,
	false
};

static import_class_argument tag_file_report_arguments[] =
{
	{ _import_argument_any_tag_file, "tag file", "*.*", NULL }
};

static import_class tag_file_report_import_class =
{
	"tag file report",
	IMPORT_CLASS_PROC(tag_file_report),
	tag_file_report_arguments,
	NUMBEROF(tag_file_report_arguments),
	false
};

static import_class_argument verify_tag_load_arguments[] =
{
	{ _import_argument_any_tag_file, "tag file", "*.*", NULL }
};

static import_class verify_tag_load_import_class =
{
	"verify tag load",
	IMPORT_CLASS_PROC(verify_tag_load),
	verify_tag_load_arguments,
	NUMBEROF(verify_tag_load_arguments),
	false
};

static import_class_argument progress_quest_arguments[] =
{
	{ _import_argument_none }
};

static import_class progress_quest_import_class =
{
	"progress quest",
	IMPORT_CLASS_PROC(progress_quest),
	progress_quest_arguments,
	0,
	true
};

static import_class_argument extract_lpc_data_arguments[] =
{
	{ _import_argument_data_file, "sound file", "*.aif;*.aiff;*.wav", NULL }
};

static import_class extract_lpc_data_import_class =
{
	"extract lpc data",
	IMPORT_CLASS_PROC(extract_lpc_data_argv),
	extract_lpc_data_arguments,
	NUMBEROF(extract_lpc_data_arguments),
	false
};

static import_class_argument plate_arguments[] =
{
	{ _import_argument_source_directory, "source-directory", NULL, import_bitmaps_explanation }
};

static import_class plate_import_class =
{
	"plate",
	IMPORT_CLASS_PROC(plate),
	plate_arguments,
	NUMBEROF(plate_arguments),
	true
};

static import_class_argument plate_raw_arguments[] =
{
	{ _import_argument_source_directory, "source-directory", NULL, import_bitmaps_explanation }
};

static import_class plate_raw_import_class =
{
	"plate raw",
	IMPORT_CLASS_PROC(plate_raw),
	plate_raw_arguments,
	NUMBEROF(plate_raw_arguments),
	true
};

static import_class_argument build_trace_map_arguments[] =
{
	{ _import_argument_source_directory, "tiff file", NULL, import_bitmaps_explanation },
	{ _import_argument_options, "options", "simple|linear|closed|periodic", NULL },
	{ _import_argument_unused8, "time bias", NULL, NULL },
	{ _import_argument_unused8, "time scale", NULL, NULL },
	{ _import_argument_unused8, "min delta time", NULL, NULL },
	{ _import_argument_unused8, "max delta time", NULL, NULL }
};

static import_class build_trace_map_import_class =
{
	"build trace map",
	IMPORT_CLASS_PROC(build_trace_map),
	build_trace_map_arguments,
	NUMBEROF(build_trace_map_arguments),
	true
};

static import_class_argument build_quadratic_map_arguments[] =
{
	{ _import_argument_source_directory, "tiff file", NULL, import_bitmaps_explanation }
};

static import_class build_quadratic_map_import_class =
{
	"build quadratic map",
	IMPORT_CLASS_PROC(build_quadratic_map),
	build_quadratic_map_arguments,
	NUMBEROF(build_quadratic_map_arguments),
	true
};

static import_class_argument build_plasma_control_map_arguments[] =
{
	{ _import_argument_source_directory, "tiff file", NULL, import_bitmaps_explanation },
	{ _import_argument_unused8, "k", NULL, NULL },
	{ _import_argument_unused8, "e", NULL, NULL }
};

static import_class build_plasma_control_map_import_class =
{
	"build plasma control map",
	IMPORT_CLASS_PROC(build_plasma_control_map),
	build_plasma_control_map_arguments,
	NUMBEROF(build_plasma_control_map_arguments),
	true
};

static import_class_argument build_noise_map_arguments[] =
{
	{ _import_argument_source_directory, "tiff file", NULL, import_bitmaps_explanation },
	{ _import_argument_unused8, "width", NULL, NULL },
	{ _import_argument_unused8, "height", NULL, NULL },
	{ _import_argument_unused8, "low freq skip", NULL, NULL },
	{ _import_argument_unused8, "high freq skip", NULL, NULL },
	{ _import_argument_unused8, "roughness", NULL, NULL },
	{ _import_argument_unused8, "blur passes", NULL, NULL },
	{ _import_argument_unused8, "random seed", NULL, NULL }
};

static import_class build_noise_map_import_class =
{
	"build noise map",
	IMPORT_CLASS_PROC(build_noise_map),
	build_noise_map_arguments,
	NUMBEROF(build_noise_map_arguments),
	true
};

static import_class_argument build_convolution_map_arguments[] =
{
	{ _import_argument_source_directory, "tiff file", NULL, import_bitmaps_explanation },
	{ _import_argument_unused8, "passes", NULL, NULL },
	{ _import_argument_unused8, "blur subpasses", NULL, NULL },
	{ _import_argument_unused8, "e", NULL, NULL },
	{ _import_argument_unused8, "scale", NULL, NULL }
};

static import_class build_convolution_map_import_class =
{
	"build convolution map",
	IMPORT_CLASS_PROC(build_convolution_map),
	build_convolution_map_arguments,
	NUMBEROF(build_convolution_map_arguments),
	true
};

static import_class_argument build_gradient_map_arguments[] =
{
	{ _import_argument_source_directory, "tiff file", NULL, import_bitmaps_explanation },
	{ _import_argument_unused8, "width", NULL, NULL },
	{ _import_argument_unused8, "height", NULL, NULL },
	{ _import_argument_unused8, "exponent", NULL, NULL },
	{ _import_argument_options, "options", "cosine", NULL }
};

static import_class build_gradient_map_import_class =
{
	"build gradient map",
	IMPORT_CLASS_PROC(build_gradient_map),
	build_gradient_map_arguments,
	NUMBEROF(build_gradient_map_arguments),
	true
};

char const import_text_explanation[] = "Directory containing the text files you wish to import";

static import_class_argument new_strings_arguments[] =
{
	{ _import_argument_source_directory, "source directory", NULL, import_text_explanation }
};

static import_class new_strings_import_class =
{
	"new strings",
	IMPORT_CLASS_PROC(new_strings),
	new_strings_arguments,
	NUMBEROF(new_strings_arguments),
	true
};

static import_class_argument windows_font_arguments[] =
{
	{ _import_argument_font_file, "font file", NULL, NULL },
	{ _import_argument_string, "-ea:n where n is a number (optional)", NULL, NULL }
};

static import_class windows_font_import_class =
{
	"windows font",
	IMPORT_CLASS_PROC(import_windows_font),
	windows_font_arguments,
	NUMBEROF(windows_font_arguments),
	true
};

static import_class_argument export_windows_font_arguments[] =
{
	{ _import_argument_source_directory, "output directory", NULL, NULL },
	{ _import_argument_font_file, "font file (optional)", NULL, NULL },
	{ _import_argument_string, "typeface name", NULL, NULL },
	{ _import_argument_unused8, "point size", NULL, NULL }
};

static import_class export_windows_font_import_class =
{
	"export windows font",
	IMPORT_CLASS_PROC(export_windows_font),
	export_windows_font_arguments,
	NUMBEROF(export_windows_font_arguments),
	true
};

static import_class_argument unicodedata_arguments[] =
{
	{ _import_argument_font_file, "src file", NULL, NULL },
	{ _import_argument_font_file, "dst file", NULL, NULL }
};

static import_class unicodedata_import_class =
{
	"unicodedata",
	IMPORT_CLASS_PROC(unicodedata),
	unicodedata_arguments,
	NUMBEROF(unicodedata_arguments),
	false
};

static import_class_argument sound_single_arguments[] =
{
	{ _import_argument_data_file, "source file", "*.wav;*.aif;*.aiff;*.wma", "import a single sound as one-offs" },
	{ _import_argument_enum, "type", &sound_class_enum, NULL }
};

static import_class sound_single_import_class =
{
	"sound single",
	IMPORT_CLASS_PROC(import_sounds_single),
	sound_single_arguments,
	NUMBEROF(sound_single_arguments),
	true
};

static import_class_argument sounds_one_shot_arguments[] =
{
	{ _import_argument_source_directory, "source directory", NULL, "recursively imports sounds as one-offs" },
	{ _import_argument_enum, "type", &sound_class_enum, NULL }
};

static import_class sounds_one_shot_import_class =
{
	"sounds one shot",
	IMPORT_CLASS_PROC(import_sounds_one_shot),
	sounds_one_shot_arguments,
	NUMBEROF(sounds_one_shot_arguments),
	true
};

static import_class_argument sounds_single_layer_arguments[] =
{
	{ _import_argument_source_directory, "source directory", NULL, "recursively imports sounds as single layer sounds" },
	{ _import_argument_enum, "type", &sound_class_enum, NULL }
};

static import_class sounds_single_layer_import_class =
{
	"sounds single layer",
	IMPORT_CLASS_PROC(import_sounds_single_layer),
	sounds_single_layer_arguments,
	NUMBEROF(sounds_single_layer_arguments),
	true
};

static import_class_argument sounds_single_mixed_arguments[] =
{
	{ _import_argument_source_directory, "source directory", NULL, "imports sounds from directory as either one-shot or single layer, depending on if it's a file or directory" },
	{ _import_argument_enum, "type", &sound_class_enum, NULL }
};

static import_class sounds_single_mixed_import_class =
{
	"sounds single mixed",
	IMPORT_CLASS_PROC(import_sounds_single_mixed),
	sounds_single_mixed_arguments,
	NUMBEROF(sounds_single_mixed_arguments),
	true
};

static import_class_argument sound_multi_layer_arguments[] =
{
	{ _import_argument_source_directory, "source directory", NULL, "imports sound from directory as multi-layer sound" },
	{ _import_argument_enum, "type", &sound_class_enum, NULL }
};

static import_class sound_multi_layer_import_class =
{
	"sound multi layer",
	IMPORT_CLASS_PROC(import_sounds_multi_layer),
	sound_multi_layer_arguments,
	NUMBEROF(sound_multi_layer_arguments),
	true
};

static import_class_argument sound_looping_arguments[] =
{
	{ _import_argument_source_directory, "source directory", NULL, "imports sound from directory as looping sound" },
	{ _import_argument_enum, "type", &sound_class_enum, NULL }
};

static import_class sound_looping_import_class =
{
	"sound looping",
	IMPORT_CLASS_PROC(import_sounds_looping),
	sound_looping_arguments,
	NUMBEROF(sound_looping_arguments),
	true
};

static import_class_argument sound_looping_scenery_arguments[] =
{
	{ _import_argument_source_directory, "source directory", NULL, "imports sound from directory as looping sound" },
	{ _import_argument_enum, "type", &sound_class_enum, NULL }
};

static import_class sound_looping_scenery_import_class =
{
	"sound looping scenery",
	IMPORT_CLASS_PROC(import_sounds_looping_scenery),
	sound_looping_scenery_arguments,
	NUMBEROF(sound_looping_scenery_arguments),
	true
};

static import_class_argument sounds_music_arguments[] =
{
	{ _import_argument_source_directory, "source directory", NULL, "recursively imports sounds as music" },
	{ _import_argument_enum, "type", &sound_class_enum, NULL }
};

static import_class sounds_music_import_class =
{
	"sounds music",
	IMPORT_CLASS_PROC(import_sounds_music),
	sounds_music_arguments,
	NUMBEROF(sounds_music_arguments),
	true
};

static import_class_argument reimport_sounds_arguments[] =
{
	{ _import_argument_relative_directory, "source directory", NULL, "reimports all sounds in this directory" }
};

static import_class reimport_sounds_import_class =
{
	"reimport sounds",
	IMPORT_CLASS_PROC(reimport_sound_tags),
	reimport_sounds_arguments,
	NUMBEROF(reimport_sounds_arguments),
	true
};

static import_class_argument reimport_sounds_single_arguments[] =
{
	{ _import_argument_tag_file, "source file", NULL, "reimports the sound specified" }
};

static import_class reimport_sounds_single_import_class =
{
	"reimport sounds single",
	IMPORT_CLASS_PROC(reimport_sounds_single),
	reimport_sounds_single_arguments,
	NUMBEROF(reimport_sounds_single_arguments),
	true
};

static import_class_argument process_sounds_arguments[] =
{
	{ _import_argument_relative_directory, "source directory", NULL, "process all sounds in this directory" },
	{ _import_argument_string, "path spec", NULL, "optional path spec, e.g. *blam*" },
	{ _import_argument_options, "command", "gain=|gain+|gain-|maximum-distance|minimum-distance", NULL },
	{ _import_argument_unused8, "value", NULL, NULL }
};

static import_class process_sounds_import_class =
{
	"process sounds",
	IMPORT_CLASS_PROC(process_sound_tags),
	process_sounds_arguments,
	NUMBEROF(process_sounds_arguments),
	true
};

static import_class_argument set_sound_class_arguments[] =
{
	{ _import_argument_relative_directory, "source directory", NULL, "process all sounds in this directory" },
	{ _import_argument_string, "path spec", NULL, "optional path spec, e.g. *blam*" },
	{ _import_argument_enum, "new sound class", &sound_class_enum, NULL }
};

static import_class set_sound_class_import_class =
{
	"set sound class",
	IMPORT_CLASS_PROC(set_sound_class),
	set_sound_class_arguments,
	NUMBEROF(set_sound_class_arguments),
	true
};

static import_class_argument count_sound_tags_arguments[] =
{
	{ _import_argument_relative_directory, "root path", NULL, NULL }
};

static import_class count_sound_tags_import_class =
{
	"count sound tags",
	IMPORT_CLASS_PROC(count_sounds),
	count_sound_tags_arguments,
	NUMBEROF(count_sound_tags_arguments),
	true
};

static import_class_argument count_class_sounds_arguments[] =
{
	{ _import_argument_enum, "sound class", &sound_class_enum, NULL }
};

static import_class count_class_sounds_import_class =
{
	"count class sounds",
	IMPORT_CLASS_PROC(count_sounds),
	count_class_sounds_arguments,
	NUMBEROF(count_class_sounds_arguments),
	true
};

static import_class_argument count_all_class_sounds_arguments[] =
{
	{ _import_argument_relative_directory, "root path", NULL, NULL }
};

static import_class count_all_class_sounds_import_class =
{
	"count all class sounds",
	IMPORT_CLASS_PROC(count_all_class_sounds),
	count_all_class_sounds_arguments,
	NUMBEROF(count_all_class_sounds_arguments),
	true
};

static import_class_argument rebuild_structure_audibility_arguments[] =
{
	{ _import_argument_tag_file, "structure", "*.scenario_structure_bsp", NULL }
};

static import_class rebuild_structure_audibility_import_class =
{
	"rebuild structure audibility",
	IMPORT_CLASS_PROC(rebuild_structure_audibility_argv),
	rebuild_structure_audibility_arguments,
	NUMBEROF(rebuild_structure_audibility_arguments),
	false
};

static import_class_argument camera_track_arguments[] =
{
	{ _import_argument_data_file, "source file", NULL, NULL }
};

static import_class camera_track_import_class =
{
	"camera track",
	IMPORT_CLASS_PROC(import_camera_track),
	camera_track_arguments,
	NUMBEROF(camera_track_arguments),
	false
};

static import_class_argument generate_unit_sphere_dictionary_arguments[] =
{
	{ _import_argument_none }
};

static import_class generate_unit_sphere_dictionary_import_class =
{
	"generate unit sphere dictionary",
	IMPORT_CLASS_PROC(generate_unit_sphere_dictionary),
	generate_unit_sphere_dictionary_arguments,
	0,
	false
};

static import_class_argument vertex_shaders_arguments[] =
{
	{ _import_argument_options, "platform", "xbox|pc", NULL }
};

static import_class vertex_shaders_import_class =
{
	"vertex shaders",
	IMPORT_CLASS_PROC(import_vertex_shaders),
	vertex_shaders_arguments,
	NUMBEROF(vertex_shaders_arguments),
	false
};

static import_class_argument import_damage_table_arguments[] =
{
	{ _import_argument_none }
};

static import_class import_damage_table_import_class =
{
	"import damage table",
	IMPORT_CLASS_PROC(import_damage_table),
	import_damage_table_arguments,
	0,
	false
};

static import_class_argument dump_binary_arguments[] =
{
	{ _import_argument_font_file, "binary file", NULL, NULL },
	{ _import_argument_font_file, "output file", NULL, NULL }
};

static import_class dump_binary_import_class =
{
	"dump binary",
	IMPORT_CLASS_PROC(dump_binary),
	dump_binary_arguments,
	NUMBEROF(dump_binary_arguments),
	true
};

static import_class_argument export_tag_to_xml_arguments[] =
{
	{ _import_argument_font_file, "tag file", NULL, NULL },
	{ _import_argument_font_file, "output file", NULL, NULL }
};

static import_class export_tag_to_xml_import_class =
{
	"export tag to xml",
	IMPORT_CLASS_PROC(export_tag_to_xml),
	export_tag_to_xml_arguments,
	NUMBEROF(export_tag_to_xml_arguments),
	true
};

static import_class_argument xsync_arguments[] =
{
	{ _import_argument_none }
};

static import_class xsync_import_class =
{
	"xsync",
	IMPORT_CLASS_PROC(xsync),
	xsync_arguments,
	0,
	false
};

static import_class_argument xsync_clean_arguments[] =
{
	{ _import_argument_none }
};

static import_class xsync_clean_import_class =
{
	"xsync clean",
	IMPORT_CLASS_PROC(xsync_clean),
	xsync_clean_arguments,
	0,
	false
};

static import_class_argument xsync_misc_arguments[] =
{
	{ _import_argument_none }
};

static import_class xsync_misc_import_class =
{
	"xsync misc",
	IMPORT_CLASS_PROC(xsync_misc),
	xsync_misc_arguments,
	0,
	false
};

static import_class_argument xsync_magic_arguments[] =
{
	{ _import_argument_none }
};

static import_class xsync_magic_import_class =
{
	"xsync magic",
	IMPORT_CLASS_PROC(xsync_magic),
	xsync_magic_arguments,
	0,
	false
};

static import_class_argument xsync_list_only_newer_arguments[] =
{
	{ _import_argument_font_file, "tag list", NULL, NULL }
};

static import_class xsync_list_only_newer_import_class =
{
	"xsync list only newer",
	IMPORT_CLASS_PROC(xsync_list_only_newer),
	xsync_list_only_newer_arguments,
	NUMBEROF(xsync_list_only_newer_arguments),
	false
};

static import_class_argument xsync_list_arguments[] =
{
	{ _import_argument_font_file, "tag list", NULL, NULL }
};

static import_class xsync_list_import_class =
{
	"xsync list",
	IMPORT_CLASS_PROC(xsync_list),
	xsync_list_arguments,
	NUMBEROF(xsync_list_arguments),
	false
};

static import_class_argument xsync_recache_failed_tags_arguments[] =
{
	{ _import_argument_none }
};

static import_class xsync_recache_failed_tags_import_class =
{
	"xsync recache failed tags",
	IMPORT_CLASS_PROC(xsync_recache_failed_tags),
	xsync_recache_failed_tags_arguments,
	0,
	false
};

static import_class_argument xsync_track_debug_arguments[] =
{
	{ _import_argument_none }
};

static import_class xsync_track_debug_import_class =
{
	"xsync track debug",
	IMPORT_CLASS_PROC(xsync_track_debug),
	xsync_track_debug_arguments,
	0,
	false
};

static import_class_argument analyze_tag_file_index_arguments[] =
{
	{ _import_argument_font_file, "index file", NULL, NULL }
};

static import_class analyze_tag_file_index_import_class =
{
	"analyze tag file index",
	IMPORT_CLASS_PROC(analyze_tag_file_index),
	analyze_tag_file_index_arguments,
	NUMBEROF(analyze_tag_file_index_arguments),
	false
};

static import_class_argument dump_tag_file_index_arguments[] =
{
	{ _import_argument_font_file, "index file", NULL, NULL }
};

static import_class dump_tag_file_index_import_class =
{
	"dump tag file index",
	IMPORT_CLASS_PROC(dump_tag_file_index),
	dump_tag_file_index_arguments,
	NUMBEROF(dump_tag_file_index_arguments),
	false
};

static import_class_argument build_cache_file_arguments[] =
{
	{ _import_argument_tag_file, "scenario", "*.scenario", NULL }
};

static import_class build_cache_file_import_class =
{
	"build cache file",
	IMPORT_CLASS_PROC(build_cache_file_for_scenario),
	build_cache_file_arguments,
	NUMBEROF(build_cache_file_arguments),
	false
};

static import_class_argument build_cache_file_sync_arguments[] =
{
	{ _import_argument_tag_file, "scenario", "*.scenario", NULL }
};

static import_class build_cache_file_sync_import_class =
{
	"build cache file sync",
	IMPORT_CLASS_PROC(build_cache_file_for_scenario_and_sync),
	build_cache_file_sync_arguments,
	NUMBEROF(build_cache_file_sync_arguments),
	false
};

static import_class_argument build_cache_file_run_arguments[] =
{
	{ _import_argument_tag_file, "scenario", "*.scenario", NULL }
};

static import_class build_cache_file_run_import_class =
{
	"build cache file run",
	IMPORT_CLASS_PROC(build_cache_file_for_scenario_and_run),
	build_cache_file_run_arguments,
	NUMBEROF(build_cache_file_run_arguments),
	false
};

static import_class_argument build_cache_file_language_arguments[] =
{
	{ _import_argument_string, "target language", NULL, NULL },
	{ _import_argument_tag_file, "scenario", "*.scenario", NULL }
};

static import_class build_cache_file_language_import_class =
{
	"build cache file language",
	IMPORT_CLASS_PROC(build_cache_file_language),
	build_cache_file_language_arguments,
	NUMBEROF(build_cache_file_language_arguments),
	false
};

static import_class_argument build_cache_file_language_version_arguments[] =
{
	{ _import_argument_string, "target language", NULL, NULL },
	{ _import_argument_unused8, "minor version number", NULL, NULL },
	{ _import_argument_tag_file, "scenario", "*.scenario", NULL }
};

static import_class build_cache_file_language_version_import_class =
{
	"build cache file language version",
	IMPORT_CLASS_PROC(build_cache_file_language_version),
	build_cache_file_language_version_arguments,
	NUMBEROF(build_cache_file_language_version_arguments),
	false
};

static import_class_argument version_arguments[] =
{
	{ _import_argument_none }
};

static import_class version_import_class =
{
	"version",
	IMPORT_CLASS_PROC(print_version),
	version_arguments,
	0,
	false
};

static import_class_argument fix_tags_arguments[] =
{
	{ _import_argument_options, "action", "blank-model|old-model-shader", NULL }
};

static import_class fix_tags_import_class =
{
	"fix tags",
	IMPORT_CLASS_PROC(fix_tags),
	fix_tags_arguments,
	NUMBEROF(fix_tags_arguments),
	false
};

static import_class_argument dump_tag_table_arguments[] =
{
	{ _import_argument_options, "tag type", "shader_environment|shader_stencilshadow", NULL }
};

static import_class dump_tag_table_import_class =
{
	"dump tag table",
	IMPORT_CLASS_PROC(dump_tag_table),
	dump_tag_table_arguments,
	NUMBEROF(dump_tag_table_arguments),
	false
};

static import_class_argument object_dump_analyze_arguments[] =
{
	{ _import_argument_directory, "directory", NULL, NULL }
};

static import_class object_dump_analyze_import_class =
{
	"object dump analyze",
	IMPORT_CLASS_PROC(object_dump_analyze),
	object_dump_analyze_arguments,
	NUMBEROF(object_dump_analyze_arguments),
	false
};

static import_class_argument reprocess_tag_files_arguments[] =
{
	{ _import_argument_directory, "directory", NULL, NULL }
};

static import_class reprocess_tag_files_import_class =
{
	"reprocess tag files",
	IMPORT_CLASS_PROC(reprocess_tag_files),
	reprocess_tag_files_arguments,
	NUMBEROF(reprocess_tag_files_arguments),
	false
};

static import_class_argument strip_tag_files_arguments[] =
{
	{ _import_argument_none }
};

static import_class strip_tag_files_import_class =
{
	"strip tag files",
	IMPORT_CLASS_PROC(strip_single_tag_file),
	strip_tag_files_arguments,
	0,
	false
};

static import_class_argument verify_tag_files_arguments[] =
{
	{ _import_argument_none }
};

static import_class verify_tag_files_import_class =
{
	"verify tag files",
	IMPORT_CLASS_PROC(verify_tag_files),
	verify_tag_files_arguments,
	0,
	false
};

static import_class_argument strip_single_tag_file_arguments[] =
{
	{ _import_argument_string, "tag", NULL, NULL }
};

static import_class strip_single_tag_file_import_class =
{
	"~strip single tag file",
	IMPORT_CLASS_PROC(strip_single_tag_file),
	strip_single_tag_file_arguments,
	NUMBEROF(strip_single_tag_file_arguments),
	false
};

static import_class_argument dump_tiff_to_header_arguments[] =
{
	{ _import_argument_unused8, "quantization factor", NULL, NULL },
	{ _import_argument_font_file, "tiff file", NULL, NULL },
	{ _import_argument_string, "constant prefix string", NULL, NULL },
	{ _import_argument_font_file, "output file", NULL, NULL }
};

static import_class dump_tiff_to_header_import_class =
{
	"dump tiff to header",
	IMPORT_CLASS_PROC(dump_tiff_to_header),
	dump_tiff_to_header_arguments,
	NUMBEROF(dump_tiff_to_header_arguments),
	true
};

static import_class_argument video_from_bitmaps_arguments[] =
{
	{ _import_argument_string, "output name", NULL, NULL },
	{ _import_argument_directory, "source directory", NULL, NULL },
	{ _import_argument_unused8, "frame rate", NULL, NULL },
	{ _import_argument_unused8, "seconds", NULL, NULL },
	{ _import_argument_unused8, "screen size multiple", NULL, NULL }
};

static import_class video_from_bitmaps_import_class =
{
	"video from bitmaps",
	IMPORT_CLASS_PROC(video_from_bitmaps),
	video_from_bitmaps_arguments,
	NUMBEROF(video_from_bitmaps_arguments),
	true
};

static import_class_argument convert_tiled_tiff_arguments[] =
{
	{ _import_argument_font_file, "input tiff file", NULL, NULL },
	{ _import_argument_font_file, "output tiff file", NULL, NULL }
};

static import_class convert_tiled_tiff_import_class =
{
	"convert tiled tiff",
	IMPORT_CLASS_PROC(convert_tiled_tiff),
	convert_tiled_tiff_arguments,
	NUMBEROF(convert_tiled_tiff_arguments),
	true
};

static import_class_argument scenario_analyze_arguments[] =
{
	{ _import_argument_tag_file, "scenario", "*.scenario", NULL },
	{ _import_argument_options, "inspection type", "count tags|find material references|count edges", NULL }
};

static import_class scenario_analyze_import_class =
{
	"scenario analyze",
	IMPORT_CLASS_PROC(scenario_analyze),
	scenario_analyze_arguments,
	NUMBEROF(scenario_analyze_arguments),
	false
};

static import_class_argument bulk_render_arguments[] =
{
	{ _import_argument_data_file, "jmi file", import_jmi_file_definition, import_jmi_explanation }
};

static import_class bulk_render_import_class =
{
	"bulk render",
	IMPORT_CLASS_PROC(bulk_render),
	bulk_render_arguments,
	NUMBEROF(bulk_render_arguments),
	false
};

static import_class_argument bulk_physics_arguments[] =
{
	{ _import_argument_data_file, "jmi file", import_jmi_file_definition, import_jmi_explanation }
};

static import_class bulk_physics_import_class =
{
	"bulk physics",
	IMPORT_CLASS_PROC(bulk_physics),
	bulk_physics_arguments,
	NUMBEROF(bulk_physics_arguments),
	false
};

static import_class_argument bulk_collision_arguments[] =
{
	{ _import_argument_data_file, "jmi file", import_jmi_file_definition, import_jmi_explanation }
};

static import_class bulk_collision_import_class =
{
	"bulk collision",
	IMPORT_CLASS_PROC(bulk_collision),
	bulk_collision_arguments,
	NUMBEROF(bulk_collision_arguments),
	false
};

static import_class_argument bulk_import_models_arguments[] =
{
	{ _import_argument_data_file, "jmi file", import_jmi_file_definition, import_jmi_explanation }
};

static import_class bulk_import_models_import_class =
{
	"bulk import models",
	IMPORT_CLASS_PROC(bulk_import_models),
	bulk_import_models_arguments,
	NUMBEROF(bulk_import_models_arguments),
	false
};

static import_class_argument bulk_import_scenery_arguments[] =
{
	{ _import_argument_data_file, "jmi file", import_jmi_file_definition, import_jmi_explanation }
};

static import_class bulk_import_scenery_import_class =
{
	"bulk import scenery",
	IMPORT_CLASS_PROC(bulk_import_scenery),
	bulk_import_scenery_arguments,
	NUMBEROF(bulk_import_scenery_arguments),
	false
};

static import_class_argument bulk_import_crates_arguments[] =
{
	{ _import_argument_data_file, "jmi file", import_jmi_file_definition, import_jmi_explanation }
};

static import_class bulk_import_crates_import_class =
{
	"bulk import crates",
	IMPORT_CLASS_PROC(bulk_import_crates),
	bulk_import_crates_arguments,
	NUMBEROF(bulk_import_crates_arguments),
	false
};

static import_class_argument bulk_import_model_folder_arguments[] =
{
	{ _import_argument_source_directory, "source directory", "render", "a folder containing render, physics or collision sub-folders you wish to import" }
};

static import_class bulk_import_model_folder_import_class =
{
	"bulk import model folder",
	IMPORT_CLASS_PROC(bulk_import_model_folder),
	bulk_import_model_folder_arguments,
	NUMBEROF(bulk_import_model_folder_arguments),
	false
};

static import_class_argument bulk_import_scenery_folder_arguments[] =
{
	{ _import_argument_source_directory, "source directory", "render", "a folder containing render, physics or collision sub-folders you wish to import" }
};

static import_class bulk_import_scenery_folder_import_class =
{
	"bulk import scenery folder",
	IMPORT_CLASS_PROC(bulk_import_scenery_folder),
	bulk_import_scenery_folder_arguments,
	NUMBEROF(bulk_import_scenery_folder_arguments),
	false
};

static import_class_argument bulk_import_crates_folder_arguments[] =
{
	{ _import_argument_source_directory, "source directory", "render", "a folder containing render, physics or collision sub-folders you wish to import" }
};

static import_class bulk_import_crates_folder_import_class =
{
	"bulk import crates folder",
	IMPORT_CLASS_PROC(bulk_import_crates_folder),
	bulk_import_crates_folder_arguments,
	NUMBEROF(bulk_import_crates_folder_arguments),
	false
};

static import_class_argument monitor_models_arguments[] =
{
	{ _import_argument_none }
};

static import_class monitor_models_import_class =
{
	"~monitor models",
	IMPORT_CLASS_PROC(monitor_models),
	monitor_models_arguments,
	0,
	false
};

static import_class_argument monitor_structures_arguments[] =
{
	{ _import_argument_none }
};

static import_class monitor_structures_import_class =
{
	"~monitor structures",
	IMPORT_CLASS_PROC(monitor_structures),
	monitor_structures_arguments,
	0,
	false
};

static import_class_argument write_xml_data_mine_data_arguments[] =
{
	{ _import_argument_string, "data file", NULL, NULL },
	{ _import_argument_string, "out file", NULL, NULL }
};

static import_class write_xml_data_mine_data_import_class =
{
	"write xml data mine data",
	IMPORT_CLASS_PROC(write_xml_data_mine_data),
	write_xml_data_mine_data_arguments,
	NUMBEROF(write_xml_data_mine_data_arguments),
	false
};

static import_class_argument data_mine_daemon_arguments[] =
{
	{ _import_argument_none }
};

static import_class data_mine_daemon_import_class =
{
	"data mine daemon",
	IMPORT_CLASS_PROC(data_mine_daemon),
	data_mine_daemon_arguments,
	0,
	false
};

static import_class_argument write_data_mine_data_from_xml_arguments[] =
{
	{ _import_argument_string, "xml file", NULL, NULL },
	{ _import_argument_string, "out file", NULL, NULL }
};

static import_class write_data_mine_data_from_xml_import_class =
{
	"write data mine data from xml",
	IMPORT_CLASS_PROC(write_data_mine_data_from_xml),
	write_data_mine_data_from_xml_arguments,
	NUMBEROF(write_data_mine_data_from_xml_arguments),
	false
};

static import_class_argument lightmap_farm_arguments[] =
{
	{ _import_argument_tag_file, "scenario", "*.scenario", NULL },
	{ _import_argument_string, "bsp name", NULL, NULL },
	{ _import_argument_options, "quality setting", "checkerboard|draft_low|draft_medium|draft_high|draft_super|low|medium|high|super", NULL },
	{ _import_argument_unused8, "priority", NULL, NULL },
	{ _import_argument_options, "branch", "main|beta", NULL }
};

static import_class lightmap_farm_import_class =
{
	"lightmap farm",
	IMPORT_CLASS_PROC(lightmap_farm),
	lightmap_farm_arguments,
	NUMBEROF(lightmap_farm_arguments),
	true
};

static import_class_argument lightmap_farm_update_sql_arguments[] =
{
	{ _import_argument_string, "scenario directory", NULL, NULL },
	{ _import_argument_string, "bsp name", NULL, NULL },
	{ _import_argument_unused8, "sql_record_id", NULL, NULL }
};

static import_class lightmap_farm_update_sql_import_class =
{
	"lightmap farm update sql",
	IMPORT_CLASS_PROC(lightmap_farm_update_sql),
	lightmap_farm_update_sql_arguments,
	NUMBEROF(lightmap_farm_update_sql_arguments),
	true
};

static import_class_argument dialogue_import_arguments[] =
{
	{ _import_argument_relative_directory, "root directory", NULL, NULL }
};

static import_class dialogue_import_import_class =
{
	"dialogue import",
	IMPORT_CLASS_PROC(import_dialogue),
	dialogue_import_arguments,
	NUMBEROF(dialogue_import_arguments),
	false
};

static import_class_argument mission_dialogue_import_arguments[] =
{
	{ _import_argument_relative_directory, "root directory", NULL, NULL }
};

static import_class mission_dialogue_import_import_class =
{
	"mission dialogue import",
	IMPORT_CLASS_PROC(import_mission_dialogue),
	mission_dialogue_import_arguments,
	NUMBEROF(mission_dialogue_import_arguments),
	false
};

static import_class_argument dialogue_globals_import_arguments[] =
{
	{ _import_argument_none }
};

static import_class dialogue_globals_import_import_class =
{
	"dialogue globals import",
	IMPORT_CLASS_PROC(dialogue_globals_import),
	dialogue_globals_import_arguments,
	0,
	false
};

static import_class_argument fix_model_materials_arguments[] =
{
	{ _import_argument_relative_directory, "root directory", NULL, NULL },
	{ _import_argument_string, "material name", NULL, NULL }
};

static import_class fix_model_materials_import_class =
{
	"fix_model_materials",
	IMPORT_CLASS_PROC(fix_model_materials),
	fix_model_materials_arguments,
	NUMBEROF(fix_model_materials_arguments),
	false
};

static import_class_argument import_levels_arguments[] =
{
	{ _import_argument_none }
};

static import_class import_levels_import_class =
{
	"import levels",
	IMPORT_CLASS_PROC(import_levels),
	import_levels_arguments,
	0,
	false
};

static import_class_argument upload_crash_files_arguments[] =
{
	{ _import_argument_none }
};

static import_class upload_crash_files_import_class =
{
	"upload crash files",
	IMPORT_CLASS_PROC(upload_crash_files),
	upload_crash_files_arguments,
	0,
	false
};

static import_class_argument minidump_inject_memory_streams_arguments[] =
{
	{ _import_argument_string, "minidump file", NULL, NULL },
	{ _import_argument_string, "stream file", NULL, NULL }
};

static import_class minidump_inject_memory_streams_import_class =
{
	"minidump inject memory streams",
	IMPORT_CLASS_PROC(minidump_inject_memory_streams),
	minidump_inject_memory_streams_arguments,
	NUMBEROF(minidump_inject_memory_streams_arguments),
	true
};

static import_class_argument create_network_configuration_file_arguments[] =
{
	{ _import_argument_none }
};

static import_class create_network_configuration_file_import_class =
{
	"create network configuration file",
	IMPORT_CLASS_PROC(create_network_configuration_file),
	create_network_configuration_file_arguments,
	0,
	false
};

static import_class_argument create_network_hopper_file_arguments[] =
{
	{ _import_argument_none }
};

static import_class create_network_hopper_file_import_class =
{
	"create network hopper file",
	IMPORT_CLASS_PROC(create_network_hopper_file),
	create_network_hopper_file_arguments,
	0,
	false
};

static import_class_argument create_message_of_the_day_file_arguments[] =
{
	{ _import_argument_none }
};

static import_class create_message_of_the_day_file_import_class =
{
	"create message of the day file",
	IMPORT_CLASS_PROC(create_message_of_the_day_file),
	create_message_of_the_day_file_arguments,
	0,
	false
};

static import_class_argument create_bungienet_user_file_arguments[] =
{
	{ _import_argument_unused8, "user role", NULL, NULL }
};

static import_class create_bungienet_user_file_import_class =
{
	"create bungienet user file",
	IMPORT_CLASS_PROC(create_bungienet_user_file),
	create_bungienet_user_file_arguments,
	NUMBEROF(create_bungienet_user_file_arguments),
	false
};

static import_class_argument test_player_configuration_cache_arguments[] =
{
	{ _import_argument_none }
};

static import_class test_player_configuration_cache_import_class =
{
	"test player configuration cache",
	IMPORT_CLASS_PROC(test_player_configuration_cache),
	test_player_configuration_cache_arguments,
	0,
	false
};

static import_class_argument create_variant_arguments[] =
{
	{ _import_argument_string, "game variant type", NULL, NULL },
	{ _import_argument_string, "game variant description", NULL, NULL },
	{ _import_argument_string, "description file", NULL, NULL },
	{ _import_argument_string, "output variant file", NULL, NULL }
};

static import_class create_variant_import_class =
{
	"create variant",
	IMPORT_CLASS_PROC(create_variant),
	create_variant_arguments,
	NUMBEROF(create_variant_arguments),
	false
};

static import_class_argument create_scenario_patch_file_arguments[] =
{
	{ _import_argument_tag_file, "scenario", "*.scenario", NULL }
};

static import_class create_scenario_patch_file_import_class =
{
	"create scenario patch file",
	IMPORT_CLASS_PROC(create_scenario_patch_file),
	create_scenario_patch_file_arguments,
	NUMBEROF(create_scenario_patch_file_arguments),
	false
};

static import_class const *import_classes[] =
{
	&render_import_class,
	&render_verbose_import_class,
	&render_accurate_import_class,
	&render_overwrite_import_class,
	&render_prt_import_class,
	&extract_render_data_import_class,
	&import_decorator_set_import_class,
	&import_particle_model_import_class,
	&collision_import_class,
	&old_physics_import_class,
	&physics_import_class,
	&model_animation_reset_compression_import_class,
	&model_animations_import_class,
	&model_animations_uncompressed_import_class,
	&model_animations_reset_import_class,
	&model_animations_verbose_import_class,
	&fp_model_animations_import_class,
	&fp_model_animations_uncompressed_import_class,
	&fp_model_animations_reset_import_class,
	&fp_model_animations_verbose_import_class,
	&model_animation_status_import_class,
	&model_animation_count_import_class,
	&reimport_model_animations_import_class,
	&structure_from_jms_import_class,
	&structure_verbose_from_jms_import_class,
	&structure_compatible_from_jms_import_class,
	&structure_import_class,
	&structure_verbose_import_class,
	&structure_overwrite_import_class,
	&structure_compatible_import_class,
	&structure_new_import_class,
	&structure_verbose_new_import_class,
	&structure_new_from_ass_import_class,
	&structure_new_verbose_from_ass_import_class,
	&structure_plane_debug_generate_import_class,
	&structure_plane_debug_import_class,
	&lightmaps_import_class,
	&lightprobes_import_class,
	&lightmaps_debug_import_class,
	&lightmap_slave_import_class,
	&lightmap_merge_import_class,
	&lightmap_rendermodel_import_class,
	&bitmaps_import_class,
	&bitmaps_with_type_import_class,
	&bitmaps_debug_import_class,
	&plate_import_class,
	&plate_raw_import_class,
	&build_trace_map_import_class,
	&build_quadratic_map_import_class,
	&build_plasma_control_map_import_class,
	&build_noise_map_import_class,
	&build_convolution_map_import_class,
	&build_gradient_map_import_class,
	&monitor_bitmaps_import_class,
	&new_strings_import_class,
	&windows_font_import_class,
	&unicodedata_import_class,
	&sound_single_import_class,
	&sounds_one_shot_import_class,
	&sounds_single_layer_import_class,
	&sounds_single_mixed_import_class,
	&sound_multi_layer_import_class,
	&sound_looping_import_class,
	&sound_looping_scenery_import_class,
	&sounds_music_import_class,
	&reimport_sounds_import_class,
	&count_sound_tags_import_class,
	&count_class_sounds_import_class,
	&count_all_class_sounds_import_class,
	&camera_track_import_class,
	&generate_unit_sphere_dictionary_import_class,
	&vertex_shaders_import_class,
	&xsync_import_class,
	&xsync_clean_import_class,
	&xsync_misc_import_class,
	&xsync_list_import_class,
	&xsync_list_only_newer_import_class,
	&xsync_magic_import_class,
	&xsync_track_debug_import_class,
	&xsync_recache_failed_tags_import_class,
	&build_cache_file_import_class,
	&build_cache_file_sync_import_class,
	&build_cache_file_run_import_class,
	&build_cache_file_language_import_class,
	&build_cache_file_language_version_import_class,
	&version_import_class,
	&fix_tags_import_class,
	&dump_tag_table_import_class,
	&object_dump_analyze_import_class,
	&reprocess_tag_files_import_class,
	&strip_tag_files_import_class,
	&strip_single_tag_file_import_class,
	&verify_tag_files_import_class,
	&structure_analyze_import_class,
	&import_damage_table_import_class,
	&tag_file_report_import_class,
	&bulk_render_import_class,
	&bulk_physics_import_class,
	&bulk_collision_import_class,
	&bulk_import_model_folder_import_class,
	&bulk_import_scenery_folder_import_class,
	&bulk_import_crates_folder_import_class,
	&bulk_import_models_import_class,
	&bulk_import_scenery_import_class,
	&bulk_import_crates_import_class,
	&write_xml_data_mine_data_import_class,
	&data_mine_daemon_import_class,
	&write_data_mine_data_from_xml_import_class,
	&lightmap_farm_import_class,
	&lightmap_farm_update_sql_import_class,
	&extract_lpc_data_import_class,
	&monitor_models_import_class,
	&monitor_structures_import_class,
	&process_sounds_import_class,
	&set_sound_class_import_class,
	&dump_binary_import_class,
	&export_tag_to_xml_import_class,
	&dialogue_import_import_class,
	&mission_dialogue_import_import_class,
	&dialogue_globals_import_import_class,
	&fix_model_materials_import_class,
	&import_levels_import_class,
	&dump_tiff_to_header_import_class,
	&upload_crash_files_import_class,
	&minidump_inject_memory_streams_import_class,
	&video_from_bitmaps_import_class,
	&scenario_analyze_import_class,
	&verify_tag_load_import_class,
	&convert_tiled_tiff_import_class,
	&export_windows_font_import_class,
	&progress_quest_import_class,
	&analyze_tag_file_index_import_class,
	&create_network_hopper_file_import_class,
	&create_network_configuration_file_import_class,
	&create_message_of_the_day_file_import_class,
	&create_bungienet_user_file_import_class,
	&test_player_configuration_cache_import_class,
	&create_variant_import_class,
	&dump_tag_file_index_import_class,
	&rebuild_structure_audibility_import_class,
	&create_scenario_patch_file_import_class,
	&reimport_sounds_single_import_class
};

#endif // __IMPORT_CLASSES_H__
