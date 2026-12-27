/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "memory/data.h"
#include "memory/lruv_cache.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_buffers.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"
#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\rasterizer\\xbox\\rasterizer_xbox_submit.cpp"

enum
{
	k_maximum_uploaded_shader_blocks = 8,
	k_maximum_vertex_streams = 16,
	k_maximum_submit_textures = 4
};

enum
{
	k_use_single_vertex_shader_block = false
};

/* ---------- structures */

struct s_uploaded_shader_block
{
	long shader_index;
	long start_index;
};

class c_gpu_frontend
{
public:
	c_gpu_frontend()
	{
		m_stream_inputs_dirty= false;
		m_declarations_dirty= false;
		m_submitted_stream_count= 0;
		for (long block_index= 0; block_index<k_maximum_uploaded_shader_blocks; block_index++)
		{
			s_uploaded_shader_block *block= &m_uploaded_shaders_blocks[block_index];

			block->start_index= NONE;
			block->shader_index= NONE;
		}
		clear_shader_inputs();
		clear_streams();
	}

	void delete_cached_vertex_shader_block(long block_index)
	{
		s_uploaded_shader_block *block= &m_uploaded_shaders_blocks[DATUM_INDEX_TO_ABSOLUTE_INDEX(block_index)];

		block->start_index= NONE;
		block->shader_index= NONE;
	}

private:
	long get_shader_start_index(long vertex_shader_index, bool *shader_cached);

	void clear_streams(void)
	{
		for (long stream_index= 0; stream_index<k_maximum_vertex_streams; stream_index++)
		{
			m_stream_inputs[stream_index].Offset= 0;
			m_stream_inputs[stream_index].Stride= 0;
			m_stream_inputs[stream_index].VertexBuffer= NULL;
		}
	}

	void set_stream(D3DVertexBuffer *vertex_buffer, unsigned long stride, unsigned long offset, long stream_index)
	{
		match_assert(THIS_FILE, 172, stream_index>=0 && stream_index<16);

		if (m_stream_inputs[stream_index].Stride!=stride ||
			m_stream_inputs[stream_index].VertexBuffer!=vertex_buffer ||
			m_stream_inputs[stream_index].Offset!=offset)
		{
			m_stream_inputs[stream_index].Offset= offset;
			m_stream_inputs[stream_index].Stride= stride;
			m_stream_inputs[stream_index].VertexBuffer= vertex_buffer;
			m_stream_inputs_dirty= true;
		}
	}

	void clear_shader_inputs(void)
	{
		for (long stream_index= 0; stream_index<k_maximum_vertex_streams; stream_index++)
		{
			m_shader_input_declarations[stream_index]= NULL;
		}
	}

	void build_declarations(D3DVERTEXATTRIBUTEFORMAT *attribute_format);

public:
	void set_shader_code(long vertex_shader_index)
	{
		long shader_start_index= NONE;
		bool shader_cached;

		match_assert(THIS_FILE, 296, !m_stream_inputs_dirty);

		shader_start_index= get_shader_start_index(vertex_shader_index, &shader_cached);
		if (!shader_cached || m_shader_start_index!=shader_start_index)
		{
			m_shader_start_index= shader_start_index;
			m_shader_dirty= true;
			csmemset(m_submitted_declarations, 0, sizeof(m_submitted_declarations));
			m_declarations_dirty= true;
			clear_streams();
			m_stream_inputs_dirty= true;
			m_submitted_stream_count= 0;
		}
	}

	void set_shader_input_declaration(rasterizer_vertex_declaration const *declaration, long stream_index)
	{
		if (m_submitted_declarations[stream_index]!=declaration)
		{
			m_shader_input_declarations[stream_index]= declaration;
			m_declarations_dirty= true;
		}
	}

	void set_stream_and_declaration(D3DVertexBuffer *vertex_buffer, unsigned long stride, unsigned long offset, rasterizer_vertex_declaration const *declaration)
	{
		long stream_index= m_submitted_stream_count;

		set_stream(vertex_buffer, stride, offset, stream_index);
		set_shader_input_declaration(declaration, stream_index);
		m_submitted_stream_count++;
	}

	void disable_streams(void);

	void resolve(void);

private:
	s_uploaded_shader_block m_uploaded_shaders_blocks[k_maximum_uploaded_shader_blocks];
	long m_shader_start_index;
	bool m_shader_dirty;
	rasterizer_vertex_declaration const *m_shader_input_declarations[k_maximum_vertex_streams];
	rasterizer_vertex_declaration const *m_submitted_declarations[k_maximum_vertex_streams];
	D3DVERTEXATTRIBUTEFORMAT m_vertex_attribute_format;
	bool m_declarations_dirty;
	D3DSTREAM_INPUT m_stream_inputs[k_maximum_vertex_streams];
	long m_submitted_stream_count;
	bool m_stream_inputs_dirty;
};

struct s_submit_globals
{
	c_gpu_frontend gpu_frontend;
};

struct s_submit_textures
{
	D3DBaseTexture *submitted_textures[k_maximum_submit_textures];
	D3DBaseTexture *desired_textures[k_maximum_submit_textures];
};

struct s_render_target_state
{
	bool valid;
	D3DSurface const *target;
	D3DSurface const *z_stencil;
	bool tiled;
};

/* ---------- globals */

static lruv_cache *vertex_shader_lruv_cache;
static s_submit_globals submit_globals;
static s_submit_textures submit_textures;
static s_render_target_state render_target_state;

/* ---------- public code */

void vertex_shader_lruv_delete_block_proc(long block_index)
{
	submit_globals.gpu_frontend.delete_cached_vertex_shader_block(block_index);
}

bool vertex_shader_lruv_locked_block_proc(long block_index)
{
	return false;
}

void rasterizer_submit_initialize(void)
{
	render_target_state.valid= false;
	render_target_state.target= NULL;
	render_target_state.z_stencil= NULL;
	render_target_state.tiled= false;
	csmemset(submit_textures.submitted_textures, 0, sizeof(submit_textures.submitted_textures));
	csmemset(submit_textures.desired_textures, 0, sizeof(submit_textures.desired_textures));

	vertex_shader_lruv_cache= lruv_new("vertex shader lruv cache", 136, 0, k_maximum_uploaded_shader_blocks,
		vertex_shader_lruv_delete_block_proc, vertex_shader_lruv_locked_block_proc, NULL);
}

bool rasterizer_submit_indices(unsigned long type, word const *indices, long index_count, long shader_index)
{
	static profile_section profile_section_rasterizer_submit_indices = { "rasterizer_submit_indices", NONE, true };

	bool success= true;

	rasterizer_synchronize_textures();

	profile_enter(profile_section_rasterizer_submit_indices);
	rasterizer_profile_begin_shader(shader_index);
	RASTERIZER_XBOX_CALL(484, IDirect3DDevice8_DrawIndexedVertices(global_d3d_device, (D3DPRIMITIVETYPE)type, index_count, (word *)indices));
	rasterizer_profile_end_shader(shader_index);
	profile_exit(profile_section_rasterizer_submit_indices);

	return success;
}

bool rasterizer_submit_primitive(unsigned long type, short start_vertex, long primitive_count)
{
	bool success= true;

	rasterizer_synchronize_textures();
	RASTERIZER_XBOX_CALL(501, IDirect3DDevice8_DrawPrimitive(global_d3d_device, (D3DPRIMITIVETYPE)type, start_vertex, primitive_count));

	return success;
}

bool rasterizer_submit_vertex_shader(short vertex_shader_index)
{
	bool success= true;
	vertex_shader_desc const *desc= &vertex_shader_table[vertex_shader_index];

	match_assert(THIS_FILE, 514, desc->vertex_declaration_index!=NONE);

	submit_globals.gpu_frontend.set_shader_code(vertex_shader_index);
	submit_globals.gpu_frontend.disable_streams();
	submit_globals.gpu_frontend.set_shader_input_declaration(rasterizer_vertex_get_declaration(desc->vertex_declaration_index), 0);
	submit_globals.gpu_frontend.resolve();

	return success;
}

long c_gpu_frontend::get_shader_start_index(long vertex_shader_index, bool *shader_cached)
{
	bool success= false;
	long shader_start_index= NONE;

	if (k_use_single_vertex_shader_block)
	{
		match_assert(THIS_FILE, 75, vertex_shader_index>=0 && vertex_shader_index<NUMBER_OF_VERTEX_SHADERS);
		vertex_shader_desc const *desc= &vertex_shader_table[vertex_shader_index];

		IDirect3DDevice8_LoadVertexShaderProgram(global_d3d_device, desc->code, 0);
		*shader_cached= false;
		shader_start_index= 0;
	}
	else
	{
		for (long block_index= 0; block_index<k_maximum_uploaded_shader_blocks; block_index++)
		{
			s_uploaded_shader_block *block= &m_uploaded_shaders_blocks[block_index];

			if (block->shader_index==vertex_shader_index)
			{
				shader_start_index= block->start_index;
				*shader_cached= true;
				lruv_block_touch(vertex_shader_lruv_cache, block_index);
				break;
			}
		}

		if (shader_start_index==NONE)
		{
			match_assert(THIS_FILE, 112, vertex_shader_index>=0 && vertex_shader_index<NUMBER_OF_VERTEX_SHADERS);
			vertex_shader_desc const *desc= &vertex_shader_table[vertex_shader_index];
			long size= desc->size >> 4;
			long new_block_index= lruv_block_new(vertex_shader_lruv_cache, size+1, 0);
			match_assert(THIS_FILE, 121, new_block_index!=NONE);

			s_uploaded_shader_block *block= &m_uploaded_shaders_blocks[DATUM_INDEX_TO_ABSOLUTE_INDEX(new_block_index)];

			block->shader_index= vertex_shader_index;
			block->start_index= lruv_block_get_address(vertex_shader_lruv_cache, new_block_index);
			IDirect3DDevice8_LoadVertexShaderProgram(global_d3d_device, desc->code, block->start_index);
			*shader_cached= false;
			shader_start_index= block->start_index;
		}
		lruv_idle(vertex_shader_lruv_cache);

		match_assert(THIS_FILE, 145, shader_start_index!=NONE);
	}

	return shader_start_index;
}

void c_gpu_frontend::disable_streams(void)
{
	m_submitted_stream_count= 0;
	m_stream_inputs_dirty= true;
	clear_streams();
	m_declarations_dirty= true;
	csmemset(m_submitted_declarations, 0, sizeof(m_submitted_declarations));
}

inline void c_gpu_frontend::resolve(void)
{
	bool resolved= false;

	if (m_declarations_dirty)
	{
		build_declarations(&m_vertex_attribute_format);
	}

	if (m_stream_inputs_dirty || m_declarations_dirty)
	{
		match_assert(THIS_FILE, 377, m_submitted_stream_count>=0 && m_submitted_stream_count<16);

		D3DDevice::SetVertexShaderInputDirect(m_submitted_stream_count>0 ? &m_vertex_attribute_format : NULL,
			m_submitted_stream_count, m_submitted_stream_count>0 ? m_stream_inputs : NULL);
		m_stream_inputs_dirty= false;
		resolved= true;
	}

	if (m_shader_dirty || m_declarations_dirty || m_submitted_stream_count==0)
	{
		resolved= true;
		D3DDevice::SelectVertexShaderDirect(&m_vertex_attribute_format, m_shader_start_index);
		m_shader_dirty= false;
	}

	m_submitted_stream_count= 0;
	if (resolved)
	{
		m_declarations_dirty= false;
	}
}

void c_gpu_frontend::build_declarations(D3DVERTEXATTRIBUTEFORMAT *attribute_format)
{
	long input_index;
	long stream_index;

	csmemset(attribute_format, 0, sizeof(*attribute_format));
	for (input_index= 0; input_index<k_maximum_vertex_streams; input_index++)
	{
		attribute_format->Input[input_index].Format= D3DVSDT_NONE;
	}

	for (stream_index= 0; stream_index<k_maximum_vertex_streams; stream_index++)
	{
		if (m_shader_input_declarations[stream_index])
		{
			rasterizer_vertex_declaration const *declaration= m_shader_input_declarations[stream_index];
			unsigned long offset= 0;
			unsigned long index;

			for (index= 0; index<NUMBEROF(declaration->register_mappings); index++)
			{
				rasterizer_vertex_register_mapping const *element= &declaration->register_mappings[index];

				if (element->attribute>=0)
				{
					long register_index= rasterizer_vertex_get_register_from_attribute(element->attribute);
					D3DVERTEXSHADERINPUT *input= &attribute_format->Input[register_index];

					match_assert(THIS_FILE, 219, input->Format==D3DVSDT_NONE);

					input->StreamIndex= stream_index;
					input->Offset= offset;
					input->Format= rasterizer_get_hardware_vertex_format(element->format);
					input->TessType= 0;
					input->TessSource= 0;
					offset+= (byte)rasterizer_vertex_get_stride_from_format(element->format);
				}
				else if (element->attribute==_rasterizer_vertex_attribute_skip_bytes)
				{
					offset+= element->format;
				}
				else if (element->attribute==_rasterizer_vertex_attribute_terminator)
				{
					break;
				}
				else
				{
					match_unreachable(THIS_FILE, 238);
				}
			}

			m_submitted_declarations[stream_index]= declaration;
			m_shader_input_declarations[stream_index]= NULL;
			m_declarations_dirty= false;
		}
	}
}

bool rasterizer_submit_vertex_shader_code(short vertex_shader_index)
{
	submit_globals.gpu_frontend.set_shader_code(vertex_shader_index);

	return true;
}

bool rasterizer_submit_vertex_shader_constant(long register_index, void const *data, unsigned long count)
{
	bool success= true;

	D3DDevice::SetVertexShaderConstantFast(register_index, data, count);

	return success;
}

bool rasterizer_submit_pixel_shader(pixel_shader *pixel_shader)
{
	bool success= true;

	RASTERIZER_XBOX_CALL(563, IDirect3DDevice8_SetPixelShaderProgram(global_d3d_device, (D3DPIXELSHADERDEF *)pixel_shader));

	return success;
}

bool rasterizer_submit_viewport(D3DVIEWPORT8 *viewport)
{
	bool success= true;

	RASTERIZER_XBOX_CALL(573, IDirect3DDevice8_SetViewport(global_d3d_device, viewport));

	return success;
}

bool rasterizer_submit_texture(unsigned long stage, D3DBaseTexture *texture)
{
	bool success= true;

	submit_textures.desired_textures[stage]= texture;

	return success;
}

bool rasterizer_submit_render_target(D3DSurface const *target, D3DSurface const *z_stencil, bool tiled)
{
	bool success= true;

	if (render_target_state.target!=target || render_target_state.z_stencil!=z_stencil)
	{
		if (render_target_state.tiled && tiled)
		{
			D3DDevice::SetRenderTargetFast((D3DSurface *)target, (D3DSurface *)z_stencil, 0);
		}
		else
		{
			RASTERIZER_XBOX_CALL(616, IDirect3DDevice8_SetRenderTarget( global_d3d_device, (IDirect3DSurface8 *)target, (IDirect3DSurface8 *)z_stencil));
		}

		render_target_state.target= target;
		render_target_state.z_stencil= z_stencil;
		render_target_state.tiled= tiled;
	}

	return success;
}

void rasterizer_submit_stream_and_declaration_flush(void)
{
	submit_globals.gpu_frontend.resolve();
}

void rasterizer_submit_declaration(rasterizer_vertex_declaration const *declaration, long stream_index)
{
	submit_globals.gpu_frontend.set_shader_input_declaration(declaration, stream_index);
}

void rasterizer_submit_stream_and_declaration(D3DVertexBuffer *vertex_buffer, unsigned long stride, unsigned long offset, rasterizer_vertex_declaration const *declaration)
{
	submit_globals.gpu_frontend.set_stream_and_declaration(vertex_buffer, stride, offset, declaration);
}

void rasterizer_submit_vertex_buffer(rasterizer_vertex_buffer const *vertex_buffer)
{
	match_assert(THIS_FILE, 654, vertex_buffer);

	submit_globals.gpu_frontend.set_stream_and_declaration((D3DVertexBuffer *)vertex_buffer->hardware_format,
		vertex_buffer->stride, vertex_buffer->default_vertex_offset_bytes,
		rasterizer_vertex_get_declaration(vertex_buffer->declaration_index));
}

void rasterizer_synchronize_textures(void)
{
	for (long stage= 0; stage<k_maximum_submit_textures; stage++)
	{
		if (submit_textures.submitted_textures[stage]!=submit_textures.desired_textures[stage])
		{
			D3DDevice::SetTexture(stage, submit_textures.desired_textures[stage]);
			submit_textures.submitted_textures[stage]= submit_textures.desired_textures[stage];
		}
	}
}
