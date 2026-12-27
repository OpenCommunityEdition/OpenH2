#ifndef __IMPORT_CLASSES_H__
#define __IMPORT_CLASSES_H__
#pragma once

/* ---------- headers */

#include "tool/import_class.h"
#include "sound/sound_definitions.h"

/* ---------- macros */

// only tool has the procedures; the other programs just need to know the verbs and their arguments
#ifndef IMPORT_CLASS_PROC
#define IMPORT_CLASS_PROC(proc) NULL
#endif

#define NUMBER_OF_IMPORT_CLASSES NUMBEROF(import_classes)

/* ---------- globals */

char const *k_import_render_model_explanation = "Directory containing the '\\render' directory you wish to import from";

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

char const *k_extract_render_model_data_explanation = "Directory containing the *.render_model tag you wish to extract JMS files from";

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

char const *k_import_collision_model_and_physics_explanation = "Directory containing the '\\collision' directory you wish to import from";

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
	IMPORT_CLASS_PROC(import_physics_argv),
	old_physics_arguments,
	NUMBEROF(old_physics_arguments),
	false
};

char const *k_import_physics_model_explanation = "Directory containing the '\\physics' directory you wish to import from";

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

char const *import_animations_explanation = "Directory containing the '\\animations' directory you wish to import from";

static import_class_argument animations_arguments[] =
{
	{ _import_argument_source_directory, "source directory", "animations", import_animations_explanation }
};

static import_class animations_import_class =
{
	"animations",
	IMPORT_CLASS_PROC(import_animations),
	animations_arguments,
	NUMBEROF(animations_arguments),
	false
};

char const *import_animations_uncompressed_explanation = "Directory containing the '\\animations' directory you wish to import from";

static import_class_argument animations_uncompressed_arguments[] =
{
	{ _import_argument_source_directory, "source directory", "animations", import_animations_uncompressed_explanation }
};

static import_class animations_uncompressed_import_class =
{
	"animations uncompressed",
	IMPORT_CLASS_PROC(import_animations_uncompressed),
	animations_uncompressed_arguments,
	NUMBEROF(animations_uncompressed_arguments),
	false
};

char const *export_animations_explanation = "Directory containing the '\\animations' directory you wish to export into";

static import_class_argument animations_export_arguments[] =
{
	{ _import_argument_source_directory, "source directory", "animations", export_animations_explanation }
};

static import_class animations_export_import_class =
{
	"animations export",
	IMPORT_CLASS_PROC(export_animations),
	animations_export_arguments,
	NUMBEROF(animations_export_arguments),
	false
};

char const *target_animations_explanation = "Directory containing the '\\animations' directory you wish to export into and the \\models directory that you want to target";

static import_class_argument animations_target_arguments[] =
{
	{ _import_argument_source_directory, "source directory", "animations", export_animations_explanation },
	{ _import_argument_source_directory, "target directory", "animations", target_animations_explanation }
};

static import_class animations_target_import_class =
{
	"animations target",
	IMPORT_CLASS_PROC(target_animations),
	animations_target_arguments,
	NUMBEROF(animations_target_arguments),
	false
};

char const *import_structure_jms_explanation = "JMS file you wish to create a structure from";

char const *import_structure_jms_file_definition = "*.jms|*\\structure\\*.jms|Structure jms files must reside in a 'structure' sub-directory, for example, 'foo\\structure\\bar.jms'";

static import_class_argument structure_from_jms_arguments[] =
{
	{ _import_argument_data_file, "jms file", import_structure_jms_file_definition, import_structure_jms_explanation }
};

static import_class structure_from_jms_import_class =
{
	"structure from jms",
	IMPORT_CLASS_PROC(import_structure_from_jms),
	structure_from_jms_arguments,
	NUMBEROF(structure_from_jms_arguments),
	true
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
	true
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
	true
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
	true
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
	true
};

static import_class_argument structure_old_portals_arguments[] =
{
	{ _import_argument_relative_directory, "scenario directory", NULL, NULL },
	{ _import_argument_string, "bsp name", NULL, NULL }
};

static import_class structure_old_portals_import_class =
{
	"~structure old portals",
	IMPORT_CLASS_PROC(import_structure_old_portals),
	structure_old_portals_arguments,
	NUMBEROF(structure_old_portals_arguments),
	true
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
	true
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
	true
};

static import_class_argument lightmaps_arguments[] =
{
	{ _import_argument_relative_directory, "scenario directory", NULL, NULL },
	{ _import_argument_string, "bsp name", NULL, NULL },
	{ _import_argument_string, "quality setting", NULL, NULL }
};

static import_class lightmaps_import_class =
{
	"lightmaps",
	IMPORT_CLASS_PROC(generate_lightmaps),
	lightmaps_arguments,
	NUMBEROF(lightmaps_arguments),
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

char const *import_bitmaps_explanation = "Directory containing the TIFF files you wish to import";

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
	{ _import_argument_options, "type", "2dtextures|3dtextures|cubemaps|sprites|interface" }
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
	true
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

char const *import_text_explanation = "Directory containing the text files you wish to import";

static import_class_argument unicode_strings_arguments[] =
{
	{ _import_argument_source_directory, "source directory", NULL, import_text_explanation }
};

static import_class unicode_strings_import_class =
{
	"unicode strings",
	IMPORT_CLASS_PROC(import_unicode_strings),
	unicode_strings_arguments,
	NUMBEROF(unicode_strings_arguments),
	true
};

static import_class_argument windows_font_arguments[] =
{
	{ _import_argument_font_file, "font file", NULL, NULL }
};

static import_class windows_font_import_class =
{
	"windows font",
	IMPORT_CLASS_PROC(import_windows_font),
	windows_font_arguments,
	NUMBEROF(windows_font_arguments),
	false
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

static import_class_argument create_vector_palette_arguments[] =
{
	{ _import_argument_none }
};

static import_class create_vector_palette_import_class =
{
	"create vector palette",
	IMPORT_CLASS_PROC(generate_vector_palette),
	create_vector_palette_arguments,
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
	true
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
	true
};

static import_class_argument xsync_robust_arguments[] =
{
	{ _import_argument_none }
};

static import_class xsync_robust_import_class =
{
	"xsync robust",
	IMPORT_CLASS_PROC(xsync_robust),
	xsync_robust_arguments,
	0,
	true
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
	true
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
	true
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
	IMPORT_CLASS_PROC(strip_tag_files),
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

static import_class_argument synchronize_environment_objects_arguments[] =
{
	{ _import_argument_tag_file, "scenario", "*.scenario", NULL },
	{ _import_argument_tag_file, "scenario_structure_bsp", "*.scenario_structure_bsp", NULL }
};

static import_class synchronize_environment_objects_import_class =
{
	"synchronize environment objects",
	IMPORT_CLASS_PROC(synchronize_environment_objects),
	synchronize_environment_objects_arguments,
	NUMBEROF(synchronize_environment_objects_arguments),
	false
};

static import_class const *import_classes[] =
{
	&render_import_class,
	&render_verbose_import_class,
	&render_accurate_import_class,
	&render_overwrite_import_class,
	&extract_render_data_import_class,
	&collision_import_class,
	&old_physics_import_class,
	&physics_import_class,
	&animations_import_class,
	&animations_uncompressed_import_class,
	&animations_export_import_class,
	&animations_target_import_class,
	&structure_from_jms_import_class,
	&structure_verbose_from_jms_import_class,
	&structure_compatible_from_jms_import_class,
	&structure_import_class,
	&structure_verbose_import_class,
	&structure_old_portals_import_class,
	&structure_overwrite_import_class,
	&structure_compatible_import_class,
	&lightmaps_import_class,
	&bitmaps_import_class,
	&bitmaps_with_type_import_class,
	&bitmaps_debug_import_class,
	&monitor_bitmaps_import_class,
	&unicode_strings_import_class,
	&windows_font_import_class,
	&sounds_one_shot_import_class,
	&sounds_single_layer_import_class,
	&sounds_single_mixed_import_class,
	&sound_multi_layer_import_class,
	&sound_looping_import_class,
	&reimport_sounds_import_class,
	&count_sound_tags_import_class,
	&count_class_sounds_import_class,
	&camera_track_import_class,
	&vertex_shaders_import_class,
	&xsync_import_class,
	&xsync_clean_import_class,
	&xsync_robust_import_class,
	&xsync_misc_import_class,
	&build_cache_file_import_class,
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
	&synchronize_environment_objects_import_class,
	&tag_file_report_import_class
};

#endif // __IMPORT_CLASSES_H__
