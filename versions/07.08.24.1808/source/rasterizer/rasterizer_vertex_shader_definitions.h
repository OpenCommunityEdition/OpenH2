#ifndef __RASTERIZER_VERTEX_SHADER_DEFINITIONS_H__
#define __RASTERIZER_VERTEX_SHADER_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "tag_files/tag_groups.h"

/* ---------- forward declarations */

struct IDirect3DVertexShader9;

/* ---------- macros */

#define VERTEX_SHADER_DEFINITION_TAG 'vrtx'

/* ---------- constants */

#ifdef TAG_BUILD
enum e_vertex_shader_platform
{
	_vertex_shader_platform_pc = 0,
	_vertex_shader_platform_xbox,
	k_vertex_shader_platform_count
};
#endif

/* ---------- classes */

class c_vertex_shader_classification
{
public:
#ifdef TAG_BUILD
	enum
	{
		k_maximum_vertex_shader_size = 8192
	};

	void set_shader(void const *shader, unsigned long size_in_bytes, char const *code, long code_size);
	void clear(void);

#endif
	void create_handle(void);

	IDirect3DVertexShader9 *get_handle(void)
	{
		if (!m_handle)
		{
			create_handle();
			match_assert("e:\\h2v\\main\\source\\rasterizer\\rasterizer_vertex_shader_definitions.h", 178, m_handle);
		}

		return m_handle;
	}

	unsigned long const *get_compiled_shader(void) const
	{
		return (unsigned long const *)tag_data_get_address(&m_compiled_shader);
	}

	unsigned long get_instruction_count(void) const
	{
		return m_compiled_shader.size >> 4;
	}

	/* the shaders of 2007 do not list their attributes any more; for code that is not converted yet */
	long get_attribute_register_index(long attribute) const
	{
		return NONE;
	}

	IDirect3DVertexShader9 *m_handle; // NULL until it is needed
	tag_data m_compiled_shader;
	tag_data m_code; // the source, which only the tag files have
};

class c_vertex_shader_definition
{
public:
	enum
	{
		k_vertex_shader_classification_count = 12
	};

#ifdef TAG_BUILD
	void set_classification_count(unsigned long count);
#endif
	static void dispose_handles(void);

	static c_vertex_shader_definition const *get(long definition_index)
	{
		return (c_vertex_shader_definition const *)tag_get(VERTEX_SHADER_DEFINITION_TAG, definition_index);
	}

	unsigned long get_classification_count(void) const
	{
		return m_classifications.count;
	}

	c_vertex_shader_classification *get_classification(unsigned long classification_index) const
	{
		return TAG_BLOCK_GET_ELEMENT(&m_classifications, classification_index, c_vertex_shader_classification);
	}

	bool get_classification_exists(unsigned long classification_index) const
	{
		return classification_index < m_classifications.count && get_classification(classification_index)->get_instruction_count() > 0;
	}

#ifdef TAG_BUILD
	void clear_output_swizzles(void)
	{
		m_output_swizzles = 0;
	}

	void add_output_swizzle(long first_component, long component)
	{
		long bit = first_component + component;

		m_output_swizzles |= FLAG(bit);
	}

	static c_vertex_shader_definition *get_for_editing(long definition_index)
	{
		return (c_vertex_shader_definition *)tag_get(VERTEX_SHADER_DEFINITION_TAG, definition_index);
	}

	void set_platform(word platform)
	{
		match_assert("e:\\h2v\\main\\source\\rasterizer\\rasterizer_vertex_shader_definitions.h", 233, platform<k_vertex_shader_platform_count);

		m_platform = platform;
	}
#endif

private:
	word m_platform;
	byte unknown2[2];
	tag_block m_classifications;
	long m_output_swizzles;
};

/* ---------- prototypes */

IDirect3DVertexShader9 *rasterizer_create_vertex_shader(unsigned long const *tokens);

#endif // __RASTERIZER_VERTEX_SHADER_DEFINITIONS_H__
