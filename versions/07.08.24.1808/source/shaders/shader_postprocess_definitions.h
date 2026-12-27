#ifndef __SHADER_POSTPROCESS_DEFINITIONS_H__
#define __SHADER_POSTPROCESS_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "shaders/shader_definitions.h"
#include "cseries/cseries_errors.h"

/* ---------- constants */

#define SHADER_POSTPROCESS_DEFINITIONS_H "e:\\h2v\\main\\source\\shaders\\shader_postprocess_definitions.h"

/* What a constant that the game supplies depends on. */
enum e_shader_extern_dependency
{
	_shader_extern_dependency_shader = 0,
	_shader_extern_dependency_object,
	_shader_extern_dependency_light,
	_shader_extern_dependency_object_lighting,
	_shader_extern_dependency_view,
	k_shader_extern_dependency_count
};

enum e_shader_extern_type
{
	_shader_extern_type_none = 0,
	_shader_extern_type_value,
	_shader_extern_type_color,
	_shader_extern_type_switch,
	k_shader_extern_type_count
};

enum
{
	k_shader_value_extern_count = 43,
	k_shader_color_extern_count = 42,
	k_shader_switch_extern_count = 8
};

/* ---------- forward declarations */

struct s_shader_postprocess_definition_new;
struct s_shader_pass_postprocess_implementation_new;

/* ---------- prototypes */

#ifdef TAG_BUILD
bool shader_postprocess(long shader_index, tag_block const *shader_parameters, long shader_template_index, tag_block const *postprocess_properties, tag_block *postprocess_definition);
#endif

void shader_initialize_for_game(void);
s_shader_postprocess_definition_new const *shader_postprocess_definition_get(long definition_index);
__forceinline long shader_get_pass_count(long shader_index, long level_of_detail, long render_layer);

/* ---------- globals */

/* Bit vectors of the externs that change with each dependency. */
extern unsigned long k_object_color_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count)];
extern unsigned long k_light_color_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count)];
extern unsigned long k_object_lighting_color_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count)];
extern unsigned long k_view_color_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count)];
extern unsigned long k_shader_color_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count)];

/* The color externs that are vectors. */
extern unsigned long k_vector_colors[BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count)];

extern unsigned long k_object_value_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count)];
extern unsigned long k_light_value_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count)];
extern unsigned long k_object_lighting_value_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count)];
extern unsigned long k_view_value_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count)];
extern unsigned long k_shader_value_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count)];
extern unsigned long k_object_switch_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count)];
extern unsigned long k_light_switch_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count)];
extern unsigned long k_object_lighting_switch_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count)];
extern unsigned long k_view_switch_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count)];
extern unsigned long k_shader_switch_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count)];

/* ---------- inline code */

__forceinline s_shader_template_postprocess_definition_new const *shader_template_postprocess_definition_from_shader(long shader_index)
{
	s_shader_postprocess_definition_new const *postprocess_definition = shader_postprocess_definition_get(shader_index);
	s_shader_template_definition const *shader_template = (s_shader_template_definition const *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, postprocess_definition->shader_template_index);

	return TAG_BLOCK_GET_ELEMENT(&shader_template->postprocess_definition, 0, s_shader_template_postprocess_definition_new);
}

__forceinline unsigned long shader_get_available_layers(long shader_index, long level_of_detail)
{
	s_shader_template_postprocess_definition_new const *template_definition = shader_template_postprocess_definition_from_shader(shader_index);
	s_shader_template_postprocess_level_of_detail_new const *level_of_detail_definition = template_definition->get_level_of_detail(level_of_detail);

	return level_of_detail_definition->available_layer_flags;
}

__forceinline s_shader_pass_postprocess_implementation_new const *shader_get_pass_implementation(long shader_index, long level_of_detail, long render_layer, long pass, long implementation_index)
{
	s_shader_template_postprocess_definition_new const *shader_template_definition = shader_template_postprocess_definition_from_shader(shader_index);
	s_shader_template_postprocess_level_of_detail_new const *template_lod = shader_template_definition->get_level_of_detail(level_of_detail);

	match_assert(SHADER_POSTPROCESS_DEFINITIONS_H, 1061, render_layer>=0 && render_layer<template_lod->layers.count);

	s_tag_block_index const *template_layer = shader_template_definition->get_layer(template_lod->layers.start_index + render_layer);

	match_assert(SHADER_POSTPROCESS_DEFINITIONS_H, 1063, pass>=0 && pass<template_layer->count);

	s_shader_template_postprocess_pass_new const *template_pass = shader_template_definition->get_pass(template_layer->start_index + pass);
	s_shader_pass_definition const *shader_pass = (s_shader_pass_definition const *)tag_get(SHADER_PASS_DEFINITION_TAG, template_pass->pass.index);
	s_shader_pass_postprocess_definition_new const *pass_definition = TAG_BLOCK_GET_ELEMENT(&shader_pass->postprocess_definition, 0, s_shader_pass_postprocess_definition_new);

	return pass_definition->get_implementation(implementation_index);
}

/* the name is made up */
__forceinline s_shader_pass_postprocess_definition_new const *shader_get_pass_postprocess_definition(long shader_index, long level_of_detail, long render_layer, long pass)
{
	s_shader_template_postprocess_definition_new const *shader_template_definition = shader_template_postprocess_definition_from_shader(shader_index);
	s_shader_template_postprocess_level_of_detail_new const *template_lod = shader_template_definition->get_level_of_detail(level_of_detail);

	match_assert(SHADER_POSTPROCESS_DEFINITIONS_H, 1079, render_layer>=0 && render_layer<template_lod->layers.count);

	s_tag_block_index const *template_layer = shader_template_definition->get_layer(template_lod->layers.start_index + render_layer);

	match_assert(SHADER_POSTPROCESS_DEFINITIONS_H, 1081, pass>=0 && pass<template_layer->count);

	s_shader_template_postprocess_pass_new const *template_pass = shader_template_definition->get_pass(template_layer->start_index + pass);
	s_shader_pass_definition const *shader_pass = (s_shader_pass_definition const *)tag_get(SHADER_PASS_DEFINITION_TAG, template_pass->pass.index);

	return TAG_BLOCK_GET_ELEMENT(&shader_pass->postprocess_definition, 0, s_shader_pass_postprocess_definition_new);
}

__forceinline long shader_get_pass_definition_index(long shader_index, long level_of_detail, long render_layer, long pass)
{
	s_shader_template_postprocess_definition_new const *shader_template_definition = shader_template_postprocess_definition_from_shader(shader_index);
	s_shader_template_postprocess_level_of_detail_new const *template_lod = shader_template_definition->get_level_of_detail(level_of_detail);

	match_assert(SHADER_POSTPROCESS_DEFINITIONS_H, 1096, render_layer>=0 && render_layer<template_lod->layers.count);

	s_tag_block_index const *template_layer = shader_template_definition->get_layer(template_lod->layers.start_index + render_layer);

	match_assert(SHADER_POSTPROCESS_DEFINITIONS_H, 1098, pass>=0 && pass<template_layer->count);

	s_shader_template_postprocess_pass_new const *template_pass = shader_template_definition->get_pass(template_layer->start_index + pass);

	return template_pass->pass.index;
}

__forceinline long shader_get_level_of_detail_count(long shader_index)
{
	s_shader_template_postprocess_definition_new const *template_definition = shader_template_postprocess_definition_from_shader(shader_index);

	return template_definition->levels_of_detail.count;
}

__forceinline s_shader_template_postprocess_level_of_detail_new const *shader_get_level_of_detail(long shader_index, long level_of_detail)
{
	s_shader_template_postprocess_definition_new const *template_definition = shader_template_postprocess_definition_from_shader(shader_index);

	return template_definition->get_level_of_detail(level_of_detail);
}

/* ---------- inline functions */

__forceinline long shader_get_pass_count(long shader_index, long level_of_detail, long render_layer)
{
	s_shader_template_postprocess_definition_new const *template_postprocess= shader_template_postprocess_definition_from_shader(shader_index);
	s_shader_template_postprocess_level_of_detail_new const *template_lod= template_postprocess->get_level_of_detail(level_of_detail);

	match_assert(SHADER_POSTPROCESS_DEFINITIONS_H, 1120, render_layer>=0 && render_layer<template_lod->layers.count);

	return template_postprocess->get_layer(template_lod->layers.start_index + render_layer)->count;
}

#endif // __SHADER_POSTPROCESS_DEFINITIONS_H__
