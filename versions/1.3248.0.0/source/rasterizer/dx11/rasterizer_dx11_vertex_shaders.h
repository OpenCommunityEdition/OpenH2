#pragma once

#include "rasterizer_dx11_context.h"
#include "tag_files/tag_groups.h"
#include "cache/cache_files.h"

#define SHADER_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\rasterizer_vertex_shader_definitions.h"
extern long g_vertex_shader_platform;
extern long g_current_vertex_shader_index;

ID3D11VertexShader *rasterizer_create_vertex_shader(unsigned long const *tokens, size_t length);

class c_vertex_shader_classification
{
public:
	void create_handle(void);
	void get_bytecode(void const **code, long *length);

	ID3D11VertexShader *get_handle(void)
	{
		if (!m_handle)
		{
			create_handle();
			match_assert(SHADER_FILE, 180, m_handle);
		}
		return m_handle;
	}

private:
	friend class c_vertex_shader_definition;
	ID3D11VertexShader *m_handle;
	tag_data m_compiled_shader;
	long m_hash;
	byte m_unknown14[4];
};

class c_vertex_shader_definition
{
public:
	static void dispose_handles(void);

	static c_vertex_shader_definition const *get(long definition_index)
	{
		return (c_vertex_shader_definition const *)tag_get('vrtx', definition_index);
	}

	unsigned long get_classification_count(void) const
	{
		return m_classifications[g_vertex_shader_platform].count;
	}

	c_vertex_shader_classification *get_classification(unsigned long classification_index) const
	{
		return TAG_BLOCK_GET_ELEMENT(&m_classifications[g_vertex_shader_platform], classification_index, c_vertex_shader_classification);
	}

private:
	tag_block m_classifications[2];
};

static_assert(sizeof(c_vertex_shader_classification) == 0x18, "Shader classification size");
