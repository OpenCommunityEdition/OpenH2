#ifndef __RASTERIZER_PIXEL_SHADER_DEFINITIONS_H__
#define __RASTERIZER_PIXEL_SHADER_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define PIXEL_SHADER_DEFINITION_TAG 'pixl'

/* ---------- forward declarations */

struct IDirect3DPixelShader9;

/* ---------- classes */

class c_pixel_shader_definition
{
public:
	enum
	{
		k_maximum_pixel_shader_size = 4096
	};

	void set_shader(void const *code_bytes, long code_size);

private:
	IDirect3DPixelShader9 *m_handle; // the fields of the tag have four bytes of padding here; as in c_vertex_shader_classification
	tag_data m_compiled_shader;
};

#endif // __RASTERIZER_PIXEL_SHADER_DEFINITIONS_H__
