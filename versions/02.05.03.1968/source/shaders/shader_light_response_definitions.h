#ifndef __SHADER_LIGHT_RESPONSE_DEFINITIONS_H__
#define __SHADER_LIGHT_RESPONSE_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "shaders/shader_definitions.h"

/* ---------- constants */

#define SHADER_LIGHT_RESPONSE_DEFINITION_TAG 'slit'

enum
{
	k_maximum_mixers_per_shader_light_response_pass = 16,
	k_maximum_pass_references_per_shader_light_response = 16
};

/* s_shader_template_pass_reference.layer, in a light response */
enum e_shader_light_response_layer
{
	_shader_light_response_layer_accumulate = 0,
	_shader_light_response_layer_utility,
	_shader_light_response_layer_lightmap_indirect,
	_shader_light_response_layer_lightmap_diffuse,
	_shader_light_response_layer_lightmap_specular,
	k_shader_light_response_layer_count
};

/* ---------- types */

/* A light response of the time before lighting models. */
struct s_shader_light_response_definition_v1
{
	tag_block passes;                             /* s_shader_template_pass_reference */
};

struct s_shader_light_response_definition
{
	tag_block global_lighting_models;             /* s_shader_template_global_lighting_model_reference */
	tag_block dynamic_lighting_models;            /* s_shader_template_global_lighting_model_reference */
};

/* ---------- globals */

#ifdef TAG_BUILD
extern tag_reference_definition global_shader_light_response_reference;
extern tag_group shader_light_response_group;
#endif

#endif // __SHADER_LIGHT_RESPONSE_DEFINITIONS_H__
