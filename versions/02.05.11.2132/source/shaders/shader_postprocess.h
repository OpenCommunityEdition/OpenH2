#ifndef __SHADER_POSTPROCESS_H__
#define __SHADER_POSTPROCESS_H__
#pragma once

/* ---------- forward declarations */

struct s_shader_template_definition;
struct tag_block;

/* ---------- prototypes */

bool shader_postprocess_build(tag_block const *shader_parameters, s_shader_template_definition const *shader_template, tag_block *lighting_models, tag_block *lighting_model_indices);
bool shader_pass_postprocess_build_runtime_implementations(long shader_pass_index);

#endif // __SHADER_POSTPROCESS_H__
