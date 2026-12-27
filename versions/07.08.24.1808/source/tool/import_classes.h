#ifndef __IMPORT_CLASSES_H__
#define __IMPORT_CLASSES_H__
#pragma once

/* ---------- headers */

#include "tool/import_class.h"

/* ---------- macros */

// only tool has the procedures; the other programs just need to know the verbs and their arguments
#ifndef IMPORT_CLASS_PROC
#define IMPORT_CLASS_PROC(proc) NULL
#endif

#define NUMBER_OF_IMPORT_CLASSES NUMBEROF(import_classes)

/* ---------- globals */

char const *import_structure_ass_file_definition = "*.ass|*\\structure\\*.ass|Structure ass files must reside in a 'structure' sub-directory, for example, 'foo\\structure\\bar.ass'";

char const *import_structure_ass_explanation = "ASS file you wish to create a structure from";

static import_class_argument structure_new_from_ass_arguments[] =
{
	{ _import_argument_data_file, L"ass file", import_structure_ass_file_definition, import_structure_ass_explanation },
	{ _import_argument_flag, L"use release" }
};

static import_class structure_new_from_ass_import_class =
{
	L"structure new from ass",
	IMPORT_CLASS_PROC(structure_new_from_ass),
	structure_new_from_ass_arguments,
	NUMBEROF(structure_new_from_ass_arguments),
	false
};

static import_class_argument structure_new_verbose_from_ass_arguments[] =
{
	{ _import_argument_data_file, L"ass file", import_structure_ass_file_definition, import_structure_ass_explanation }
};

static import_class structure_new_verbose_from_ass_import_class =
{
	L"structure new verbose from ass",
	IMPORT_CLASS_PROC(structure_new_verbose_from_ass),
	structure_new_verbose_from_ass_arguments,
	NUMBEROF(structure_new_verbose_from_ass_arguments),
	false
};

static import_class_argument structure_plane_debug_generate_arguments[] =
{
	{ _import_argument_data_file, L"ass file", import_structure_ass_file_definition, import_structure_ass_explanation }
};

static import_class structure_plane_debug_generate_import_class =
{
	L"structure plane debug generate",
	IMPORT_CLASS_PROC(structure_plane_debug_generate),
	structure_plane_debug_generate_arguments,
	NUMBEROF(structure_plane_debug_generate_arguments),
	false
};

static import_class_argument structure_plane_debug_arguments[] =
{
	{ _import_argument_data_file, L"ass file", import_structure_ass_file_definition, import_structure_ass_explanation }
};

static import_class structure_plane_debug_import_class =
{
	L"structure plane debug",
	IMPORT_CLASS_PROC(structure_plane_debug),
	structure_plane_debug_arguments,
	NUMBEROF(structure_plane_debug_arguments),
	false
};

char const *import_lightmaps_quality_settings = "checkerboard|draft_low|draft_medium|draft_high|draft_super|direct_only|low|medium|high|super";

static import_class_argument lightmaps_debug_arguments[] =
{
	{ _import_argument_tag_file, L"scenario", "*.scenario" },
	{ _import_argument_string, L"bsp name" },
	{ _import_argument_options, L"quality setting", import_lightmaps_quality_settings },
	{ _import_argument_unused8, L"begin light index" },
	{ _import_argument_unused8, L"end light index" }
};

static import_class lightmaps_debug_import_class =
{
	L"lightmaps_debug",
	IMPORT_CLASS_PROC(generate_lightmaps_debug),
	lightmaps_debug_arguments,
	NUMBEROF(lightmaps_debug_arguments),
	true
};

static import_class_argument lightmaps_arguments[] =
{
	{ _import_argument_tag_file, L"scenario", "*.scenario" },
	{ _import_argument_string, L"bsp name" },
	{ _import_argument_options, L"quality setting", import_lightmaps_quality_settings }
};

static import_class lightmaps_import_class =
{
	L"lightmaps",
	IMPORT_CLASS_PROC(generate_lightmaps),
	lightmaps_arguments,
	NUMBEROF(lightmaps_arguments),
	true
};

static import_class_argument lightprobes_arguments[] =
{
	{ _import_argument_tag_file, L"scenario", "*.scenario" },
	{ _import_argument_string, L"bsp name" },
	{ _import_argument_options, L"quality setting", import_lightmaps_quality_settings }
};

static import_class lightprobes_import_class =
{
	L"lightprobes",
	IMPORT_CLASS_PROC(generate_light_probes),
	lightprobes_arguments,
	NUMBEROF(lightprobes_arguments),
	true
};

static import_class_argument structure_analyze_arguments[] =
{
	{ _import_argument_tag_file, L"scenario_structure_bsp", "*.scenario_structure_bsp" }
};

static import_class structure_analyze_import_class =
{
	L"structure analyze",
	IMPORT_CLASS_PROC(analyze_structure_argv),
	structure_analyze_arguments,
	NUMBEROF(structure_analyze_arguments),
	true
};

char const *import_bitmaps_explanation = "Directory containing the TIFF files you wish to import";

static import_class_argument bitmaps_arguments[] =
{
	{ _import_argument_source_directory, L"source-directory", NULL, import_bitmaps_explanation }
};

static import_class bitmaps_import_class =
{
	L"bitmaps",
	IMPORT_CLASS_PROC(import_bitmaps),
	bitmaps_arguments,
	NUMBEROF(bitmaps_arguments),
	true
};

static import_class_argument bitmaps_with_type_arguments[] =
{
	{ _import_argument_source_directory, L"source-directory", NULL, import_bitmaps_explanation },
	{ _import_argument_options, L"type", "2dtextures|3dtextures|cubemaps|sprites|interface" }
};

static import_class bitmaps_with_type_import_class =
{
	L"bitmaps with type",
	IMPORT_CLASS_PROC(import_bitmaps_with_type),
	bitmaps_with_type_arguments,
	NUMBEROF(bitmaps_with_type_arguments),
	true
};

static import_class_argument bitmaps_debug_arguments[] =
{
	{ _import_argument_source_directory, L"source directory", NULL, import_bitmaps_explanation }
};

static import_class bitmaps_debug_import_class =
{
	L"bitmaps debug",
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
	L"~monitor bitmaps",
	IMPORT_CLASS_PROC(monitor_changed_bitmaps),
	monitor_bitmaps_arguments,
	0,
	false
};

static import_class_argument progress_quest_arguments[] =
{
	{ _import_argument_none }
};

static import_class progress_quest_import_class =
{
	L"progress quest",
	IMPORT_CLASS_PROC(progress_quest),
	progress_quest_arguments,
	0,
	true
};

char const *import_text_explanation = "Directory containing the text files you wish to import";

static import_class_argument new_strings_arguments[] =
{
	{ _import_argument_source_directory, L"source directory", NULL, import_text_explanation }
};

static import_class new_strings_import_class =
{
	L"new strings",
	IMPORT_CLASS_PROC(new_strings),
	new_strings_arguments,
	NUMBEROF(new_strings_arguments),
	true
};

static import_class_argument rebuild_structure_audibility_arguments[] =
{
	{ _import_argument_tag_file, L"structure", "*.scenario_structure_bsp" }
};

static import_class rebuild_structure_audibility_import_class =
{
	L"rebuild structure audibility",
	IMPORT_CLASS_PROC(rebuild_structure_audibility_argv),
	rebuild_structure_audibility_arguments,
	NUMBEROF(rebuild_structure_audibility_arguments),
	false
};

static import_class_argument build_cache_file_arguments[] =
{
	{ _import_argument_tag_file, L"scenario", "*.scenario" }
};

static import_class build_cache_file_import_class =
{
	L"build cache file",
	IMPORT_CLASS_PROC(build_cache_file_for_scenario),
	build_cache_file_arguments,
	NUMBEROF(build_cache_file_arguments),
	false
};

static import_class_argument dump_tiff_to_header_arguments[] =
{
	{ _import_argument_unused8, L"quantization factor" },
	{ _import_argument_font_file, L"tiff file" },
	{ _import_argument_string, L"constant prefix string" },
	{ _import_argument_font_file, L"output file" }
};

static import_class dump_tiff_to_header_import_class =
{
	L"dump tiff to header",
	IMPORT_CLASS_PROC(dump_tiff_to_header),
	dump_tiff_to_header_arguments,
	NUMBEROF(dump_tiff_to_header_arguments),
	true
};

static import_class_argument convert_tiled_tiff_arguments[] =
{
	{ _import_argument_font_file, L"input tiff file" },
	{ _import_argument_font_file, L"output tiff file" }
};

static import_class convert_tiled_tiff_import_class =
{
	L"convert tiled tiff",
	IMPORT_CLASS_PROC(convert_tiled_tiff),
	convert_tiled_tiff_arguments,
	NUMBEROF(convert_tiled_tiff_arguments),
	true
};

static import_class_argument scenario_analyze_arguments[] =
{
	{ _import_argument_tag_file, L"scenario", "*.scenario" },
	{ _import_argument_options, L"inspection type", "count tags|find material references|count edges" }
};

static import_class scenario_analyze_import_class =
{
	L"scenario analyze",
	IMPORT_CLASS_PROC(scenario_analyze),
	scenario_analyze_arguments,
	NUMBEROF(scenario_analyze_arguments),
	false
};

static import_class_argument monitor_structures_arguments[] =
{
	{ _import_argument_none }
};

static import_class monitor_structures_import_class =
{
	L"~monitor structures",
	IMPORT_CLASS_PROC(monitor_structures),
	monitor_structures_arguments,
	0,
	false
};

/* the only commands of 2004 that are left; the definitions of the others above are not used */
static import_class const *import_classes[] =
{
	&structure_new_from_ass_import_class,
	&structure_new_verbose_from_ass_import_class,
	&lightmaps_import_class,
	&lightprobes_import_class,
	&lightmaps_debug_import_class,
	&bitmaps_import_class,
	&new_strings_import_class,
	&build_cache_file_import_class,
	&structure_analyze_import_class,
	&scenario_analyze_import_class,
	&progress_quest_import_class,
	&rebuild_structure_audibility_import_class
};

#endif // __IMPORT_CLASSES_H__
