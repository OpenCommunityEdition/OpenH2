/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/allocation.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "cache/cache_files.h"
#include "game/game_globals.h"
#include "geometry/geometry_definitions_new.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/lruv_cache.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/rasterizer_vertex_shader_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_buffers.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"
#include "tag_files/tag_groups.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\rasterizer\\xbox\\rasterizer_xbox_submit.cpp"

enum
{
	k_maximum_uploaded_shader_blocks = 8,
	k_maximum_vertex_streams = 16,
	k_maximum_submit_textures = 4,
	k_zero_index_error_delay = 5000
};

enum
{
	VSH_CONSTANTS__GEOMETRY_DECOMPRESSION_START_INDEX = 74
};

enum
{
	k_use_single_vertex_shader_block = true,
	k_load_vertex_shader_program_fast = true
};

/* ---------- macros */

#define PS_TEXTUREMODE(modes, stage) ((modes >> (stage*5)) & 0x1f)

/* ---------- structures */

struct s_uploaded_shader_block
{
	long block_index;
	long shader_index;
	long classification;
	long start_index;
};

class c_gpu_frontend
{
public:
	c_gpu_frontend();

	void delete_cached_vertex_shader_block(long block_index);
	void set_shader_code(long vertex_shader_index, long vertex_shader_class);
	void set_shader_input_declaration(rasterizer_vertex_declaration const *declaration, long stream_index);
	void disable_streams(void);
	void resolve(void);
	void set_stream_and_declaration(D3DVertexBuffer *vertex_buffer, unsigned long stride, unsigned long offset, rasterizer_vertex_declaration const *declaration);

private:
	long get_shader_start_index(long vertex_shader_index, long vertex_shader_class, bool *shader_cached);
	unsigned long const *get_compiled_shader(unsigned long vertex_shader_index, unsigned long vertex_shader_class, unsigned long *instruction_count);
	void clear_streams(void);
	void build_declarations(D3DVERTEXATTRIBUTEFORMAT *attribute_format);
	void set_stream(D3DVertexBuffer *vertex_buffer, unsigned long stride, unsigned long offset, long stream_index);
	void clear_shader_inputs(void);

	s_uploaded_shader_block m_uploaded_shaders_blocks[k_maximum_uploaded_shader_blocks];
	long m_shader_block_index;
	long m_shader_start_index;
	bool m_shader_dirty;
	rasterizer_vertex_declaration const *m_shader_input_declarations[k_maximum_vertex_streams];
	rasterizer_vertex_declaration const *m_submitted_declarations[k_maximum_vertex_streams];
	D3DVERTEXATTRIBUTEFORMAT m_vertex_attribute_format;
	bool m_declarations_dirty;
	D3DSTREAM_INPUT m_stream_inputs[k_maximum_vertex_streams];
	long m_submitted_stream_count;
	bool m_streams_dirty;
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

/* ---------- prototypes */

void vertex_shader_lruv_delete_block_proc(long block_index);
bool vertex_shader_lruv_locked_block_proc(long block_index);

bool rasterizer_submit_primitive(unsigned long type, short start_vertex, long primitive_count);
bool rasterizer_submit_streams_new(long vertex_attributes, geometry_section const *section, rasterizer_vertex_buffer const *vertex_buffer0, rasterizer_vertex_buffer const *vertex_buffer1, rasterizer_vertex_buffer const *vertex_buffer2);
unsigned long get_vertex_shader_attributes(long vertex_shader_index, long vertex_shader_class);
bool rasterizer_submit_viewport(D3DVIEWPORT8 *viewport);
void rasterizer_submit_declaration(rasterizer_vertex_declaration const *declaration, long stream_index);
void rasterizer_verify_gpu_state(void);

/* ---------- globals */

static profile_section rasterizer_submit_indices_profile = { "rasterizer_submit_indices", NONE, true };

static s_lruv_cache *vertex_shader_lruv_cache;
static s_submit_globals submit_globals;
static s_submit_textures submit_textures;
static s_render_target_state render_target_state;
static long zero_index_error_delay;
static bool zero_index_error_reported;

/* ---------- public code */

void vertex_shader_lruv_delete_block_proc(
	long block_index)
{
	submit_globals.gpu_frontend.delete_cached_vertex_shader_block(block_index);
}

inline void c_gpu_frontend::delete_cached_vertex_shader_block(
	long block_index)
{
	s_uploaded_shader_block *block= &m_uploaded_shaders_blocks[DATUM_INDEX_TO_ABSOLUTE_INDEX(block_index)];

	block->start_index= NONE;
	block->shader_index= NONE;
	block->classification= NONE;
}

bool vertex_shader_lruv_locked_block_proc(
	long block_index)
{
	return false;
}

void rasterizer_submit_initialize(
	void)
{
	render_target_state.valid= false;
	render_target_state.target= NULL;
	render_target_state.z_stencil= NULL;
	render_target_state.tiled= false;
	csmemset(submit_textures.submitted_textures, 0, sizeof(submit_textures.submitted_textures));
	csmemset(submit_textures.desired_textures, 0, sizeof(submit_textures.desired_textures));

	vertex_shader_lruv_cache= lruv_new("vertex shader lruv cache", 136, 0, k_maximum_uploaded_shader_blocks,
		vertex_shader_lruv_delete_block_proc, vertex_shader_lruv_locked_block_proc, NULL, THIS_FILE, 595, g_normal_allocation);
	lruv_debug_register(vertex_shader_lruv_cache);
}

bool rasterizer_submit_indices(
	unsigned long type,
	word const *indices,
	long index_count,
	long shader_index)
{
	bool success= true;
	HRESULT hr;

	rasterizer_synchronize_textures();

	profile_enter(rasterizer_submit_indices_profile);
	if (index_count>0)
	{
		DEBUG_XBOX_MEMORY_CONSUMER("IDirect3DDevice8_DrawIndexedVertices(global_d3d_device, (D3DPRIMITIVETYPE)type, index_count, (word *)indices)", 614);
		hr= IDirect3DDevice8_DrawIndexedVertices(global_d3d_device, (D3DPRIMITIVETYPE)type, index_count, (word *)indices);
		xbox_memory_consumer_end();
		success= success && SUCCEEDED(hr);
		if (!success)
		{
			rasterizer_error(hr, "IDirect3DDevice8_DrawIndexedVertices(global_d3d_device, (D3DPRIMITIVETYPE)type, index_count, (word *)indices)");
		}
	}
	else if (!zero_index_error_reported)
	{
		error(_error_silent, "Shader %s, rendering with 0 indices", tag_get_name(shader_index));
		zero_index_error_delay= k_zero_index_error_delay;
		zero_index_error_reported= true;
	}
	else if (zero_index_error_delay-- > 0)
	{
		zero_index_error_reported= false;
	}
	profile_exit(rasterizer_submit_indices_profile);

	return success;
}

bool rasterizer_submit_primitive(
	unsigned long type,
	short start_vertex,
	long primitive_count)
{
	bool success= true;
	HRESULT hr;

	rasterizer_synchronize_textures();

	DEBUG_XBOX_MEMORY_CONSUMER("IDirect3DDevice8_DrawPrimitive(global_d3d_device, (D3DPRIMITIVETYPE)type, start_vertex, primitive_count)", 648);
	hr= IDirect3DDevice8_DrawPrimitive(global_d3d_device, (D3DPRIMITIVETYPE)type, start_vertex, primitive_count);
	xbox_memory_consumer_end();
	success= success && SUCCEEDED(hr);
	if (!success)
	{
		rasterizer_error(hr, "IDirect3DDevice8_DrawPrimitive(global_d3d_device, (D3DPRIMITIVETYPE)type, start_vertex, primitive_count)");
	}

	return success;
}

bool rasterizer_submit_streams_new(
	long vertex_attributes,
	geometry_section const *section,
	rasterizer_vertex_buffer const *vertex_buffer0,
	rasterizer_vertex_buffer const *vertex_buffer1,
	rasterizer_vertex_buffer const *vertex_buffer2)
{
	long stream_count= 0;

	if (section->vertex_buffers.count>0)
	{
		for (short vertex_buffer_index= 0; vertex_buffer_index<section->vertex_buffers.count; vertex_buffer_index++)
		{
			rasterizer_vertex_buffer const *vertex_buffer= TAG_BLOCK_GET_ELEMENT(&section->vertex_buffers, vertex_buffer_index, rasterizer_vertex_buffer const);
			unsigned long attributes= rasterizer_vertex_get_attributes(vertex_buffer->type);

			vertex_attributes&= ~attributes;
			rasterizer_submit_vertex_buffer(vertex_buffer);
			stream_count++;
		}
	}

	if (vertex_buffer2)
	{
		rasterizer_submit_stream_and_declaration((D3DVertexBuffer *)vertex_buffer2->hardware_format, vertex_buffer2->stride,
			vertex_buffer2->actual_vertex_offset_bytes, rasterizer_vertex_get_declaration(vertex_buffer2->type));
		unsigned long attributes= rasterizer_vertex_get_attributes(vertex_buffer2->type);

		vertex_attributes&= ~attributes;
		stream_count++;
	}

	if (vertex_buffer1)
	{
		rasterizer_submit_stream_and_declaration((D3DVertexBuffer *)vertex_buffer1->hardware_format, vertex_buffer1->stride,
			vertex_buffer1->actual_vertex_offset_bytes, rasterizer_vertex_get_declaration(_rasterizer_vertex_declaration_incident_radiosity_compressed));
		unsigned long attributes= rasterizer_vertex_get_attributes(_rasterizer_vertex_declaration_incident_radiosity_compressed);

		vertex_attributes&= ~attributes;
		stream_count++;
	}

	if (vertex_buffer0)
	{
		rasterizer_submit_stream_and_declaration((D3DVertexBuffer *)vertex_buffer0->hardware_format, vertex_buffer0->stride,
			vertex_buffer0->actual_vertex_offset_bytes, rasterizer_vertex_get_declaration(vertex_buffer0->type));
		unsigned long attributes= rasterizer_vertex_get_attributes(vertex_buffer0->type);

		vertex_attributes&= ~attributes;
		stream_count++;
	}

	if (stream_count>0)
	{
		rasterizer_submit_stream_and_declaration_flush();
	}

	return vertex_attributes==0;
}

bool rasterizer_set_vertex_shader_and_streams(
	long vertex_shader_index,
	geometry_section_info const *section_info,
	geometry_section const *section,
	geometry_part const *part,
	rasterizer_vertex_buffer const *vertex_buffer0,
	rasterizer_vertex_buffer const *vertex_buffer1,
	rasterizer_vertex_buffer const *vertex_buffer2)
{
	long geometry_classification= section_info->geometry_classification_OLD;
	long max_nodes_per_vertex= geometry_part_type_is_opaque(part->type) ?
		section_info->opaque_maximum_nodes_per_vertex :
		section_info->transparent_maximum_nodes_per_vertex;
	unsigned long vertex_attributes= rasterizer_submit_geometry_vertex_shader(vertex_shader_index, geometry_classification, max_nodes_per_vertex);
	bool success= rasterizer_submit_streams_new(vertex_attributes, section, vertex_buffer0, vertex_buffer1, vertex_buffer2);

	return success;
}

long rasterizer_get_vertex_shader_class(
	long vertex_shader_index,
	long geometry_classification,
	long max_nodes_per_vertex)
{
	long vertex_shader_class= 0;

	switch (geometry_classification)
	{
	case _geometry_classification_world:
		vertex_shader_class= 0;
		break;
	case _geometry_classification_rigid:
		vertex_shader_class= 1;
		break;
	case _geometry_classification_rigid_boned:
		vertex_shader_class= 2;
		break;
	case _geometry_classification_skinned:
		{
			match_assert(THIS_FILE, 777, max_nodes_per_vertex>=1 && max_nodes_per_vertex<=4);
			vertex_shader_class= max_nodes_per_vertex+2;

			c_vertex_shader_definition const *definition= c_vertex_shader_definition::get(vertex_shader_index);
			if (vertex_shader_class>=definition->get_classification_count())
			{
				vertex_shader_class= 0;
			}
		}
		break;
	default:
		match_unreachable(THIS_FILE, 789);
	}

	return vertex_shader_class;
}

unsigned long rasterizer_submit_geometry_vertex_shader(
	long vertex_shader_index,
	long geometry_classification,
	long max_nodes_per_vertex)
{
	long vertex_shader_class= rasterizer_get_vertex_shader_class(vertex_shader_index, geometry_classification, max_nodes_per_vertex);

	return rasterizer_submit_vertex_shader(vertex_shader_index, vertex_shader_class);
}

unsigned long rasterizer_submit_vertex_shader(
	long vertex_shader_index,
	long vertex_shader_class)
{
	submit_globals.gpu_frontend.set_shader_code(vertex_shader_index, vertex_shader_class);

	return get_vertex_shader_attributes(vertex_shader_index, vertex_shader_class);
}

inline void c_gpu_frontend::set_shader_code(
	long vertex_shader_index,
	long vertex_shader_class)
{
	long shader_start_index= NONE;
	bool shader_cached;

	shader_start_index= get_shader_start_index(vertex_shader_index, vertex_shader_class, &shader_cached);
	if (!shader_cached)
	{
		m_shader_start_index= shader_start_index;
		m_shader_dirty= true;
		csmemset(m_submitted_declarations, 0, sizeof(m_submitted_declarations));
		m_declarations_dirty= true;
		clear_streams();
		m_streams_dirty= true;
		m_submitted_stream_count= 0;
	}
}

inline long c_gpu_frontend::get_shader_start_index(
	long vertex_shader_index,
	long vertex_shader_class,
	bool *shader_cached)
{
	bool success= true;
	bool result= true;
	long shader_start_index= NONE;
	unsigned long instruction_count= 0;
	unsigned long const *compiled_shader= get_compiled_shader(vertex_shader_index, vertex_shader_class, &instruction_count);

	if (k_use_single_vertex_shader_block)
	{
		m_shader_block_index= 0;
		s_uploaded_shader_block *block= m_uploaded_shaders_blocks;

		if (k_load_vertex_shader_program_fast)
		{
			if (block->shader_index!=vertex_shader_index || block->classification!=vertex_shader_class)
			{
				block->block_index= 0;
				block->shader_index= vertex_shader_index;
				block->classification= vertex_shader_class;
				block->start_index= 0;
				D3DDevice::LoadVertexShaderProgram(compiled_shader, 0);
				*shader_cached= false;
				*shader_cached= false;
			}
			else
			{
				*shader_cached= true;
			}
			shader_start_index= 0;
		}
		else
		{
			block->block_index= 0;
			block->shader_index= vertex_shader_index;
			block->classification= vertex_shader_class;
			block->start_index= 0;
			IDirect3DDevice8_LoadVertexShaderProgram(global_d3d_device, compiled_shader, 0);
			*shader_cached= false;
			shader_start_index= 0;
		}
	}
	else
	{
		for (long block_index= 0; block_index<k_maximum_uploaded_shader_blocks; block_index++)
		{
			s_uploaded_shader_block *block= &m_uploaded_shaders_blocks[block_index];

			if (block->shader_index==vertex_shader_index && block->classification==vertex_shader_class)
			{
				m_shader_block_index= block_index;
				shader_start_index= block->start_index;
				*shader_cached= true;
				lruv_block_touch(vertex_shader_lruv_cache, block->block_index);
				break;
			}
		}

		if (shader_start_index==NONE)
		{
			long new_block_index= lruv_block_new(vertex_shader_lruv_cache, instruction_count+1, 0);
			match_assert(THIS_FILE, 191, new_block_index!=NONE);

			m_shader_block_index= DATUM_INDEX_TO_ABSOLUTE_INDEX(new_block_index);
			s_uploaded_shader_block *block= &m_uploaded_shaders_blocks[m_shader_block_index];

			block->block_index= new_block_index;
			block->shader_index= vertex_shader_index;
			block->classification= vertex_shader_class;
			block->start_index= lruv_block_get_address(vertex_shader_lruv_cache, new_block_index);
			IDirect3DDevice8_LoadVertexShaderProgram(global_d3d_device, compiled_shader, block->start_index);
			*shader_cached= false;
			shader_start_index= block->start_index;
		}
		lruv_idle(vertex_shader_lruv_cache);

		match_assert(THIS_FILE, 218, shader_start_index!=NONE);
	}

	return shader_start_index;
}

inline unsigned long const *c_gpu_frontend::get_compiled_shader(
	unsigned long vertex_shader_index,
	unsigned long vertex_shader_class,
	unsigned long *instruction_count)
{
	unsigned long const *compiled_shader= NULL;

	if (vertex_shader_index!=NONE)
	{
		c_vertex_shader_definition const *definition= c_vertex_shader_definition::get(vertex_shader_index);
		c_vertex_shader_classification const *classification= definition->get_classification(vertex_shader_class);

		compiled_shader= classification->get_compiled_shader();
		if (instruction_count)
		{
			*instruction_count= classification->get_instruction_count();
		}
	}
	else
	{
		match_assert(THIS_FILE, 91, vertex_shader_class<NUMBEROF(vertex_shader_table));

		compiled_shader= vertex_shader_table[vertex_shader_class].code;
		if (instruction_count)
		{
			*instruction_count= vertex_shader_table[vertex_shader_class].size >> 4;
		}
	}

	return compiled_shader;
}

inline void c_gpu_frontend::clear_streams(
	void)
{
	for (long stream_index= 0; stream_index<k_maximum_vertex_streams; stream_index++)
	{
		m_stream_inputs[stream_index].Offset= 0;
		m_stream_inputs[stream_index].Stride= 0;
		m_stream_inputs[stream_index].VertexBuffer= NULL;
	}
}

inline unsigned long get_vertex_shader_attributes(
	long vertex_shader_index,
	long vertex_shader_class)
{
	unsigned long attributes= 0;
	c_vertex_shader_definition const *definition= c_vertex_shader_definition::get(vertex_shader_index);
	c_vertex_shader_classification const *classification= definition->get_classification(vertex_shader_class);
#ifdef OPENH2_NATIVE
	/* port: validate the attribute bits before setting them. */
	classification->check_registers(k_maximum_vertex_streams, NUMBER_OF_RASTERIZER_VERTEX_ATTRIBUTES);
#endif

	for (unsigned long register_index= 0; register_index<classification->get_register_count(); register_index++)
	{
		SET_FLAG(attributes, classification->get_register_attribute(register_index), true);
	}

	return attributes;
}

unsigned long rasterizer_submit_global_vertex_shader(
	long global_vertex_shader_index,
	long geometry_classification,
	long max_nodes_per_vertex)
{
	match_assert(THIS_FILE, 836, global_rasterizer_data!=NULL);

	tag_reference const *vertex_shader= TAG_BLOCK_GET_ELEMENT(&global_rasterizer_data->global_vertex_shaders, global_vertex_shader_index, tag_reference const);
	long vertex_shader_class= rasterizer_get_vertex_shader_class(vertex_shader->index, geometry_classification, max_nodes_per_vertex);

	submit_globals.gpu_frontend.set_shader_code(vertex_shader->index, vertex_shader_class);

	return get_vertex_shader_attributes(vertex_shader->index, vertex_shader_class);
}

unsigned long rasterizer_submit_global_vertex_shader(
	long global_vertex_shader_index)
{
	match_assert(THIS_FILE, 849, global_rasterizer_data!=NULL);

	tag_reference const *vertex_shader= TAG_BLOCK_GET_ELEMENT(&global_rasterizer_data->global_vertex_shaders, global_vertex_shader_index, tag_reference const);

	submit_globals.gpu_frontend.set_shader_code(vertex_shader->index, 0);

	return get_vertex_shader_attributes(vertex_shader->index, 0);
}

void rasterizer_submit_hardcoded_vertex_shader(
	long vertex_shader_index)
{
	submit_globals.gpu_frontend.set_shader_code(NONE, vertex_shader_index);
	rasterizer_submit_vertex_declaration(vertex_shader_table[vertex_shader_index].vertex_declaration_index);
}

void rasterizer_submit_vertex_declaration(
	long vertex_declaration_index)
{
	rasterizer_vertex_declaration const *declaration= rasterizer_vertex_get_declaration(vertex_declaration_index);

	submit_globals.gpu_frontend.disable_streams();
	submit_globals.gpu_frontend.set_shader_input_declaration(declaration, 0);
	submit_globals.gpu_frontend.resolve();
}

inline void c_gpu_frontend::set_shader_input_declaration(
	rasterizer_vertex_declaration const *declaration,
	long stream_index)
{
#ifdef OPENH2_NATIVE
	/* port: a declaration can also be submitted without a vertex buffer. */
	if (stream_index<0 || stream_index>=NUMBEROF(m_shader_input_declarations))
		throw std::runtime_error("invalid vertex declaration stream");
#endif
	m_shader_input_declarations[stream_index]= declaration;
	if (m_submitted_declarations[stream_index]!=declaration)
	{
		m_declarations_dirty= true;
	}
}

inline void c_gpu_frontend::disable_streams(
	void)
{
	m_submitted_stream_count= 0;
	m_streams_dirty= true;
	m_declarations_dirty= true;
	clear_streams();
	m_declarations_dirty= true;
	csmemset(m_submitted_declarations, 0, sizeof(m_submitted_declarations));
	csmemset(m_shader_input_declarations, 0, sizeof(m_shader_input_declarations));
}

inline void c_gpu_frontend::resolve(
	void)
{
	bool resolved= false;

	if (m_declarations_dirty)
	{
		build_declarations(&m_vertex_attribute_format);
	}

	if (m_declarations_dirty || m_streams_dirty)
	{
		match_assert(THIS_FILE, 496, m_submitted_stream_count>=0 && m_submitted_stream_count<16);
		for (long stream_index= 0; stream_index<m_submitted_stream_count; stream_index++)
		{
			match_assert(THIS_FILE, 499, m_stream_inputs[stream_index].VertexBuffer!=NULL);
		}

		D3DDevice::SetVertexShaderInputDirect(m_submitted_stream_count>0 ? &m_vertex_attribute_format : NULL,
			m_submitted_stream_count, m_submitted_stream_count>0 ? m_stream_inputs : NULL);
		m_streams_dirty= false;
		resolved= true;
	}

	if (m_shader_dirty || m_declarations_dirty)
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

inline void c_gpu_frontend::build_declarations(
	D3DVERTEXATTRIBUTEFORMAT *attribute_format)
{
	long input_index;
	long stream_index;
	long registers[NUMBER_OF_RASTERIZER_VERTEX_ATTRIBUTES];
#ifdef OPENH2_NATIVE
	/* port: preserve the previous format until every stream is ready. */
	D3DVERTEXATTRIBUTEFORMAT *output= attribute_format;
	D3DVERTEXATTRIBUTEFORMAT pending;
	attribute_format= &pending;
#endif

	csmemset(attribute_format, 0, sizeof(*attribute_format));
	for (input_index= 0; input_index<k_maximum_vertex_streams; input_index++)
	{
		attribute_format->Input[input_index].Format= D3DVSDT_NONE;
	}
	csmemset(registers, NONE, sizeof(registers));

#ifdef OPENH2_NATIVE
	/* port: the active shader block selects the register table. */
	if (m_shader_block_index<0 || m_shader_block_index>=NUMBEROF(m_uploaded_shaders_blocks))
		throw std::runtime_error("invalid vertex shader block");
#endif
	match_assert(THIS_FILE, 276, m_shader_block_index>=0 && m_shader_block_index<NUMBEROF(m_uploaded_shaders_blocks));
	s_uploaded_shader_block const *block= &m_uploaded_shaders_blocks[m_shader_block_index];

	if (block->shader_index!=NONE)
	{
		c_vertex_shader_definition const *definition= c_vertex_shader_definition::get(block->shader_index);
		c_vertex_shader_classification const *classification= definition->get_classification(block->classification);
#ifdef OPENH2_NATIVE
		/* port: each mapped register needs an input in the hardware declaration. */
		classification->check_registers(NUMBEROF(attribute_format->Input), NUMBEROF(registers));
#endif

		for (unsigned long register_index= 0; register_index<classification->get_register_count(); register_index++)
		{
			long attribute= classification->get_register_attribute(register_index);
			match_assert(THIS_FILE, 288, attribute>=0 && attribute<NUMBER_OF_RASTERIZER_VERTEX_ATTRIBUTES);

			registers[attribute]= register_index;
		}
	}
	else
	{
		registers[_rasterizer_vertex_attribute_position]= 0;
		registers[_rasterizer_vertex_attribute_texcoord]= 3;
		registers[_rasterizer_vertex_attribute_color]= 9;
	}

	for (stream_index= 0;
		stream_index<m_submitted_stream_count || m_submitted_stream_count==0 && stream_index<NUMBEROF(m_shader_input_declarations);
		stream_index++)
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
#ifdef OPENH2_NATIVE
					/* port: the declaration also supplies an attribute index. */
					if (element->attribute>=NUMBEROF(registers) || element->format<0 || element->format>=k_number_of_vertex_element_types)
						throw std::runtime_error("invalid vertex register mapping");
#endif
					long register_index= registers[element->attribute];

					if (register_index>=0)
					{
						D3DVERTEXSHADERINPUT *input= &attribute_format->Input[register_index];

						input->StreamIndex= stream_index;
						input->Offset= offset;
						input->Format= rasterizer_get_hardware_vertex_format(element->format);
						input->TessType= 0;
						input->TessSource= 0;
					}
					offset+= rasterizer_vertex_get_stride_from_format(element->format);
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
					match_unreachable(THIS_FILE, 341);
				}
			}

#ifndef OPENH2_NATIVE
			/* port: native submission consumes the declarations together below. */
			m_submitted_declarations[stream_index]= declaration;
			m_shader_input_declarations[stream_index]= NULL;
			m_declarations_dirty= false;
#endif
		}
	}
#ifdef OPENH2_NATIVE
	/* port: commit only the streams visited by this submission. */
	*output= pending;
	for (long index= 0; index<stream_index; index++)
	{
		if (m_shader_input_declarations[index])
		{
			m_submitted_declarations[index]= m_shader_input_declarations[index];
			m_shader_input_declarations[index]= NULL;
			m_declarations_dirty= false;
		}
	}
#endif
}

bool rasterizer_submit_vertex_shader_constant(
	long register_index,
	void const *data,
	unsigned long count)
{
	bool success= true;

	D3DDevice::SetVertexShaderConstantFast(register_index, data, count);

	return success;
}

bool rasterizer_submit_pixel_shader(
	pixel_shader *pixel_shader)
{
	bool success= true;
	HRESULT hr;

	DEBUG_XBOX_MEMORY_CONSUMER("IDirect3DDevice8_SetPixelShaderProgram(global_d3d_device, (D3DPIXELSHADERDEF *)pixel_shader)", 900);
	hr= IDirect3DDevice8_SetPixelShaderProgram(global_d3d_device, (D3DPIXELSHADERDEF *)pixel_shader);
	xbox_memory_consumer_end();
	success= success && SUCCEEDED(hr);
	if (!success)
	{
		rasterizer_error(hr, "IDirect3DDevice8_SetPixelShaderProgram(global_d3d_device, (D3DPIXELSHADERDEF *)pixel_shader)");
	}

	return success;
}

bool rasterizer_submit_viewport(
	D3DVIEWPORT8 *viewport)
{
	bool success= true;
	HRESULT hr;

	DEBUG_XBOX_MEMORY_CONSUMER("IDirect3DDevice8_SetViewport(global_d3d_device, viewport)", 910);
	hr= IDirect3DDevice8_SetViewport(global_d3d_device, viewport);
	xbox_memory_consumer_end();
	success= success && SUCCEEDED(hr);
	if (!success)
	{
		rasterizer_error(hr, "IDirect3DDevice8_SetViewport(global_d3d_device, viewport)");
	}

	return success;
}

bool rasterizer_submit_texture(
	unsigned long stage,
	D3DBaseTexture *texture)
{
	bool success= true;

	submit_textures.desired_textures[stage]= texture;

	return success;
}

bool rasterizer_submit_render_target(
	D3DSurface const *target,
	D3DSurface const *z_stencil,
	bool tiled)
{
	bool success= true;
	HRESULT hr;

	if (render_target_state.target!=target || render_target_state.z_stencil!=z_stencil)
	{
		if (render_target_state.target && target &&
			target->Common==render_target_state.target->Common &&
			target->Format==render_target_state.target->Format &&
			target->Size==render_target_state.target->Size)
		{
			D3DDevice::SetRenderTargetFast((D3DSurface *)target, (D3DSurface *)z_stencil, 0);
		}
		else
		{
			DEBUG_XBOX_MEMORY_CONSUMER("IDirect3DDevice8_SetRenderTarget( global_d3d_device, (IDirect3DSurface8 *)target, (IDirect3DSurface8 *)z_stencil)", 958);
			hr= IDirect3DDevice8_SetRenderTarget( global_d3d_device, (IDirect3DSurface8 *)target, (IDirect3DSurface8 *)z_stencil);
			xbox_memory_consumer_end();
			success= success && SUCCEEDED(hr);
			if (!success)
			{
				rasterizer_error(hr, "IDirect3DDevice8_SetRenderTarget( global_d3d_device, (IDirect3DSurface8 *)target, (IDirect3DSurface8 *)z_stencil)");
			}
		}

		render_target_state.target= target;
		render_target_state.z_stencil= z_stencil;
		render_target_state.tiled= tiled;
	}

	return success;
}

void rasterizer_submit_stream_and_declaration_flush(
	void)
{
	submit_globals.gpu_frontend.resolve();
}

void rasterizer_submit_declaration(
	rasterizer_vertex_declaration const *declaration,
	long stream_index)
{
	submit_globals.gpu_frontend.set_shader_input_declaration(declaration, stream_index);
}

void rasterizer_submit_stream_and_declaration(
	D3DVertexBuffer *vertex_buffer,
	unsigned long stride,
	unsigned long offset,
	rasterizer_vertex_declaration const *declaration)
{
	submit_globals.gpu_frontend.set_stream_and_declaration(vertex_buffer, stride, offset, declaration);
}

inline void c_gpu_frontend::set_stream_and_declaration(
	D3DVertexBuffer *vertex_buffer,
	unsigned long stride,
	unsigned long offset,
	rasterizer_vertex_declaration const *declaration)
{
	long stream_index= m_submitted_stream_count;

	set_stream(vertex_buffer, stride, offset, stream_index);
	set_shader_input_declaration(declaration, stream_index);
	m_submitted_stream_count++;
}

inline void c_gpu_frontend::set_stream(
	D3DVertexBuffer *vertex_buffer,
	unsigned long stride,
	unsigned long offset,
	long stream_index)
{
#ifdef OPENH2_NATIVE
	/* port: reject an extra stream before changing any input state. */
	if (stream_index<0 || stream_index>=NUMBEROF(m_stream_inputs))
		throw std::runtime_error("invalid vertex stream");
#endif
	match_assert(THIS_FILE, 245, stream_index>=0 && stream_index<16);

	if (m_stream_inputs[stream_index].Stride!=stride ||
		m_stream_inputs[stream_index].VertexBuffer!=vertex_buffer ||
		m_stream_inputs[stream_index].Offset!=offset)
	{
		m_stream_inputs[stream_index].Offset= offset;
		m_stream_inputs[stream_index].Stride= stride;
		m_stream_inputs[stream_index].VertexBuffer= vertex_buffer;
		m_streams_dirty= true;
	}
}

void rasterizer_submit_vertex_buffer(
	rasterizer_vertex_buffer const *vertex_buffer)
{
	match_assert(THIS_FILE, 994, vertex_buffer);

	submit_globals.gpu_frontend.set_stream_and_declaration((D3DVertexBuffer *)vertex_buffer->hardware_format, vertex_buffer->stride,
		vertex_buffer->default_vertex_offset_bytes, rasterizer_vertex_get_declaration(vertex_buffer->type));
}

void rasterizer_submit_geometry_decompression(
	unsigned long compression_flags,
	geometry_compression_info const *compression_info)
{
	bool compressed= false;
	real_vector4d decompression_constants[3]=
	{
		{ 1.0f, 1.0f, 1.0f, 1.0f },
		{ 0.0f, 0.0f, 0.0f, 0.0f },
		{ 1.0f, 1.0f, 0.0f, 0.0f }
	};

	if ((compression_flags & (FLAG(_geometry_compression_position_bit) | FLAG(_geometry_compression_texcoord_bit))) && compression_info)
	{
		compressed= true;
		if (TEST_FLAG(compression_flags, _geometry_compression_position_bit))
		{
			decompression_constants[0].i= (compression_info->position_bounds.x1 - compression_info->position_bounds.x0) * 0.5f;
			decompression_constants[0].j= (compression_info->position_bounds.y1 - compression_info->position_bounds.y0) * 0.5f;
			decompression_constants[0].k= (compression_info->position_bounds.z1 - compression_info->position_bounds.z0) * 0.5f;
			decompression_constants[0].l= 1.0f;
			decompression_constants[1].i= (compression_info->position_bounds.x1 + compression_info->position_bounds.x0) * 0.5f;
			decompression_constants[1].j= (compression_info->position_bounds.y1 + compression_info->position_bounds.y0) * 0.5f;
			decompression_constants[1].k= (compression_info->position_bounds.z1 + compression_info->position_bounds.z0) * 0.5f;
			decompression_constants[1].l= 0.0f;
		}
		if (TEST_FLAG(compression_flags, _geometry_compression_texcoord_bit))
		{
			decompression_constants[2].i= (compression_info->texcoord_bounds.x1 - compression_info->texcoord_bounds.x0) * 0.5f;
			decompression_constants[2].j= (compression_info->texcoord_bounds.y1 - compression_info->texcoord_bounds.y0) * 0.5f;
			decompression_constants[2].k= (compression_info->texcoord_bounds.x1 + compression_info->texcoord_bounds.x0) * 0.5f;
			decompression_constants[2].l= (compression_info->texcoord_bounds.y1 + compression_info->texcoord_bounds.y0) * 0.5f;
		}
	}

	if (compressed || rasterizer_globals.geometry_decompression_dirty)
	{
		rasterizer_submit_vertex_shader_constant(VSH_CONSTANTS__GEOMETRY_DECOMPRESSION_START_INDEX, decompression_constants, NUMBEROF(decompression_constants));
		rasterizer_globals.geometry_decompression_dirty= compressed;
	}
}

void rasterizer_synchronize_textures(
	void)
{
	long stage;
	D3DBaseTexture **destination_texture= submit_textures.submitted_textures;
	D3DBaseTexture **source_texture= submit_textures.desired_textures;

	for (stage= 0; stage<k_maximum_submit_textures; stage++)
	{
		if (*destination_texture!=*source_texture)
		{
			D3DDevice::SetTexture(stage, *source_texture);
			*destination_texture= *source_texture;
		}
		destination_texture++;
		source_texture++;
	}
}

void rasterizer_synchronize_textures_force_submit(
	void)
{
	for (long stage= 0; stage<k_maximum_submit_textures; stage++)
	{
		D3DDevice::SetTexture(stage, submit_textures.desired_textures[stage]);
		submit_textures.submitted_textures[stage]= submit_textures.desired_textures[stage];
	}
}

void rasterizer_verify_gpu_state(
	void)
{
	unsigned long resource_type_flags[k_maximum_submit_textures]= { 0, 0, 0, 0 };
	unsigned long texture_modes;
	unsigned long input_texture;
	bool required[k_maximum_submit_textures]= { false, false, false, false };
	long stage;

	D3DDevice::GetRenderState(D3DRS_PSTEXTUREMODES, &texture_modes);
	D3DDevice::GetRenderState(D3DRS_PSINPUTTEXTURE, &input_texture);

	for (stage= 0; stage<k_maximum_submit_textures; stage++)
	{
		unsigned long texture_mode= PS_TEXTUREMODE(texture_modes, stage);

		switch (texture_mode)
		{
		case PS_TEXTUREMODES_NONE:
			break;
		case PS_TEXTUREMODES_PROJECT2D:
			resource_type_flags[stage]|= FLAG(D3DRTYPE_SURFACE) | FLAG(D3DRTYPE_TEXTURE);
			required[stage]= true;
			break;
		case PS_TEXTUREMODES_PROJECT3D:
			resource_type_flags[stage]|= FLAG(D3DRTYPE_VOLUMETEXTURE);
			required[stage]= true;
			break;
		case PS_TEXTUREMODES_CUBEMAP:
			resource_type_flags[stage]|= FLAG(D3DRTYPE_CUBETEXTURE);
			required[stage]= true;
			break;
		case PS_TEXTUREMODES_PASSTHRU:
			break;
		case PS_TEXTUREMODES_CLIPPLANE:
			break;
		case PS_TEXTUREMODES_BUMPENVMAP:
			match_vassert(THIS_FILE, 1137, stage>0, "ERROR: TEX_BUMPENV used on invalid stage");
			resource_type_flags[stage]|= FLAG(D3DRTYPE_SURFACE) | FLAG(D3DRTYPE_TEXTURE);
			required[stage]= true;
			break;
		case PS_TEXTUREMODES_BUMPENVMAP_LUM:
			match_vassert(THIS_FILE, 1143, stage>0, "ERROR: TEX_BUMPENVLUM used on invalid stage");
			resource_type_flags[stage]|= FLAG(D3DRTYPE_SURFACE) | FLAG(D3DRTYPE_TEXTURE);
			required[stage]= true;
			break;
		case PS_TEXTUREMODES_BRDF:
			match_vassert(THIS_FILE, 1149, stage>1, "ERROR: TEX_BRDF used on invalid stage");
			resource_type_flags[stage]|= FLAG(D3DRTYPE_VOLUMETEXTURE);
			required[stage]= true;
			break;
		case PS_TEXTUREMODES_DOT_ST:
			match_vassert(THIS_FILE, 1155, stage>1, "ERROR: TEX_DOT2D used on invalid stage");
			match_vassert(THIS_FILE, 1156, PS_TEXTUREMODE(texture_modes, stage-1)==PS_TEXTUREMODES_DOTPRODUCT, "ERROR: TEX_DOT_2D must be preceeded by TEX_DOT");
			resource_type_flags[stage]|= FLAG(D3DRTYPE_SURFACE) | FLAG(D3DRTYPE_TEXTURE);
			required[stage]= true;
			resource_type_flags[0]= FLAG(D3DRTYPE_SURFACE) | FLAG(D3DRTYPE_VOLUME) | FLAG(D3DRTYPE_TEXTURE) | FLAG(D3DRTYPE_CUBETEXTURE);
			required[0]= true;
			break;
		case PS_TEXTUREMODES_DOT_ZW:
			match_vassert(THIS_FILE, 1165, stage>1, "ERROR: TEX_DOT_DEPTH_REPLACE used on invalid stage");
			match_vassert(THIS_FILE, 1166, PS_TEXTUREMODE(texture_modes, stage-1)==PS_TEXTUREMODES_DOTPRODUCT, "ERROR: TEX_DOT_DEPTH_REPLACE must be preceeded by TEX_DOT");
			break;
		case PS_TEXTUREMODES_DOT_RFLCT_DIFF:
			match_vassert(THIS_FILE, 1170, stage==2, "ERROR: TEX_REFLECT_DIFFUSE used on invalid stage");
			resource_type_flags[stage]|= FLAG(D3DRTYPE_CUBETEXTURE);
			required[stage]= true;
			resource_type_flags[0]= FLAG(D3DRTYPE_SURFACE) | FLAG(D3DRTYPE_VOLUME) | FLAG(D3DRTYPE_TEXTURE) | FLAG(D3DRTYPE_CUBETEXTURE);
			required[0]= true;
			break;
		case PS_TEXTUREMODES_DOT_RFLCT_SPEC:
			match_vassert(THIS_FILE, 1180, stage==3, "ERROR: TEX_REFLECT_SPECULAR used on invalid stage");
			resource_type_flags[stage]|= FLAG(D3DRTYPE_SURFACE) | FLAG(D3DRTYPE_TEXTURE);
			required[stage]= true;
			break;
		case PS_TEXTUREMODES_DOT_STR_3D:
			match_vassert(THIS_FILE, 1186, stage==3, "ERROR: TEX_DOT_3D used on invalid stage");
			resource_type_flags[stage]|= FLAG(D3DRTYPE_VOLUMETEXTURE) | FLAG(D3DRTYPE_CUBETEXTURE);
			required[stage]= true;
			resource_type_flags[0]= FLAG(D3DRTYPE_SURFACE) | FLAG(D3DRTYPE_VOLUME) | FLAG(D3DRTYPE_TEXTURE) | FLAG(D3DRTYPE_CUBETEXTURE);
			required[0]= true;
			break;
		case PS_TEXTUREMODES_DOT_STR_CUBE:
			match_vassert(THIS_FILE, 1195, stage==3, "ERROR: TEX_DOT_CUBEMAP used on invalid stage");
			resource_type_flags[stage]|= FLAG(D3DRTYPE_CUBETEXTURE);
			required[stage]= true;
			resource_type_flags[0]= FLAG(D3DRTYPE_SURFACE) | FLAG(D3DRTYPE_VOLUME) | FLAG(D3DRTYPE_TEXTURE) | FLAG(D3DRTYPE_CUBETEXTURE);
			required[0]= true;
			break;
		case PS_TEXTUREMODES_DPNDNT_AR:
			match_vassert(THIS_FILE, 1204, stage>1, "ERROR: TEX_AR used on invalid stage");
			resource_type_flags[stage]|= FLAG(D3DRTYPE_SURFACE) | FLAG(D3DRTYPE_TEXTURE);
			required[stage]= true;
			break;
		case PS_TEXTUREMODES_DPNDNT_GB:
			match_vassert(THIS_FILE, 1210, stage>1, "ERROR: TEX_GB used on invalid stage");
			resource_type_flags[stage]|= FLAG(D3DRTYPE_SURFACE) | FLAG(D3DRTYPE_TEXTURE);
			required[stage]= true;
			break;
		case PS_TEXTUREMODES_DOTPRODUCT:
			match_vassert(THIS_FILE, 1216, stage==1 || stage==2, "ERROR: TEX_DOT used on invalid stage");
			break;
		case PS_TEXTUREMODES_DOT_RFLCT_SPEC_CONST:
			match_vassert(THIS_FILE, 1220, stage==3, "ERROR: TEX_REFLECT_SPECULAR_CONST used on invalid stage");
			resource_type_flags[stage]|= FLAG(D3DRTYPE_CUBETEXTURE);
			required[stage]= true;
			break;
		default:
			match_unreachable(THIS_FILE, 1226);
		}
	}

	for (stage= 0; stage<k_maximum_submit_textures; stage++)
	{
		if (required[stage])
		{
			match_vassert(THIS_FILE, 1236, submit_textures.desired_textures[stage], "ERROR: Required texture not set");
		}
	}
}

inline c_gpu_frontend::c_gpu_frontend()
{
	m_streams_dirty= false;
	m_declarations_dirty= false;
	m_submitted_stream_count= 0;
	for (long block_index= 0; block_index<k_maximum_uploaded_shader_blocks; block_index++)
	{
		s_uploaded_shader_block *block= &m_uploaded_shaders_blocks[block_index];

		block->start_index= NONE;
		block->shader_index= NONE;
		block->classification= NONE;
	}
	m_shader_block_index= NONE;
	clear_shader_inputs();
	clear_streams();
}

inline void c_gpu_frontend::clear_shader_inputs(
	void)
{
	for (long stream_index= 0; stream_index<k_maximum_vertex_streams; stream_index++)
	{
		m_shader_input_declarations[stream_index]= NULL;
	}
}
