#ifndef __SHADER_POSTPROCESS_DEFINITIONS_H__
#define __SHADER_POSTPROCESS_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "render/render_layers.h"
#include "math/real_math_types.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	k_maximum_overlays_per_shader_postprocess_implementation = 16,
	k_maximum_vs_registers_per_shader_postprocess_implementation = 16,
	k_maximum_ps_registers_per_shader_postprocess_implementation = 18,
	k_maximum_states_per_shader_postprocess_implementation = 128,
	k_maximum_passes_per_shader_layer = 16
};

/* s_shader_postprocess_texture.flags, the low ones come from s_shader_pass_parameter */
enum
{
	_shader_postprocess_texture_no_mipmap_lod_bit = 0
};

/* ---------- forward declarations */

#ifdef TAG_BUILD
struct tag_block_definition;
#endif

/* ---------- types */

/* What a shader draws with one of the global lighting models. */
struct s_shader_postprocess_global_lighting_model
{
	word lighting_model;
	byte pad2[10];

	/* s_shader_postprocess_layer */
	tag_block layers;
};

struct s_shader_postprocess_layer
{
	/* s_shader_postprocess_pass */
	tag_block passes;
};

struct s_shader_postprocess_pass
{
	tag_reference shader_pass;

	/* s_shader_postprocess_implementation */
	tag_block implementations;
};

/* A constant, and the parameters of the shader that change it. */
struct s_shader_postprocess_vs_constant
{
	byte register_bank;
	char register_index;

	/* into the constants of the pass */
	byte data_index;

	byte pad3;
	real_vector4d value;

	/* s_shader_postprocess_overlay */
	tag_block overlays;
};

struct s_shader_postprocess_ps_constant
{
	/* the combiner stage, 8 is the final combiner */
	byte stage_index;
	char register_index;
	byte data_index;
	byte pad3;
	pixel32 value;

	/* s_shader_postprocess_overlay */
	tag_block overlays;
};

/* A state of the pass that a parameter changes. */
struct s_shader_postprocess_state
{
	char parameter_index;
	byte extern_index;
	byte state_index;
	byte pad3;
};

struct s_shader_postprocess_texture
{
	tag_reference bitmap;
	word bitmap_index;
	word texture_extern;
	word flags;
	word pad16;
	tag_block states;                             /* s_shader_postprocess_state */
};

/* An animated parameter if there is no extern. */
struct s_shader_postprocess_overlay
{
	char parameter_index;
	byte extern_index;
	byte component_mask;
	byte pad3;
};

struct s_shader_postprocess_implementation
{
	tag_block vertex_shader_constants;            /* s_shader_postprocess_vs_constant */
	tag_block pixel_shader_constants;             /* s_shader_postprocess_ps_constant */
	tag_block textures;                           /* s_shader_postprocess_texture */
	tag_block override_states;                    /* s_shader_postprocess_state */
};

struct s_shader_pass_postprocess_vs_Vn_constant
{
	char register_index;
	byte data_index;
};

struct s_shader_pass_postprocess_vs_Cn_constant
{
	char register_index;
	byte data_index;
	byte count;
	byte pad3;
};

struct s_shader_pass_postprocess_state
{
	word state;
	short texture_stage;
	unsigned long value;
};

struct s_shader_pass_postprocess_implementation
{
	byte pad0[16];
	word pixel_shader_type;
	word pad12;
	unsigned long pixel_shader[60];               /* XBOX_D3DPixelShaderDef */
	tag_block vs_Vn_constants;                    /* s_shader_pass_postprocess_vs_Vn_constant */
	tag_block vs_Cn_constants;                    /* s_shader_pass_postprocess_vs_Cn_constant */
	tag_block vs_constants;                       /* real_vector4d */
	char bitmap_types[4];
	word texture_count;
	word pad12e;
	tag_block states;                             /* s_shader_pass_postprocess_state */
};

/* ---------- globals */

#ifdef TAG_BUILD
extern tag_block_definition global_shader_postprocess_global_lighting_block;
extern tag_block_definition global_shader_postprocess_global_lighting_lookup_block;
extern tag_block_definition global_shader_pass_postprocess_implementation_block;
#endif

#endif // __SHADER_POSTPROCESS_DEFINITIONS_H__
