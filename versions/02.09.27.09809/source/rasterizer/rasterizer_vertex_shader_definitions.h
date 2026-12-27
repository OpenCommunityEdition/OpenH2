#ifndef __RASTERIZER_VERTEX_SHADER_DEFINITIONS_H__
#define __RASTERIZER_VERTEX_SHADER_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "tag_files/tag_groups.h"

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
		k_register_count = 16,
		k_maximum_vertex_shader_size = 2048
	};

	void delete_vertex_attributes(void);
	void add_vertex_attribute(word vertex_attribute);
	void set_shader(void const *shader, unsigned long size_in_bytes, char const *code, long code_size);
	void clear(void);

#endif
	unsigned long const *get_compiled_shader(void) const
	{
		return (unsigned long const *)m_compiled_shader.address;
	}

	unsigned long get_instruction_count(void) const
	{
		return m_compiled_shader.size >> 4;
	}

	unsigned long get_register_count(void) const
	{
		return m_vertex_attributes.count;
	}

	unsigned long get_register_attribute(unsigned long register_index) const
	{
		match_assert("..\\..\\source\\rasterizer\\rasterizer_vertex_shader_definitions.h", 119, register_index<m_vertex_attributes.count);

		return *TAG_BLOCK_GET_ELEMENT(&m_vertex_attributes, register_index, word const);
	}

	long get_attribute_register_index(long attribute) const
	{
		long register_index = NONE;

		for (long i = 0; i < m_vertex_attributes.count; i++)
		{
			if (*TAG_BLOCK_GET_ELEMENT(&m_vertex_attributes, i, word) == attribute)
			{
				register_index = i;
				break;
			}
		}

		return register_index;
	}

	long unknown0;
	tag_block m_vertex_attributes;
	tag_data m_compiled_shader;
	tag_data m_code; // the source, which only the tag files have
};

class c_vertex_shader_definition
{
public:
#ifdef TAG_BUILD
	enum
	{
		k_vertex_shader_classification_count = 12
	};

	void set_classification_count(unsigned long count);

#endif
	static c_vertex_shader_definition const *get(long definition_index)
	{
		return (c_vertex_shader_definition const *)tag_get(VERTEX_SHADER_DEFINITION_TAG, definition_index);
	}

	unsigned long get_classification_count(void) const
	{
		return m_classifications.count;
	}

	c_vertex_shader_classification const *get_classification(unsigned long classification_index) const
	{
		return TAG_BLOCK_GET_ELEMENT(&m_classifications, classification_index, c_vertex_shader_classification);
	}

	bool get_classification_exists(unsigned long classification_index) const
	{
		return classification_index < m_classifications.count && get_classification(classification_index)->get_instruction_count() > 0;
	}

#ifdef TAG_BUILD
	c_vertex_shader_classification *get_classification(unsigned long classification_index)
	{
		return TAG_BLOCK_GET_ELEMENT(&m_classifications, classification_index, c_vertex_shader_classification);
	}

	void set_platform(word platform)
	{
		match_assert("..\\..\\source\\rasterizer\\rasterizer_vertex_shader_definitions.h", 202, platform<k_vertex_shader_platform_count);

		m_platform = platform;
	}
#endif

private:
	word m_platform;
	byte unknown2[2];
	tag_block m_classifications;
};

#endif // __RASTERIZER_VERTEX_SHADER_DEFINITIONS_H__
