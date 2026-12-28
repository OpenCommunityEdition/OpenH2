#ifndef __RASTERIZER_VERTEX_SHADER_DEFINITIONS_H__
#define __RASTERIZER_VERTEX_SHADER_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "tag_files/tag_groups.h"
#ifdef OPENH2_NATIVE
/* port: verify the loaded tables before building vertex input declarations. */
#include "cache/cache_file_tag_blocks.h"
#include <stdexcept>
#endif

/* ---------- macros */

#define VERTEX_SHADER_DEFINITION_TAG 'vrtx'

/* ---------- classes */

class c_vertex_shader_classification
{
public:
	unsigned long const *get_compiled_shader(void) const
	{
		return (unsigned long const *)m_compiled_shader.address;
	}

	unsigned long get_instruction_count(void) const
	{
		return m_compiled_shader.size >> 4;
	}

#ifdef OPENH2_NATIVE
	/* port: both the attribute mask and the declaration use these register mappings. */
	void check_registers(long input_count, long attribute_count) const
	{
		if (m_vertex_attributes.count > input_count || !cache_file_tag_block_valid<word>(m_vertex_attributes))
			throw std::runtime_error("invalid vertex shader registers");
		for (long index = 0; index < m_vertex_attributes.count; index++)
		{
			if (get_register_attribute(index) >= (unsigned long)attribute_count)
				throw std::runtime_error("invalid vertex attribute");
		}
	}
#endif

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

private:
	byte unknown0[4];
	tag_block m_vertex_attributes;
	tag_data m_compiled_shader;
	byte unknown14[8];
};

class c_vertex_shader_definition
{
public:
	static c_vertex_shader_definition const *get(long definition_index)
	{
#ifdef OPENH2_NATIVE
		/* port: the tag must contain the complete classification block. */
		c_vertex_shader_definition const *definition = (c_vertex_shader_definition const *)tag_get(VERTEX_SHADER_DEFINITION_TAG, definition_index);
		if ((unsigned long)definition % alignof(c_vertex_shader_definition) ||
			global_tag_instances[DATUM_INDEX_TO_ABSOLUTE_INDEX(definition_index)].size < (long)sizeof(*definition))
			throw std::runtime_error("invalid vertex shader definition");
		return definition;
#else
		return (c_vertex_shader_definition const *)tag_get(VERTEX_SHADER_DEFINITION_TAG, definition_index);
#endif
	}

	unsigned long get_classification_count(void) const
	{
		return m_classifications.count;
	}

	c_vertex_shader_classification const *get_classification(unsigned long classification_index) const
	{
#ifdef OPENH2_NATIVE
		/* port: validate the selected classification before looking up registers. */
		if (!cache_file_tag_block_valid<c_vertex_shader_classification>(m_classifications) ||
			classification_index >= (unsigned long)m_classifications.count)
			throw std::runtime_error("invalid vertex shader classification");
#endif
		return TAG_BLOCK_GET_ELEMENT(&m_classifications, classification_index, c_vertex_shader_classification);
	}

	bool get_classification_exists(unsigned long classification_index) const
	{
		return classification_index < m_classifications.count && get_classification(classification_index)->get_instruction_count() > 0;
	}

private:
	byte unknown0[4];
	tag_block m_classifications;
};

#endif // __RASTERIZER_VERTEX_SHADER_DEFINITIONS_H__
