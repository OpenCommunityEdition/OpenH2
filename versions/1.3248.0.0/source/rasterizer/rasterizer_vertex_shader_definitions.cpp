#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "tag_files/tag_groups.h"
#include "cache/cache_files.h"
#include "dx11/rasterizer_dx11_vertex_shaders.h"
#include "tag_files/tag_group_access.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\rasterizer_vertex_shader_definitions.cpp"

enum { k_maximum_cached_vertex_shaders = 2000 };

c_vertex_shader_classification *g_cached_vertex_shaders[k_maximum_cached_vertex_shaders];
long g_cached_vertex_shader_count;

void c_vertex_shader_classification::create_handle(void)
{
	match_assert(THIS_FILE, 226, m_handle == NULL);

	unsigned long const *tokens = (unsigned long const *)tag_data_get_pointer(&m_compiled_shader, 0, m_compiled_shader.size);

	m_handle = rasterizer_create_vertex_shader(tokens, m_compiled_shader.size);
	if (m_handle)
	{
		if (g_cached_vertex_shader_count >= k_maximum_cached_vertex_shaders)
		{
			error(_error_silent, "### ERROR out of room to cache vertex shaders - resources will be leaked!");
		}
		else
		{
			g_cached_vertex_shaders[g_cached_vertex_shader_count] = this;
			g_cached_vertex_shader_count++;
		}
	}
}

void c_vertex_shader_classification::get_bytecode(void const **code, long *length)
{
	*length = m_compiled_shader.size;
	*code = tag_data_get_address(&m_compiled_shader);
}
