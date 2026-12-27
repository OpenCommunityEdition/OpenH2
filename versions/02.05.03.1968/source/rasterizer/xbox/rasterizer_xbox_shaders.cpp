/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "rasterizer/xbox/rasterizer_xbox_shaders.h"
#include "math/real_math.h"
#include "shaders/shader_definitions.h"
#include "tag_files/tag_group_tags.h"

/* ---------- public code */

bool rasterizer_shader_draw_geometry(long shader_index, long shader_pass_index, bool transparent, long primitive_type, long vertex_count, real_vector2d const *texture_scale, word const *indices, long index_count)
{
	bool result = false;

	if (shader_index != NONE)
	{
		s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_index);
		result = rasterizer_shader_draw(shader_index, &shader->parameters, shader->shader_template.index, shader_pass_index, transparent, primitive_type, vertex_count, texture_scale, indices, index_count);
	}

	return result;
}

bool rasterizer_shader_draw(long shader_index, tag_block const *shader_parameter_block, long shader_template_index, long shader_pass_index, bool transparent, long primitive_type, long vertex_count, real_vector2d const *texture_scale, word const *indices, long index_count)
{
	bool result = false;

	return result;
}
