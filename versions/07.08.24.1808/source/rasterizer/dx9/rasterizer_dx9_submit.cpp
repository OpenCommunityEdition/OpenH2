/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/allocation.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "cseries/system_headers.h"
#include "game/game_globals.h"
#include "geometry/geometry_definitions_new.h"
#include "math/real_math.h"
#include "memory/hashtable.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_errors.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/dx9/rasterizer_dx9_vertex_shaders.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/rasterizer_vertex_shader_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\rasterizer\\dx9\\rasterizer_dx9_submit.cpp"

enum
{
	k_shader_input_count = 16,
	k_maximum_declaration_streams = 8,
	k_maximum_submit_textures = 8,
	k_maximum_vertex_elements = 16,
	k_zero_index_error_delay = 5000,
	k_multiple_streams_error_period = 1000
};

enum
{
	VSH_CONSTANTS__GEOMETRY_DECOMPRESSION_START_INDEX = 170
};

/* ---------- structures */

/* What a vertex declaration of Direct3D is made from: the key of the hash table. */
struct s_submitted_declaration
{
	long m_submitted_stream_count;
	byte m_declaration_indices[k_maximum_declaration_streams];
};

/* an element of global_vertex_shaders */
struct s_global_vertex_shader_reference
{
	tag_reference vertex_shader;
};

struct s_stream_input
{
	unsigned long offset;
	unsigned long stride;
	IDirect3DVertexBuffer9 *vb;
};

struct s_vertex_elements
{
	long count;
	D3DVERTEXELEMENT9 elements[k_maximum_vertex_elements + 1];
};

/* The names of the class, resolve, m_submitted_decl_fast, m_submitted_stream_count and m_stream_inputs are in the program; the others are those of 2004 or made up. */
class c_gpu_frontend
{
public:
	c_gpu_frontend();
	~c_gpu_frontend();

	void initialize(void);
	void set_shader_code(long vertex_shader_index, long vertex_shader_class);
	void set_shader_input_declaration(rasterizer_vertex_declaration const *declaration, long stream_index);
	void disable_streams(void);
	void disable_indices(void);
	void resolve(void);
	void set_stream_and_declaration(IDirect3DVertexBuffer9 *vertex_buffer, unsigned long stride, unsigned long offset, rasterizer_vertex_declaration const *declaration);
	void clear_shader_inputs(void);

private:
	IDirect3DVertexShader9 *get_shader(long vertex_shader_index, unsigned long vertex_shader_class);
	void clear_streams(void);
	void build_declaration(s_vertex_elements *declaration);
	void set_stream(IDirect3DVertexBuffer9 *vertex_buffer, unsigned long stride, unsigned long offset, long stream_index);

public:
	long m_unknown0; /* only set to NONE */
	IDirect3DVertexShader9 *m_shader;
	bool m_shader_dirty;
	rasterizer_vertex_declaration const *m_shader_input_declarations[k_maximum_declaration_streams];
	s_submitted_declaration m_submitted_decl_fast;
	bool m_declarations_dirty;
	s_stream_input m_stream_inputs[k_shader_input_count];
	long m_index_buffer;
	IDirect3DVertexDeclaration9 *m_vertex_declaration;
	long m_vertex_declaration_stream_count;
	bool m_streams_dirty;
	bool m_stream_dirty[k_shader_input_count];
	c_hash_table<IDirect3DVertexDeclaration9 *, s_submitted_declaration> m_vertex_declarations;
};

struct s_submit_globals
{
	c_gpu_frontend gpu_frontend;
	IDirect3DBaseTexture9 *last_textures[k_maximum_submit_textures];
	byte unknown140[0x8]; /* 0x140 */
	bool valid;
	void const *last_target;
	void const *last_target1;
	void const *last_z_stencil;
	bool last_tiled;
};

/* ---------- prototypes */

static unsigned long vertex_declaration_hash(void const *key);
static bool vertex_declaration_compare(void const *key1, void const *key2);
static void vertex_declaration_delete(s_submitted_declaration const *key, IDirect3DVertexDeclaration9 **data);

bool rasterizer_submit_streams_new(geometry_section const *section, rasterizer_vertex_buffer const *vertex_buffer0, rasterizer_vertex_buffer const *vertex_buffer1, rasterizer_vertex_buffer const *vertex_buffer2);

/* ---------- globals */

static s_submit_globals submit_globals;

/* ---------- public code */

void rasterizer_submit_initialize(void)
{
	static bool first_time= true;

	if (first_time)
	{
		submit_globals.valid= false;
		submit_globals.last_target= NULL;
		submit_globals.last_target1= NULL;
		submit_globals.last_z_stencil= NULL;
		submit_globals.last_tiled= false;
		submit_globals.gpu_frontend.initialize();
		csmemset(submit_globals.last_textures, 0, sizeof(submit_globals.last_textures));
		first_time= false;
	}
}

inline void c_gpu_frontend::initialize(void)
{
	m_vertex_declarations.create("vertex declarations", 37, 256, vertex_declaration_hash, vertex_declaration_compare, THIS_FILE, 311, g_system_allocation);
	m_vertex_declaration_stream_count= 0;
}

static unsigned long vertex_declaration_hash(void const *key)
{
	s_submitted_declaration const *declaration= (s_submitted_declaration const *)key;
	c_hash hasher;

	hasher.add_data_range(declaration->m_declaration_indices, declaration->m_submitted_stream_count);

	return hasher.get_hash();
}

static bool vertex_declaration_compare(void const *key1, void const *key2)
{
	s_submitted_declaration const *declaration1= (s_submitted_declaration const *)key1;
	s_submitted_declaration const *declaration2= (s_submitted_declaration const *)key2;

	if (declaration1->m_submitted_stream_count!=declaration2->m_submitted_stream_count)
	{
		return false;
	}

	if (declaration1->m_submitted_stream_count==0)
	{
		return declaration1->m_declaration_indices[0]==declaration2->m_declaration_indices[0];
	}

	return *(__int64 const *)declaration1->m_declaration_indices==*(__int64 const *)declaration2->m_declaration_indices;
}

bool rasterizer_submit_indices(long type, long hardware_format, long start, long index_count, long min_vertex, long max_vertex, long shader_index)
{
	static profile_section rasterizer_submit_indices_profile= { "rasterizer_submit_indices", NONE, true };
	static long zero_index_error_delay;
	static bool zero_index_error_reported;
	bool success= true;

	profile_enter(rasterizer_submit_indices_profile);

	unsigned long primitive_count= 0;

	switch (type)
	{
	case D3DPT_POINTLIST:
		primitive_count= index_count;
		break;
	case D3DPT_LINELIST:
		primitive_count= index_count / 2;
		break;
	case D3DPT_LINESTRIP:
		primitive_count= index_count - 1;
		break;
	case D3DPT_TRIANGLELIST:
		primitive_count= index_count / 3;
		break;
	case D3DPT_TRIANGLESTRIP:
	case D3DPT_TRIANGLEFAN:
		primitive_count= index_count - 2;
		break;
	default:
		match_assert(THIS_FILE, 608, false);
	}

	if (primitive_count>0)
	{
		if (submit_globals.gpu_frontend.m_index_buffer!=hardware_format)
		{
			IDirect3DIndexBuffer9 *ib= GetIB(hardware_format);

			RASTERIZER_DX9_CALL(global_d3d_device->SetIndices(ib));
			submit_globals.gpu_frontend.m_index_buffer= hardware_format;
		}

		RASTERIZER_DX9_CALL(global_d3d_device->DrawIndexedPrimitive((D3DPRIMITIVETYPE)type, 0, min_vertex, max_vertex-min_vertex+1, GetIBStart(hardware_format)+start, primitive_count));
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

bool rasterizer_submit_primitive(long type, short start_vertex, long primitive_count)
{
	bool success= true;

	RASTERIZER_DX9_CALL(global_d3d_device->DrawPrimitive((D3DPRIMITIVETYPE)type, start_vertex, primitive_count));

	return success;
}

bool rasterizer_submit_primitive_up(long type, unsigned long primitive_count, void const *vertex_data, unsigned long vertex_stride)
{
	bool success= true;

	RASTERIZER_DX9_CALL(global_d3d_device->DrawPrimitiveUP((D3DPRIMITIVETYPE)type, primitive_count, vertex_data, vertex_stride));

	return success;
}

bool rasterizer_submit_streams_new(geometry_section const *section, rasterizer_vertex_buffer const *vertex_buffer0, rasterizer_vertex_buffer const *vertex_buffer1, rasterizer_vertex_buffer const *vertex_buffer2)
{
	bool success= true;
	long stream_count= 0;

	if (section->vertex_buffers.count>0)
	{
		for (short vertex_buffer_index= 0; success && vertex_buffer_index<section->vertex_buffers.count; vertex_buffer_index++)
		{
			rasterizer_vertex_buffer const *vertex_buffer= TAG_BLOCK_GET_ELEMENT(&section->vertex_buffers, vertex_buffer_index, rasterizer_vertex_buffer const);

			success= rasterizer_submit_vertex_buffer(vertex_buffer);
			stream_count++;
		}
	}

	if (success && vertex_buffer2)
	{
		success= rasterizer_submit_stream_and_declaration((IDirect3DVertexBuffer9 *)vertex_buffer2->hardware_format, vertex_buffer2->stride,
			vertex_buffer2->actual_vertex_offset_bytes, rasterizer_vertex_get_declaration(vertex_buffer2->type));
		stream_count++;
	}

	if (success && vertex_buffer1)
	{
		success= rasterizer_submit_stream_and_declaration((IDirect3DVertexBuffer9 *)vertex_buffer1->hardware_format, vertex_buffer1->stride,
			vertex_buffer1->actual_vertex_offset_bytes, rasterizer_vertex_get_declaration(_rasterizer_vertex_declaration_incident_radiosity_compressed));
		stream_count++;
	}

	if (success && vertex_buffer0)
	{
		success= rasterizer_submit_stream_and_declaration((IDirect3DVertexBuffer9 *)vertex_buffer0->hardware_format, vertex_buffer0->stride,
			vertex_buffer0->actual_vertex_offset_bytes, rasterizer_vertex_get_declaration(vertex_buffer0->type));
		stream_count++;
	}

	if (success && stream_count>0)
	{
		rasterizer_submit_stream_and_declaration_flush();
	}

	return success;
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

	rasterizer_submit_geometry_vertex_shader(vertex_shader_index, geometry_classification, max_nodes_per_vertex);

	bool success= rasterizer_submit_streams_new(section, vertex_buffer0, vertex_buffer1, vertex_buffer2);

	return success;
}

long rasterizer_get_vertex_shader_class(long vertex_shader_index, long geometry_classification, long max_nodes_per_vertex)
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
			match_assert(THIS_FILE, 805, max_nodes_per_vertex>=1 && max_nodes_per_vertex<=4);
			vertex_shader_class= max_nodes_per_vertex+2;

			c_vertex_shader_definition const *vertex_shader= c_vertex_shader_definition::get(vertex_shader_index);
			match_assert(THIS_FILE, 810, vertex_shader);
			if (vertex_shader_class>=vertex_shader->get_classification_count())
			{
				vertex_shader_class= 0;
			}
		}
		break;
	default:
		match_unreachable(THIS_FILE, 819);
	}

	return vertex_shader_class;
}

void rasterizer_submit_geometry_vertex_shader(long vertex_shader_index, long geometry_classification, long max_nodes_per_vertex)
{
	long vertex_shader_class= rasterizer_get_vertex_shader_class(vertex_shader_index, geometry_classification, max_nodes_per_vertex);

	rasterizer_submit_vertex_shader(vertex_shader_index, vertex_shader_class);
}

void rasterizer_submit_vertex_shader(long vertex_shader_index, long vertex_shader_class)
{
	submit_globals.gpu_frontend.set_shader_code(vertex_shader_index, vertex_shader_class);
}

inline void c_gpu_frontend::set_shader_code(long vertex_shader_index, long vertex_shader_class)
{
	if (g_rasterizer_report_shader_code)
	{
		if (vertex_shader_index==NONE)
		{
			error(_error_silent, "set_shader_code(-1, %d)", vertex_shader_class);
		}
		else
		{
			error(_error_silent, "set_shader_code(%s, %d)", tag_get_name(vertex_shader_index), vertex_shader_class);
		}
	}

	IDirect3DVertexShader9 *vertex_shader= get_shader(vertex_shader_index, vertex_shader_class);
	match_assert(THIS_FILE, 341, vertex_shader);

	if (vertex_shader!=m_shader)
	{
		m_shader= vertex_shader;
		m_shader_dirty= true;
	}

	clear_streams();
	m_submitted_decl_fast.m_submitted_stream_count= 0;
}

inline IDirect3DVertexShader9 *c_gpu_frontend::get_shader(long vertex_shader_index, unsigned long vertex_shader_class)
{
	IDirect3DVertexShader9 *result= NULL;

	if (vertex_shader_index==NONE)
	{
		match_assert(THIS_FILE, 136, vertex_shader_class < NUMBER_OF_VERTEX_SHADERS);
		result= vertex_shader_table[vertex_shader_class].shader;
	}
	else
	{
		c_vertex_shader_definition *vertex_shader= (c_vertex_shader_definition *)c_vertex_shader_definition::get(vertex_shader_index);
		match_assert(THIS_FILE, 142, vertex_shader);

		c_vertex_shader_classification *shader_class= vertex_shader->get_classification(vertex_shader_class);
		match_assert(THIS_FILE, 146, shader_class);

		result= shader_class->get_handle();
	}

	return result;
}

inline void c_gpu_frontend::clear_streams(void)
{
	for (long stream_index= 0; stream_index<k_shader_input_count; stream_index++)
	{
		m_stream_inputs[stream_index].offset= 0;
		m_stream_inputs[stream_index].stride= 0;
		m_stream_inputs[stream_index].vb= NULL;
		m_stream_dirty[stream_index]= true;
	}

	m_index_buffer= NONE;
	if (global_d3d_device)
	{
		global_d3d_device->SetIndices(NULL);
	}
	m_streams_dirty= true;
}

void rasterizer_submit_global_vertex_shader(long global_vertex_shader_index, long geometry_classification, long max_nodes_per_vertex)
{
	match_assert(THIS_FILE, 847, global_rasterizer_data!=NULL);

	s_global_vertex_shader_reference const *vertex_shader_reference= TAG_BLOCK_GET_ELEMENT(&global_rasterizer_data->global_vertex_shaders, global_vertex_shader_index, s_global_vertex_shader_reference);
	match_assert(THIS_FILE, 851, vertex_shader_reference && vertex_shader_reference->vertex_shader.index != NONE);

	long vertex_shader_class= rasterizer_get_vertex_shader_class(vertex_shader_reference->vertex_shader.index, geometry_classification, max_nodes_per_vertex);

	submit_globals.gpu_frontend.set_shader_code(vertex_shader_reference->vertex_shader.index, vertex_shader_class);
}

void rasterizer_submit_global_vertex_shader(long global_vertex_shader_index)
{
	match_assert(THIS_FILE, 860, global_rasterizer_data!=NULL);

	s_global_vertex_shader_reference const *vertex_shader_reference= TAG_BLOCK_GET_ELEMENT(&global_rasterizer_data->global_vertex_shaders, global_vertex_shader_index, s_global_vertex_shader_reference);
	match_assert(THIS_FILE, 865, vertex_shader_reference);

	if (vertex_shader_reference->vertex_shader.index==NONE && g_rasterizer_report_shader_code)
	{
		error(_error_silent, "failed to get shader %d", global_vertex_shader_index);
	}

	submit_globals.gpu_frontend.set_shader_code(vertex_shader_reference->vertex_shader.index, 0);
}

void rasterizer_submit_hardcoded_vertex_shader(long vertex_shader_index)
{
	submit_globals.gpu_frontend.set_shader_code(NONE, vertex_shader_index);
}

bool rasterizer_submit_vertex_declaration(long vertex_declaration_index)
{
	rasterizer_vertex_declaration const *declaration= rasterizer_vertex_get_declaration(vertex_declaration_index);

	submit_globals.gpu_frontend.m_submitted_decl_fast.m_submitted_stream_count= 0;
	submit_globals.gpu_frontend.set_shader_input_declaration(declaration, 0);
	submit_globals.gpu_frontend.resolve();

	return true;
}

inline void c_gpu_frontend::set_shader_input_declaration(rasterizer_vertex_declaration const *declaration, long stream_index)
{
	if (m_shader_input_declarations[stream_index]!=declaration)
	{
		m_shader_input_declarations[stream_index]= declaration;
		m_submitted_decl_fast.m_declaration_indices[stream_index]= declaration->declaration_index;
		m_declarations_dirty= true;
	}
}

inline void c_gpu_frontend::resolve(void)
{
	if (m_declarations_dirty || m_submitted_decl_fast.m_submitted_stream_count!=m_vertex_declaration_stream_count)
	{
		IDirect3DVertexDeclaration9 *handle= NULL;

		if (!m_vertex_declarations.find(&m_submitted_decl_fast, &handle))
		{
			s_vertex_elements declaration;

			build_declaration(&declaration);

			if (declaration.count>0)
			{
				HRESULT hr= global_d3d_device->CreateVertexDeclaration(declaration.elements, &handle);

				if (FAILED(hr))
				{
					error(_error_silent, "rasterizer: c_gpu_frontend::resolve: CreateVertexDeclaration failed with hr == 0x%08x", hr);
					handle= NULL;
				}
				else
				{
					error(_error_silent, "created decl: %i:%i:%i:%i:%i:%i:%i:%i:%i", m_submitted_decl_fast.m_submitted_stream_count,
						m_submitted_decl_fast.m_declaration_indices[0], m_submitted_decl_fast.m_declaration_indices[1],
						m_submitted_decl_fast.m_declaration_indices[2], m_submitted_decl_fast.m_declaration_indices[3],
						m_submitted_decl_fast.m_declaration_indices[4], m_submitted_decl_fast.m_declaration_indices[5],
						m_submitted_decl_fast.m_declaration_indices[6], m_submitted_decl_fast.m_declaration_indices[7]);
				}

				if (handle)
				{
					s_submitted_declaration *key= new s_submitted_declaration;

					csmemcpy(key, &m_submitted_decl_fast, sizeof(m_submitted_decl_fast));
					m_vertex_declarations.add(key, &handle);
				}
			}
		}

		if (handle!=m_vertex_declaration)
		{
			global_d3d_device->SetVertexDeclaration(handle);
			m_vertex_declaration_stream_count= m_submitted_decl_fast.m_submitted_stream_count;
			m_vertex_declaration= handle;
		}

		m_declarations_dirty= false;
	}

	if (m_streams_dirty)
	{
		match_assert(THIS_FILE, 456, m_submitted_decl_fast.m_submitted_stream_count>=0 && m_submitted_decl_fast.m_submitted_stream_count<k_shader_input_count);

		for (long stream_index= 0; stream_index<m_submitted_decl_fast.m_submitted_stream_count; stream_index++)
		{
			match_assert(THIS_FILE, 460, m_stream_inputs[stream_index].vb!=NULL);

			if (m_stream_dirty[stream_index])
			{
				global_d3d_device->SetStreamSource(stream_index, m_stream_inputs[stream_index].vb, m_stream_inputs[stream_index].offset, m_stream_inputs[stream_index].stride);
				m_stream_dirty[stream_index]= false;
			}
		}

		m_streams_dirty= false;
	}

	if (m_shader_dirty)
	{
		global_d3d_device->SetVertexShader(m_shader);
		m_shader_dirty= false;
	}

	m_submitted_decl_fast.m_submitted_stream_count= 0;
}

inline void c_gpu_frontend::build_declaration(s_vertex_elements *declaration)
{
	static long multiple_streams_error_count;

	declaration->count= 0;

	for (long stream_index= 0; stream_index<m_submitted_decl_fast.m_submitted_stream_count || (m_submitted_decl_fast.m_submitted_stream_count==0 && stream_index<NUMBEROF(m_shader_input_declarations)); stream_index++)
	{
		if (m_shader_input_declarations[stream_index])
		{
			rasterizer_vertex_declaration const *stream_declaration= m_shader_input_declarations[stream_index];
			long offset= 0;

			for (long mapping= 0; mapping<k_shader_input_count; mapping++)
			{
				match_assert(THIS_FILE, 221, mapping<_countof(stream_declaration->register_mappings));

				rasterizer_vertex_register_mapping const *register_mapping= &stream_declaration->register_mappings[mapping];

				if (register_mapping->attribute==_rasterizer_vertex_attribute_terminator)
				{
					break;
				}
				else if (register_mapping->attribute==_rasterizer_vertex_attribute_skip_bytes)
				{
					offset+= register_mapping->format;
				}
				else
				{
					bool found= false;

					for (long element_index= 0; element_index<declaration->count && !found; element_index++)
					{
						if (declaration->elements[element_index].Usage==rasterizer_vertex_attribute_get_usage(register_mapping->attribute) &&
							declaration->elements[element_index].UsageIndex==rasterizer_vertex_attribute_get_usage_index(register_mapping->attribute))
						{
							found= true;
						}
					}

					if (found)
					{
						if (multiple_streams_error_count==0)
						{
							error(_error_silent, "multiple vertex streams providing same attribute");
						}
						multiple_streams_error_count= (multiple_streams_error_count + 1) % k_multiple_streams_error_period;
					}
					else
					{
						declaration->elements[declaration->count].Stream= (WORD)stream_index;
						declaration->elements[declaration->count].Offset= (WORD)offset;
						declaration->elements[declaration->count].Type= (BYTE)rasterizer_get_hardware_vertex_format(register_mapping->format);
						declaration->elements[declaration->count].Method= D3DDECLMETHOD_DEFAULT;
						declaration->elements[declaration->count].Usage= (BYTE)rasterizer_vertex_attribute_get_usage(register_mapping->attribute);
						declaration->elements[declaration->count].UsageIndex= (BYTE)rasterizer_vertex_attribute_get_usage_index(register_mapping->attribute);
						declaration->count++;
					}

					offset+= rasterizer_vertex_get_stride_from_format(register_mapping->format);
				}
			}
		}
	}

	static D3DVERTEXELEMENT9 const end= D3DDECL_END();
	declaration->elements[declaration->count]= end;
}

void rasterizer_submit_disable_streams(void)
{
	submit_globals.gpu_frontend.disable_streams();

	for (long stream_index= 0; stream_index<k_maximum_declaration_streams; stream_index++)
	{
		global_d3d_device->SetStreamSource(stream_index, NULL, 0, 0);
	}
}

inline void c_gpu_frontend::disable_streams(void)
{
	m_streams_dirty= true;
	m_declarations_dirty= true;
	clear_streams();
	csmemset(m_shader_input_declarations, 0, sizeof(m_shader_input_declarations));
	csmemset(&m_submitted_decl_fast, 0, sizeof(m_submitted_decl_fast));
}

void rasterizer_submit_disable_indices(void)
{
	submit_globals.gpu_frontend.disable_indices();
	global_d3d_device->SetIndices(NULL);
}

inline void c_gpu_frontend::disable_indices(void)
{
	m_index_buffer= NONE;
}

void rasterizer_submit_disable_textures(void)
{
	for (long stage= 0; stage<k_maximum_submit_textures; stage++)
	{
		rasterizer_submit_texture(stage, NULL);
	}
}

void rasterizer_synchronize_textures(void)
{
	rasterizer_submit_disable_textures();
	rasterizer_submit_disable_indices();
	rasterizer_submit_disable_streams();
}

bool rasterizer_submit_pixel_shader(struct pixel_shader *pixel_shader)
{
	bool success= true;

	return success;
}

bool rasterizer_submit_viewport(D3DVIEWPORT8 const *viewport)
{
	bool success= true;

	RASTERIZER_DX9_CALL(global_d3d_device->SetViewport(viewport));

	return success;
}

bool rasterizer_submit_texture(unsigned long stage, IDirect3DBaseTexture9 *texture)
{
	if (submit_globals.last_textures[stage]!=texture)
	{
		global_d3d_device->SetTexture(stage, texture);
		submit_globals.last_textures[stage]= texture;
	}

	return true;
}

/* NONE as a target leaves it as it is. */
bool rasterizer_submit_render_target(void const *target, void const *z_stencil, bool tiled)
{
	bool success= true;

	if (target!=(void const *)NONE && submit_globals.last_target!=target)
	{
		RASTERIZER_DX9_CALL(global_d3d_device->SetRenderTarget(0, (IDirect3DSurface9*)target));
		submit_globals.last_target= target;
	}

	if (g_rasterizer_z_target_mode==2)
	{
		if (target==global_d3d_surface_render_primary && submit_globals.last_target1!=global_d3d_surface_render_z_as_target_z)
		{
			submit_globals.last_target1= global_d3d_surface_render_z_as_target_z;
			RASTERIZER_DX9_CALL(global_d3d_device->SetRenderTarget(1, global_d3d_surface_render_z_as_target_z));
		}
		else if (submit_globals.last_target1!=NULL)
		{
			submit_globals.last_target1= NULL;
			RASTERIZER_DX9_CALL(global_d3d_device->SetRenderTarget(1, NULL));
		}
	}
	else if (submit_globals.last_target1!=NULL)
	{
		submit_globals.last_target1= NULL;
		RASTERIZER_DX9_CALL(global_d3d_device->SetRenderTarget(1, NULL));
	}

	if (z_stencil!=(void const *)NONE && submit_globals.last_z_stencil!=z_stencil)
	{
		RASTERIZER_DX9_CALL(global_d3d_device->SetDepthStencilSurface((IDirect3DSurface9*)z_stencil));
		submit_globals.last_z_stencil= z_stencil;
	}

	submit_globals.last_tiled= tiled;

	return success;
}

void rasterizer_submit_clear_render_target(void)
{
	bool success= true;
	D3DVIEWPORT8 d3d_viewport;
	D3DVIEWPORT8 d3d_viewport_saved;

	d3d_viewport.X= 0;
	d3d_viewport.Y= 0;
	d3d_viewport.Width= rasterizer_get_target_width();
	d3d_viewport.Height= rasterizer_get_target_height();
	d3d_viewport.MinZ= 0.0f;
	d3d_viewport.MaxZ= 1.0f;

	RASTERIZER_DX9_CALL(global_d3d_device->GetViewport(&d3d_viewport_saved));
	RASTERIZER_DX9_CALL(global_d3d_device->SetViewport(&d3d_viewport));
	RASTERIZER_DX9_CALL(global_d3d_device->Clear( 0, NULL, (submit_globals.last_target ? D3DCLEAR_TARGET : 0 )| (submit_globals.last_z_stencil ? (D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL) : 0), D3DCOLOR_ARGB(0xFF, 0x00, 0x00, 0x00), 1.0f, 0));
	RASTERIZER_DX9_CALL(global_d3d_device->SetViewport(&d3d_viewport_saved));
}

void rasterizer_submit_stream_and_declaration_flush(void)
{
	submit_globals.gpu_frontend.resolve();
}

bool rasterizer_submit_declaration(rasterizer_vertex_declaration const *declaration, long stream_index)
{
	submit_globals.gpu_frontend.set_shader_input_declaration(declaration, stream_index);

	return true;
}

bool rasterizer_submit_stream_and_declaration(IDirect3DVertexBuffer9 *vertex_buffer, unsigned long stride, unsigned long offset, rasterizer_vertex_declaration const *declaration)
{
	submit_globals.gpu_frontend.set_stream_and_declaration(vertex_buffer, stride, offset, declaration);

	return true;
}

inline void c_gpu_frontend::set_stream_and_declaration(IDirect3DVertexBuffer9 *vertex_buffer, unsigned long stride, unsigned long offset, rasterizer_vertex_declaration const *declaration)
{
	long stream_index= m_submitted_decl_fast.m_submitted_stream_count;

	set_stream(vertex_buffer, stride, offset, stream_index);
	set_shader_input_declaration(declaration, stream_index);
	m_submitted_decl_fast.m_submitted_stream_count++;
}

inline void c_gpu_frontend::set_stream(IDirect3DVertexBuffer9 *vertex_buffer, unsigned long stride, unsigned long offset, long stream_index)
{
	match_assert(THIS_FILE, 184, stream_index>=0 && stream_index<16);
	match_assert(THIS_FILE, 185, (stride % 4) == 0);
	match_assert(THIS_FILE, 186, (offset % 4) == 0);

	if (m_stream_inputs[stream_index].stride!=stride ||
		m_stream_inputs[stream_index].vb!=vertex_buffer ||
		m_stream_inputs[stream_index].offset!=offset)
	{
		m_stream_inputs[stream_index].offset= offset;
		m_stream_inputs[stream_index].stride= stride;
		m_stream_inputs[stream_index].vb= vertex_buffer;
		m_streams_dirty= true;
		m_stream_dirty[stream_index]= true;
	}
}

bool rasterizer_submit_vertex_buffer(rasterizer_vertex_buffer const *vertex_buffer)
{
	match_assert(THIS_FILE, 1068, vertex_buffer);

	submit_globals.gpu_frontend.set_stream_and_declaration((IDirect3DVertexBuffer9 *)vertex_buffer->hardware_format, vertex_buffer->stride,
		vertex_buffer->default_vertex_offset_bytes, rasterizer_vertex_get_declaration(vertex_buffer->type));

	return true;
}

void rasterizer_submit_geometry_decompression(unsigned long compression_flags, geometry_compression_info const *compression_info)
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
		rasterizer_submit_vertex_shader_constant(VSH_CONSTANTS__GEOMETRY_DECOMPRESSION_START_INDEX, decompression_constants, NUMBEROF(decompression_constants), true);
		rasterizer_globals.geometry_decompression_dirty= compressed;
	}
}

void rasterizer_submit_reset(void)
{
	csmemset(submit_globals.last_textures, 0, sizeof(submit_globals.last_textures));
	for (long stage= 0; stage<k_maximum_submit_textures; stage++)
	{
		global_d3d_device->SetTexture(stage, NULL);
	}

	submit_globals.gpu_frontend.m_shader_dirty= true;
	submit_globals.gpu_frontend.m_declarations_dirty= true;
	submit_globals.gpu_frontend.m_streams_dirty= true;
	for (long stream_index= 0; stream_index<submit_globals.gpu_frontend.m_submitted_decl_fast.m_submitted_stream_count; stream_index++)
	{
		submit_globals.gpu_frontend.m_stream_dirty[stream_index]= true;
	}
	submit_globals.gpu_frontend.clear_shader_inputs();
}

inline void c_gpu_frontend::clear_shader_inputs(void)
{
	m_vertex_declaration= NULL;
	for (long stream_index= 0; stream_index<k_maximum_declaration_streams; stream_index++)
	{
		m_shader_input_declarations[stream_index]= NULL;
	}
	csmemset(&m_submitted_decl_fast, 0, sizeof(m_submitted_decl_fast));
}

void rasterizer_submit_refresh(void)
{
	for (long stage= 0; stage<k_maximum_submit_textures; stage++)
	{
		global_d3d_device->GetTexture(stage, &submit_globals.last_textures[stage]);
	}

	submit_globals.gpu_frontend.m_shader_dirty= true;
	submit_globals.gpu_frontend.m_declarations_dirty= true;
	submit_globals.gpu_frontend.m_streams_dirty= true;
	for (long stream_index= 0; stream_index<submit_globals.gpu_frontend.m_submitted_decl_fast.m_submitted_stream_count; stream_index++)
	{
		submit_globals.gpu_frontend.m_stream_dirty[stream_index]= true;
	}
	submit_globals.gpu_frontend.clear_shader_inputs();
}

inline c_gpu_frontend::c_gpu_frontend()
{
	csmemset(this, 0, sizeof(*this));
	m_declarations_dirty= false;
	m_submitted_decl_fast.m_submitted_stream_count= 0;
	m_shader_dirty= false;
	m_unknown0= NONE;
	clear_shader_inputs();
	clear_streams();
}

inline c_gpu_frontend::~c_gpu_frontend()
{
	if (m_vertex_declarations.created())
	{
		m_vertex_declarations.for_each(vertex_declaration_delete);
	}
	m_vertex_declarations.dispose(THIS_FILE, 300);
}

static void vertex_declaration_delete(s_submitted_declaration const *key, IDirect3DVertexDeclaration9 **data)
{
	s_submitted_declaration *submitted_declaration= (s_submitted_declaration *)key;
	IDirect3DVertexDeclaration9 *declaration;

	delete submitted_declaration;
	declaration= *data;

	declaration->Release();
}
