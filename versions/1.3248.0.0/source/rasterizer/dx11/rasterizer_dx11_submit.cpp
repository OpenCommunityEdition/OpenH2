#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "rasterizer/rasterizer_vertex_definitions.h"

#include "cache/cache_files.h"
#include "rasterizer_dx11_vertex_shaders.h"
#include "rasterizer_dx11_constants.h"
#include "geometry/geometry_definitions_new.h"
#include "cseries/cseries_errors.h"
#include "game/game_globals.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "memory/hashtable.h"
#include "cseries/allocation.h"
#undef memset
#undef memcpy

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\dx11\\rasterizer_dx11_submit.cpp"

extern bool g_rasterizer_report_shader_code;

enum
{
	NUMBER_OF_VERTEX_SHADERS = 2,
	k_shader_input_count = 16
};

struct s_vertex_shader_reference
{
	ID3D11VertexShader *shader;
	void const *bytecode;
	long size;
};

extern s_vertex_shader_reference vertex_shader_table[NUMBER_OF_VERTEX_SHADERS];

struct s_submitted_declaration
{
	long m_submitted_stream_count;
	byte m_declaration_indices[8];
	long m_shader_hash;
};

struct D3D11_INPUT_ELEMENT_DESC
{
	char const *SemanticName;
	UINT SemanticIndex;
	UINT Format;
	UINT InputSlot;
	UINT AlignedByteOffset;
	UINT InputSlotClass;
	UINT InstanceDataStepRate;
};

struct s_vertex_elements
{
	long count;
	D3D11_INPUT_ELEMENT_DESC elements[k_shader_input_count + 1];
	long shader_hash;
};

class c_gpu_frontend
{
public:
	__declspec(noinline) void resolve(void);
	void set_shader_code(long vertex_shader_index, long vertex_shader_class);
	void set_stream_and_declaration(ID3D11Buffer *vertex_buffer, unsigned long stride, unsigned long offset, rasterizer_vertex_declaration const *declaration);

private:
	void build_declaration(s_vertex_elements *declaration);
	void set_stream(ID3D11Buffer *vertex_buffer, unsigned long stride, unsigned long offset, long stream_index);
	void set_shader_input_declaration(rasterizer_vertex_declaration const *declaration, long stream_index);
	void clear_streams(void);
	friend void rasterizer_submit_disable_streams(void);
	friend void rasterizer_submit_disable_indices(void);
	friend void rasterizer_submit_initialize(void);
	friend void rasterizer_submit_reset(void);
	friend void rasterizer_submit_refresh(void);
	friend void rasterizer_submit_reset_device(void);
	friend bool rasterizer_submit_indices(unsigned long type, long hardware_format, long start, long index_count, long min_vertex, long max_vertex, long shader_index);
	friend bool rasterizer_submit_vertex_declaration(long vertex_declaration_index);
	friend bool rasterizer_submit_declaration(rasterizer_vertex_declaration const *declaration, long stream_index);
	ID3D11VertexShader *get_shader(long vertex_shader_index, unsigned long vertex_shader_class);
	void get_shader_bytecode(long vertex_shader_index, unsigned long vertex_shader_class, void const **code, long *length, long *hash);

	byte m_unknown0[8];
	ID3D11VertexShader *m_shader;
	void const *m_shader_code;
	long m_shader_code_length;
	long m_shader_hash;
	bool m_shader_dirty;
	rasterizer_vertex_declaration const *m_shader_input_declarations[8];
	s_submitted_declaration m_submitted_decl_fast;
	bool m_declarations_dirty;
	ID3D11Buffer *m_stream_inputs_vb[k_shader_input_count];
	unsigned long m_stream_inputs_offset[k_shader_input_count];
	unsigned long m_stream_inputs_stride[k_shader_input_count];
	long m_index_buffer;
	byte m_unknown184[4];
	ID3D11InputLayout *m_vertex_declaration;
	long m_vertex_declaration_stream_count;
	bool m_streams_dirty;
	bool m_stream_dirty[k_shader_input_count];
	byte m_unknown1a5[3];
	c_hash_table<ID3D11InputLayout *, s_submitted_declaration> m_vertex_declarations;
};
static_assert(sizeof(c_gpu_frontend) == 0x1b0, "GPU frontend size");

struct s_submit_globals
{
	c_gpu_frontend gpu_frontend;
	ID3D11ShaderResourceView *last_textures[8];
	byte unknown1f0[0x10];
	bool valid;
	void const *last_target;
	void const *last_target1;
	void const *last_z_stencil;
	bool last_tiled;
};

__declspec(align(16)) extern s_submit_globals submit_globals;
__declspec(noinline) long rasterizer_get_vertex_shader_class(long vertex_shader_index, long geometry_classification, long max_nodes_per_vertex);
void rasterizer_submit_vertex_shader(long vertex_shader_index, long vertex_shader_class);

void rasterizer_submit_geometry_vertex_shader(long vertex_shader_index, long geometry_classification, long max_nodes_per_vertex)
{
	long vertex_shader_class= rasterizer_get_vertex_shader_class(vertex_shader_index, geometry_classification, max_nodes_per_vertex);

	rasterizer_submit_vertex_shader(vertex_shader_index, vertex_shader_class);
}

void rasterizer_submit_vertex_shader(long vertex_shader_index, long vertex_shader_class)
{
	submit_globals.gpu_frontend.set_shader_code(vertex_shader_index, vertex_shader_class);
}

bool rasterizer_submit_stream_and_declaration(ID3D11Buffer *vertex_buffer, unsigned long stride, unsigned long offset, rasterizer_vertex_declaration const *declaration)
{
	submit_globals.gpu_frontend.set_stream_and_declaration(vertex_buffer, stride, offset, declaration);

	return true;
}

__declspec(noinline) long rasterizer_get_vertex_shader_class(long vertex_shader_index, long geometry_classification, long max_nodes_per_vertex)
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
			match_assert(THIS_FILE, 1425, max_nodes_per_vertex>=1 && max_nodes_per_vertex<=4);
			vertex_shader_class= max_nodes_per_vertex+2;

			c_vertex_shader_definition const *vertex_shader= c_vertex_shader_definition::get(vertex_shader_index);
			match_assert(THIS_FILE, 1430, vertex_shader);
			if (vertex_shader_class>=vertex_shader->get_classification_count())
			{
				vertex_shader_class= 0;
			}
		}
		break;
	default:
		match_unreachable(THIS_FILE, 1439);
	}

	return vertex_shader_class;
}

__declspec(noinline) void c_gpu_frontend::set_stream_and_declaration(ID3D11Buffer *vertex_buffer, unsigned long stride, unsigned long offset, rasterizer_vertex_declaration const *declaration)
{
	long stream_index= m_submitted_decl_fast.m_submitted_stream_count;

	set_stream(vertex_buffer, stride, offset, stream_index);
	set_shader_input_declaration(declaration, stream_index);
	m_submitted_decl_fast.m_submitted_stream_count++;
}

inline void c_gpu_frontend::set_stream(ID3D11Buffer *vertex_buffer, unsigned long stride, unsigned long offset, long stream_index)
{
	match_assert(THIS_FILE, 266, stream_index>=0 && stream_index<16);
	match_assert(THIS_FILE, 267, (stride % 4) == 0);
	match_assert(THIS_FILE, 268, (offset % 4) == 0);

	if (m_stream_inputs_stride[stream_index]!=stride ||
		m_stream_inputs_vb[stream_index]!=vertex_buffer ||
		m_stream_inputs_offset[stream_index]!=offset)
	{
		m_stream_inputs_offset[stream_index]= offset;
		m_stream_inputs_stride[stream_index]= stride;
		m_stream_inputs_vb[stream_index]= vertex_buffer;
		m_streams_dirty= true;
		m_stream_dirty[stream_index]= true;
	}
}

inline void c_gpu_frontend::set_shader_input_declaration(rasterizer_vertex_declaration const *declaration, long stream_index)
{
	if (m_shader_input_declarations[stream_index]!=declaration)
	{
		m_shader_input_declarations[stream_index]= declaration;
		m_submitted_decl_fast.m_declaration_indices[stream_index]= declaration->declaration_index;
		m_submitted_decl_fast.m_shader_hash = 0;
		m_declarations_dirty= true;
	}
}

bool rasterizer_submit_texture(unsigned long stage, ID3D11ShaderResourceView *texture)
{
	if (submit_globals.last_textures[stage]!=texture)
	{
		rasterizer_get_context()->PSSetShaderResources(stage, 1, &texture);
		submit_globals.last_textures[stage]= texture;
	}

	return true;
}

inline ID3D11VertexShader *c_gpu_frontend::get_shader(long vertex_shader_index, unsigned long vertex_shader_class)
{
	ID3D11VertexShader *result= NULL;

	if (vertex_shader_index==NONE)
	{
		match_assert(THIS_FILE, 172, vertex_shader_class < NUMBER_OF_VERTEX_SHADERS);
		result= vertex_shader_table[vertex_shader_class].shader;
	}
	else
	{
		c_vertex_shader_definition *vertex_shader= (c_vertex_shader_definition *)c_vertex_shader_definition::get(vertex_shader_index);
		match_assert(THIS_FILE, 178, vertex_shader);

		c_vertex_shader_classification *shader_class= vertex_shader->get_classification(vertex_shader_class);
		match_assert(THIS_FILE, 182, shader_class);

		g_current_vertex_shader_index = vertex_shader_index;
		result= shader_class->get_handle();
		g_current_vertex_shader_index = NONE;
	}

	return result;
}

__declspec(noinline) void c_gpu_frontend::clear_streams(void)
{
	for (long stream_index = 0; stream_index < k_shader_input_count; stream_index++)
	{
		m_stream_inputs_offset[stream_index] = 0;
		m_stream_inputs_stride[stream_index] = 0;
		m_stream_inputs_vb[stream_index] = NULL;
		m_stream_dirty[stream_index] = true;
	}
	m_index_buffer = NONE;
	if (rasterizer_get_context())
	{
		rasterizer_get_context()->IASetIndexBuffer(NULL, 0, 0);
	}
	m_streams_dirty = true;
}

__declspec(noinline) void c_gpu_frontend::set_shader_code(long vertex_shader_index, long vertex_shader_class)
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

	ID3D11VertexShader *vertex_shader= get_shader(vertex_shader_index, vertex_shader_class);
	match_assert(THIS_FILE, 462, vertex_shader);

	if (vertex_shader!=m_shader)
	{
		m_shader= vertex_shader;
		get_shader_bytecode(vertex_shader_index, vertex_shader_class, &m_shader_code, &m_shader_code_length, &m_shader_hash);
		m_shader_dirty= true;
	}

	clear_streams();
	m_submitted_decl_fast.m_submitted_stream_count= 0;
}

void rasterizer_submit_pending_states(void);
enum
{
	D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED = 0,
	k_primitive_point_list = 1,
	k_primitive_line_list,
	k_primitive_line_strip,
	k_primitive_triangle_list,
	k_primitive_triangle_strip,
	k_primitive_triangle_fan
};

static unsigned int g_topology[] = { 0, 1, 2, 3, 4, 5, 0 };

bool rasterizer_submit_primitive(unsigned long type, short start_vertex, long primitive_count)
{
	rasterizer_submit_pending_states();
	g_vertex_shader_constants.update();
	rasterizer_get_context()->VSSetConstantBuffers(0, 1, g_vertex_shader_constants.get_buffer_address());
	g_pixel_shader_constants.update();
	rasterizer_get_context()->PSSetConstantBuffers(0, 1, g_pixel_shader_constants.get_buffer_address());

	long vertex_count = 0;
	switch (type)
	{
	case k_primitive_point_list:
		vertex_count = primitive_count;
		break;
	case k_primitive_line_list:
		vertex_count = primitive_count * 2;
		break;
	case k_primitive_line_strip:
		vertex_count = primitive_count + 1;
		break;
	case k_primitive_triangle_list:
		vertex_count = primitive_count * 3;
		break;
	case k_primitive_triangle_strip:
	case k_primitive_triangle_fan:
		vertex_count = primitive_count + 2;
		break;
	default:
		match_unreachable(THIS_FILE, 1126);
	}

	match_assert(THIS_FILE, 1129, 0 < type && type < NUMBEROF(g_topology));
	unsigned int topo = g_topology[type];
	match_assert(THIS_FILE, 1131, topo != D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED);
	rasterizer_get_context()->IASetPrimitiveTopology(topo);
	rasterizer_get_context()->Draw(vertex_count, start_vertex);
	return true;
}

struct s_global_vertex_shader_reference
{
	tag_reference vertex_shader;
};

void rasterizer_submit_global_vertex_shader(long global_vertex_shader_index, long geometry_classification, long max_nodes_per_vertex)
{
	match_assert(THIS_FILE, 1467, global_rasterizer_data!=NULL);

	s_global_vertex_shader_reference const *vertex_shader_reference= TAG_BLOCK_GET_ELEMENT(&global_rasterizer_data->global_vertex_shaders, global_vertex_shader_index, s_global_vertex_shader_reference);
	match_assert(THIS_FILE, 1471, vertex_shader_reference && vertex_shader_reference->vertex_shader.index != NONE);

	long vertex_shader_class= rasterizer_get_vertex_shader_class(vertex_shader_reference->vertex_shader.index, geometry_classification, max_nodes_per_vertex);

	submit_globals.gpu_frontend.set_shader_code(vertex_shader_reference->vertex_shader.index, vertex_shader_class);
}

void rasterizer_submit_global_vertex_shader(long global_vertex_shader_index)
{
	match_assert(THIS_FILE, 1480, global_rasterizer_data!=NULL);

	s_global_vertex_shader_reference const *vertex_shader_reference= TAG_BLOCK_GET_ELEMENT(&global_rasterizer_data->global_vertex_shaders, global_vertex_shader_index, s_global_vertex_shader_reference);
	match_assert(THIS_FILE, 1485, vertex_shader_reference);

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

__declspec(noinline) void rasterizer_submit_disable_streams(void)
{
	c_gpu_frontend &frontend = submit_globals.gpu_frontend;
	frontend.m_streams_dirty = true;
	frontend.m_declarations_dirty = true;
	frontend.clear_streams();
	memset(frontend.m_shader_input_declarations, 0, sizeof(frontend.m_shader_input_declarations));
	memset(&frontend.m_submitted_decl_fast, 0, sizeof(frontend.m_submitted_decl_fast));

	ID3D11Buffer *buffers[8] = {};
	UINT zeros[8] = {};
	rasterizer_get_context()->IASetVertexBuffers(0, 8, buffers, zeros, zeros);
}

enum
{
	D3D11_MAP_WRITE_DISCARD = 4,
	D3D11_MAP_WRITE_NO_OVERWRITE = 5
};

bool rasterizer_submit_primitive_up(unsigned long type, unsigned long primitive_count, void const *vertex_data, UINT vertex_stride, ID3D11Buffer *vertex_buffer)
{
	rasterizer_submit_pending_states();
	g_vertex_shader_constants.update();
	rasterizer_get_context()->VSSetConstantBuffers(0, 1, g_vertex_shader_constants.get_buffer_address());
	g_pixel_shader_constants.update();
	rasterizer_get_context()->PSSetConstantBuffers(0, 1, g_pixel_shader_constants.get_buffer_address());

	rasterizer_submit_disable_streams();

	unsigned long vertex_count = 0;
	switch (type)
	{
	case k_primitive_point_list:
		vertex_count = primitive_count;
		break;
	case k_primitive_line_list:
		vertex_count = primitive_count * 2;
		break;
	case k_primitive_line_strip:
		vertex_count = primitive_count + 1;
		break;
	case k_primitive_triangle_list:
		vertex_count = primitive_count * 3;
		break;
	case k_primitive_triangle_strip:
	case k_primitive_triangle_fan:
		vertex_count = primitive_count + 2;
		break;
	default:
		match_unreachable(THIS_FILE, 1185);
	}
	D3D11_MAPPED_SUBRESOURCE mapped;
	HRESULT result = rasterizer_get_context()->Map((ID3D11Resource *)vertex_buffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
	bool success = true;
	if (result >= 0)
	{
		match_assert(THIS_FILE, 1193, vertex_count * vertex_stride <= mapped.RowPitch);
		memcpy(mapped.pData, vertex_data, vertex_count * vertex_stride);
		rasterizer_get_context()->Unmap((ID3D11Resource *)vertex_buffer, 0);

		UINT buffer_offset = 0;
		rasterizer_get_context()->IASetVertexBuffers(0, 1, &vertex_buffer, &vertex_stride, &buffer_offset);
		match_assert(THIS_FILE, 1204, 0 < type && type < NUMBEROF(g_topology));
		unsigned int topo = g_topology[type];
		match_assert(THIS_FILE, 1206, topo != D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED);
		rasterizer_get_context()->IASetPrimitiveTopology(topo);
		rasterizer_get_context()->Draw(vertex_count, 0);
	}
	else
	{
		success = false;
		rasterizer_dx11_error(result, "global_d3d_device->Map(vertex_buffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)");
	}
	return success;
}

bool rasterizer_submit_primitive_up(unsigned long type, unsigned long primitive_count, void const *vertex_data, UINT vertex_stride, ID3D11Buffer *vertex_buffer, UINT &offset)
{
	rasterizer_submit_pending_states();
	g_vertex_shader_constants.update();
	rasterizer_get_context()->VSSetConstantBuffers(0, 1, g_vertex_shader_constants.get_buffer_address());
	g_pixel_shader_constants.update();
	rasterizer_get_context()->PSSetConstantBuffers(0, 1, g_pixel_shader_constants.get_buffer_address());

	rasterizer_submit_disable_streams();

	unsigned long vertex_count = 0;
	switch (type)
	{
	case k_primitive_point_list:
		vertex_count = primitive_count;
		break;
	case k_primitive_line_list:
		vertex_count = primitive_count * 2;
		break;
	case k_primitive_line_strip:
		vertex_count = primitive_count + 1;
		break;
	case k_primitive_triangle_list:
		vertex_count = primitive_count * 3;
		break;
	case k_primitive_triangle_strip:
	case k_primitive_triangle_fan:
		vertex_count = primitive_count + 2;
		break;
	default:
		match_unreachable(THIS_FILE, 1264);
	}
	UINT mapFlag = offset ? D3D11_MAP_WRITE_NO_OVERWRITE : D3D11_MAP_WRITE_DISCARD;
	D3D11_MAPPED_SUBRESOURCE mapped;
	HRESULT result = rasterizer_get_context()->Map((ID3D11Resource *)vertex_buffer, 0, mapFlag, 0, &mapped);
	bool success = true;
	if (result >= 0)
	{
		match_assert(THIS_FILE, 1274, (offset + vertex_count) * vertex_stride <= mapped.RowPitch);
		memcpy((byte *)mapped.pData + offset * vertex_stride, vertex_data, vertex_count * vertex_stride);
		rasterizer_get_context()->Unmap((ID3D11Resource *)vertex_buffer, 0);

		UINT buffer_offset = 0;
		rasterizer_get_context()->IASetVertexBuffers(0, 1, &vertex_buffer, &vertex_stride, &buffer_offset);
		match_assert(THIS_FILE, 1285, 0 < type && type < NUMBEROF(g_topology));
		unsigned int topo = g_topology[type];
		match_assert(THIS_FILE, 1287, topo != D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED);
		rasterizer_get_context()->IASetPrimitiveTopology(topo);
		rasterizer_get_context()->Draw(vertex_count, offset);
	}
	else
	{
		success = false;
		rasterizer_dx11_error(result, "global_d3d_device->Map(vertex_buffer, 0, mapFlag, 0, &mapped)");
	}
	offset += vertex_count;
	return success;
}

bool rasterizer_submit_declaration(rasterizer_vertex_declaration const *declaration, long stream_index)
{
	submit_globals.gpu_frontend.set_shader_input_declaration(declaration, stream_index);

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
		g_vertex_shader_constants.set(170, decompression_constants, NUMBEROF(decompression_constants));
		rasterizer_globals.geometry_decompression_dirty= compressed;
	}
}

void rasterizer_submit_disable_textures(void)
{
	for (long stage = 0; stage < 8; stage++)
		rasterizer_submit_texture(stage, NULL);
}

enum D3D_SRV_DIMENSION
{
	D3D_SRV_DIMENSION_UNKNOWN,
	D3D_SRV_DIMENSION_BUFFER,
	D3D_SRV_DIMENSION_TEXTURE1D,
	D3D_SRV_DIMENSION_TEXTURE1DARRAY,
	D3D_SRV_DIMENSION_TEXTURE2D,
	D3D_SRV_DIMENSION_TEXTURE2DARRAY,
	D3D_SRV_DIMENSION_TEXTURE2DMS,
	D3D_SRV_DIMENSION_TEXTURE2DMSARRAY,
	D3D_SRV_DIMENSION_TEXTURE3D,
	D3D_SRV_DIMENSION_TEXTURECUBE,
	D3D_SRV_DIMENSION_TEXTURECUBEARRAY,
	D3D_SRV_DIMENSION_BUFFEREX
};

char const *rasterizer_get_shader_resource_view_dimension_name(D3D_SRV_DIMENSION dimension)
{
	switch (dimension)
	{
	case D3D_SRV_DIMENSION_UNKNOWN: return "D3D_SRV_DIMENSION_UNKNOWN";
	case D3D_SRV_DIMENSION_BUFFER: return "D3D_SRV_DIMENSION_BUFFER";
	case D3D_SRV_DIMENSION_TEXTURE1D: return "D3D_SRV_DIMENSION_TEXTURE1D";
	case D3D_SRV_DIMENSION_TEXTURE1DARRAY: return "D3D_SRV_DIMENSION_TEXTURE1DARRAY";
	case D3D_SRV_DIMENSION_TEXTURE2D: return "D3D_SRV_DIMENSION_TEXTURE2D";
	case D3D_SRV_DIMENSION_TEXTURE2DARRAY: return "D3D_SRV_DIMENSION_TEXTURE2DARRAY";
	case D3D_SRV_DIMENSION_TEXTURE2DMS: return "D3D_SRV_DIMENSION_TEXTURE2DMS";
	case D3D_SRV_DIMENSION_TEXTURE2DMSARRAY: return "D3D_SRV_DIMENSION_TEXTURE2DMSARRAY";
	case D3D_SRV_DIMENSION_TEXTURE3D: return "D3D_SRV_DIMENSION_TEXTURE3D";
	case D3D_SRV_DIMENSION_TEXTURECUBE: return "D3D_SRV_DIMENSION_TEXTURECUBE";
	case D3D_SRV_DIMENSION_TEXTURECUBEARRAY: return "D3D_SRV_DIMENSION_TEXTURECUBEARRAY";
	case D3D_SRV_DIMENSION_BUFFEREX: return "D3D_SRV_DIMENSION_BUFFEREX";
	default: return "unknown";
	}
}

void profile_enter(wchar_t const *name);
void profile_exit(void);

enum
{
	k_index_buffer_offset_bits = 18,
	k_zero_index_error_delay = 5000,
	DXGI_FORMAT_R16_UINT = 57
};
extern ID3D11Resource *g_index_buffers[];

void rasterizer_submit_disable_indices(void)
{
	submit_globals.gpu_frontend.m_index_buffer = NONE;
	rasterizer_get_context()->IASetIndexBuffer(NULL, DXGI_FORMAT_R16_UINT, 0);
}

void rasterizer_synchronize_textures(void)
{
	rasterizer_submit_disable_textures();
	rasterizer_submit_disable_indices();
	rasterizer_submit_disable_streams();
}

bool rasterizer_submit_indices(unsigned long type, long hardware_format, long start, long index_count, long min_vertex, long max_vertex, long shader_index)
{
	static long zero_index_error_delay;
	static bool zero_index_error_reported;
	bool success= true;

	rasterizer_submit_pending_states();
	g_vertex_shader_constants.update();
	rasterizer_get_context()->VSSetConstantBuffers(0, 1, g_vertex_shader_constants.get_buffer_address());
	g_pixel_shader_constants.update();
	rasterizer_get_context()->PSSetConstantBuffers(0, 1, g_pixel_shader_constants.get_buffer_address());

	profile_enter(L"rasterizer_submit_indices");
	if (index_count > 0)
	{
		match_assert(THIS_FILE, 1034, 0 < type && type < NUMBEROF(g_topology));
		unsigned int topo = g_topology[type];
		match_assert(THIS_FILE, 1036, topo != D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED);
		rasterizer_get_context()->IASetPrimitiveTopology(topo);

		if (submit_globals.gpu_frontend.m_index_buffer != hardware_format)
		{
			ID3D11Buffer *ib = (ID3D11Buffer *)g_index_buffers[hardware_format >> k_index_buffer_offset_bits];
			rasterizer_get_context()->IASetIndexBuffer(ib, DXGI_FORMAT_R16_UINT, 0);
			submit_globals.gpu_frontend.m_index_buffer = hardware_format;
		}
		rasterizer_get_context()->DrawIndexed(index_count, (hardware_format & MASK(k_index_buffer_offset_bits)) + start, 0);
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

	profile_exit();

	return success;
}

void rasterizer_submit_stream_and_declaration_flush(void)
{
	submit_globals.gpu_frontend.resolve();
}

bool rasterizer_submit_vertex_buffer(rasterizer_vertex_buffer const *vertex_buffer)
{
	match_assert(THIS_FILE, 1790, vertex_buffer);

	submit_globals.gpu_frontend.set_stream_and_declaration((ID3D11Buffer *)vertex_buffer->get_hardware_format(), vertex_buffer->stride,
		vertex_buffer->default_vertex_offset_bytes, rasterizer_vertex_get_declaration(vertex_buffer->type));

	return true;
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
		success= rasterizer_submit_stream_and_declaration((ID3D11Buffer *)vertex_buffer2->get_hardware_format(), vertex_buffer2->stride,
			vertex_buffer2->actual_vertex_offset_bytes, rasterizer_vertex_get_declaration(vertex_buffer2->type));
		stream_count++;
	}

	if (success && vertex_buffer1)
	{
		success= rasterizer_submit_stream_and_declaration((ID3D11Buffer *)vertex_buffer1->get_hardware_format(), vertex_buffer1->stride,
			vertex_buffer1->actual_vertex_offset_bytes, rasterizer_vertex_get_declaration(_rasterizer_vertex_declaration_incident_radiosity_compressed));
		stream_count++;
	}

	if (success && vertex_buffer0)
	{
		success= rasterizer_submit_stream_and_declaration((ID3D11Buffer *)vertex_buffer0->get_hardware_format(), vertex_buffer0->stride,
			vertex_buffer0->actual_vertex_offset_bytes, rasterizer_vertex_get_declaration(vertex_buffer0->type));
		stream_count++;
	}

	if (success && stream_count>0)
	{
		rasterizer_submit_stream_and_declaration_flush();
	}

	return success;
}

bool rasterizer_submit_vertex_declaration(long vertex_declaration_index)
{
	rasterizer_vertex_declaration const *declaration= rasterizer_vertex_get_declaration(vertex_declaration_index);

	c_gpu_frontend &frontend = submit_globals.gpu_frontend;
	frontend.m_streams_dirty = true;
	frontend.m_declarations_dirty = true;
	frontend.clear_streams();
	memset(frontend.m_shader_input_declarations, 0, sizeof(frontend.m_shader_input_declarations));
	memset(&frontend.m_submitted_decl_fast, 0, sizeof(frontend.m_submitted_decl_fast));
	frontend.m_submitted_decl_fast.m_submitted_stream_count= 0;
	submit_globals.gpu_frontend.set_shader_input_declaration(declaration, 0);
	submit_globals.gpu_frontend.resolve();

	return true;
}

bool vertex_declaration_compare(void const *key1, void const *key2)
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

	return *(__int64 const *)declaration1->m_declaration_indices==*(__int64 const *)declaration2->m_declaration_indices &&
		declaration1->m_shader_hash == declaration2->m_shader_hash;
}

void vertex_declaration_delete(s_submitted_declaration const *key, ID3D11InputLayout **data)
{
	s_submitted_declaration *submitted_declaration= (s_submitted_declaration *)key;
	ID3D11InputLayout *declaration;

	delete submitted_declaration;
	declaration= *data;

	((IUnknown *)declaration)->Release();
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

bool rasterizer_submit_viewport(D3D11_VIEWPORT const *viewport)
{
	rasterizer_get_context()->RSSetViewports(1, viewport);
	return true;
}

struct D3D11_SHADER_RESOURCE_VIEW_DESC
{
	UINT Format;
	D3D_SRV_DIMENSION ViewDimension;
	union
	{
		struct
		{
			UINT MostDetailedMip;
			UINT MipLevels;
			UINT FirstArraySlice;
			UINT ArraySize;
		} Texture2DArray;
		struct { UINT MostDetailedMip; UINT MipLevels; } Texture3D;
		struct { UINT MostDetailedMip; UINT MipLevels; } TextureCube;
	};
};

bool rasterizer_disable_volume_and_cube_textures(void)
{
	for (long stage = 0; stage < 8; stage++)
	{
		ID3D11ShaderResourceView *texture = submit_globals.last_textures[stage];
		if (texture)
		{
			D3D11_SHADER_RESOURCE_VIEW_DESC desc;
			texture->GetDesc(&desc);
			if (desc.ViewDimension == D3D_SRV_DIMENSION_TEXTURE3D || desc.ViewDimension == D3D_SRV_DIMENSION_TEXTURECUBE)
				rasterizer_submit_texture(stage, NULL);
		}
	}
	return true;
}

unsigned long vertex_declaration_hash(void const *key);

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
		submit_globals.gpu_frontend.m_vertex_declarations.create("vertex declarations", 37, 1024, vertex_declaration_hash, vertex_declaration_compare, THIS_FILE, 414, g_system_allocation);
		submit_globals.gpu_frontend.m_vertex_declaration_stream_count = 0;
		memset(submit_globals.last_textures, 0, sizeof(submit_globals.last_textures));
		first_time= false;
	}
}

void rasterizer_submit_reset(void)
{
	c_gpu_frontend &frontend = submit_globals.gpu_frontend;
	frontend.m_shader_dirty = true;
	frontend.m_vertex_declaration = NULL;
	for (long stream_index = 0; stream_index < 8; stream_index++)
		frontend.m_shader_input_declarations[stream_index] = NULL;
	memset(&frontend.m_submitted_decl_fast, 0, sizeof(frontend.m_submitted_decl_fast));
	memset(submit_globals.last_textures, 0, sizeof(submit_globals.last_textures));
}

void rasterizer_report_shader_code(void const *code, long length);

__declspec(noinline) void c_gpu_frontend::resolve(void)
{
	if (m_declarations_dirty || m_submitted_decl_fast.m_submitted_stream_count != m_vertex_declaration_stream_count || m_submitted_decl_fast.m_shader_hash != m_shader_hash)
	{
		ID3D11InputLayout *handle = NULL;
		m_submitted_decl_fast.m_shader_hash = m_shader_hash;
		if (!m_vertex_declarations.find(&m_submitted_decl_fast, &handle))
		{
			s_vertex_elements declaration;
			build_declaration(&declaration);
			if (declaration.count > 0)
			{
				HRESULT hr = global_d3d->CreateInputLayout(declaration.elements, declaration.count, m_shader_code, (UINT)m_shader_code_length, &handle);
				if (hr < 0)
				{
					error(_error_silent, "rasterizer: c_gpu_frontend::resolve: CreateVertexDeclaration failed with hr == 0x%08x", hr);
					error(_error_silent, "=== Vertex Shader (0x%08X)", m_shader_hash);
					rasterizer_report_shader_code(m_shader_code, m_shader_code_length);
					handle = NULL;
				}
				else if (handle)
				{
					s_submitted_declaration *key = new s_submitted_declaration;
					memcpy(key, &m_submitted_decl_fast, sizeof(m_submitted_decl_fast));
					bool added = m_vertex_declarations.add(key, &handle);
					match_assert(THIS_FILE, 592, added);
				}
			}
		}

		if (handle != m_vertex_declaration)
		{
			rasterizer_get_context()->IASetInputLayout(handle);
			m_vertex_declaration_stream_count = m_submitted_decl_fast.m_submitted_stream_count;
			m_vertex_declaration = handle;
		}
		m_declarations_dirty = false;
	}

	if (m_streams_dirty)
	{
		if (m_submitted_decl_fast.m_submitted_stream_count > 0)
		{
			match_assert(THIS_FILE, 619, m_submitted_decl_fast.m_submitted_stream_count>=0 && m_submitted_decl_fast.m_submitted_stream_count<k_shader_input_count);
			for (long stream_index = 0; stream_index < m_submitted_decl_fast.m_submitted_stream_count; stream_index++)
			{
				match_assert(THIS_FILE, 623, m_stream_inputs_vb[stream_index]!=NULL);
				m_stream_dirty[stream_index] = false;
			}
			rasterizer_get_context()->IASetVertexBuffers(0, m_submitted_decl_fast.m_submitted_stream_count, m_stream_inputs_vb, (UINT const *)m_stream_inputs_stride, (UINT const *)m_stream_inputs_offset);
		}
		m_streams_dirty = false;
	}

	if (m_shader_dirty)
	{
		rasterizer_get_context()->VSSetShader(m_shader, NULL, 0);
		m_shader_dirty = false;
	}
	m_submitted_decl_fast.m_submitted_stream_count = 0;
}

enum { k_multiple_streams_error_period = 1000 };
long rasterizer_get_hardware_vertex_format(long type);

__declspec(noinline) void c_gpu_frontend::build_declaration(s_vertex_elements *declaration)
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
				match_assert(THIS_FILE, 306, mapping<_countof(stream_declaration->register_mappings));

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
					long found_element_index= NONE;

					for (long element_index= 0; element_index<declaration->count && !found; element_index++)
					{
						if (declaration->elements[element_index].SemanticName==rasterizer_vertex_attribute_get_usage(register_mapping->attribute) &&
							declaration->elements[element_index].SemanticIndex==rasterizer_vertex_attribute_get_usage_index(register_mapping->attribute))
						{
							found= true;
							found_element_index= element_index;
						}
					}

					if (found)
					{
						if (multiple_streams_error_count==0)
						{
							error(_error_silent, "multiple vertex streams providing same attribute");
							error(_error_silent, "ATTR S:%i M:%i A:%i F:%i (%s%i) == [%i] %s%i S:%i", stream_index, mapping, register_mapping->attribute, register_mapping->format,
								rasterizer_vertex_attribute_get_usage(register_mapping->attribute), rasterizer_vertex_attribute_get_usage_index(register_mapping->attribute),
								found_element_index, declaration->elements[found_element_index].SemanticName, declaration->elements[found_element_index].SemanticIndex, declaration->elements[found_element_index].InputSlot);
						}
						multiple_streams_error_count= (multiple_streams_error_count + 1) % k_multiple_streams_error_period;
					}
					else
					{
						declaration->elements[declaration->count].InputSlot= stream_index;
						declaration->elements[declaration->count].InputSlotClass= 0;
						declaration->elements[declaration->count].InstanceDataStepRate= 0;
						declaration->elements[declaration->count].AlignedByteOffset= offset;
						declaration->elements[declaration->count].Format= rasterizer_get_hardware_vertex_format(register_mapping->format);
						declaration->elements[declaration->count].SemanticName= rasterizer_vertex_attribute_get_usage(register_mapping->attribute);
						declaration->elements[declaration->count].SemanticIndex= rasterizer_vertex_attribute_get_usage_index(register_mapping->attribute);
						declaration->count++;
					}

					offset+= rasterizer_vertex_get_stride_from_format(register_mapping->format);
				}
			}
		}
	}

	static D3D11_INPUT_ELEMENT_DESC const end= {};
	memcpy(&declaration->elements[declaration->count], &end, sizeof(end));
	declaration->shader_hash= m_shader_hash;
}

extern long g_rasterizer_z_target_mode;
extern ID3D11RenderTargetView *global_d3d_surface_render_primary;
extern ID3D11RenderTargetView *global_d3d_surface_render_z_as_target_z;
extern bool rasterizer_defer_render_targets;

bool rasterizer_submit_render_target(void const *target, void const *z_stencil, bool tiled)
{
	ID3D11RenderTargetView *targets[2];
	if (target == (void const *)NONE)
		targets[0] = (ID3D11RenderTargetView *)submit_globals.last_target;
	else
	{
		targets[0] = (ID3D11RenderTargetView *)target;
		submit_globals.last_target = target;
	}

	UINT count;
	if (g_rasterizer_z_target_mode == 2 && target == global_d3d_surface_render_primary)
	{
		submit_globals.last_target1 = global_d3d_surface_render_z_as_target_z;
		targets[1] = global_d3d_surface_render_z_as_target_z;
		count = 2;
	}
	else
	{
		count = 1;
		if (submit_globals.last_target1)
		{
			submit_globals.last_target1 = NULL;
			targets[1] = NULL;
			count = 2;
		}
	}

	if (z_stencil == (void const *)NONE)
		z_stencil = submit_globals.last_z_stencil;
	else if (submit_globals.last_z_stencil != z_stencil)
		submit_globals.last_z_stencil = z_stencil;
	submit_globals.last_tiled = tiled;
	if (!rasterizer_defer_render_targets)
		rasterizer_get_context()->OMSetRenderTargets(count, targets, (ID3D11DepthStencilView *)z_stencil);
	return true;
}

void rasterizer_submit_clear_render_target(void)
{
	D3D11_VIEWPORT viewport;
	D3D11_VIEWPORT saved;
	viewport.TopLeftX = 0;
	viewport.TopLeftY = 0;
	viewport.Width = (float)rasterizer_get_target_width();
	viewport.Height = (float)rasterizer_get_target_height();
	viewport.MinDepth = 0.0f;
	viewport.MaxDepth = 1.0f;
	UINT count = 1;
	rasterizer_get_context()->RSGetViewports(&count, &saved);
	rasterizer_get_context()->RSSetViewports(1, &viewport);
	if (submit_globals.last_target)
	{
		float color[4] = { 0, 0, 0, 1 };
		rasterizer_get_context()->ClearRenderTargetView((ID3D11RenderTargetView *)submit_globals.last_target, color);
	}
	if (submit_globals.last_z_stencil)
		rasterizer_get_context()->ClearDepthStencilView((ID3D11DepthStencilView *)submit_globals.last_z_stencil, 3, 1.0f, 0);
	rasterizer_get_context()->RSSetViewports(1, &saved);
}

void rasterizer_submit_refresh(void)
{
	rasterizer_get_context()->PSGetShaderResources(0, 8, submit_globals.last_textures);
	for (long stage = 0; stage < 8; stage++)
	{
		if (submit_globals.last_textures[stage])
			submit_globals.last_textures[stage]->Release();
	}

	c_gpu_frontend &frontend = submit_globals.gpu_frontend;
	frontend.m_shader_dirty = true;
	frontend.m_shader = NULL;
	frontend.m_declarations_dirty = true;
	frontend.m_streams_dirty = true;
	for (long stream_index = 0; stream_index < frontend.m_submitted_decl_fast.m_submitted_stream_count; stream_index++)
	{
		frontend.m_stream_dirty[stream_index] = true;
		frontend.m_stream_inputs_vb[stream_index] = NULL;
	}
	frontend.m_vertex_declaration = NULL;
	for (long stream_index = 0; stream_index < 8; stream_index++)
		frontend.m_shader_input_declarations[stream_index] = NULL;
	memset(&frontend.m_submitted_decl_fast, 0, sizeof(frontend.m_submitted_decl_fast));
}

void rasterizer_submit_reset_device(void)
{
	memset(submit_globals.last_textures, 0, sizeof(submit_globals.last_textures));
	rasterizer_get_context()->PSSetShaderResources(0, 8, submit_globals.last_textures);
	c_gpu_frontend &frontend = submit_globals.gpu_frontend;
	frontend.m_shader_dirty = true;
	frontend.m_declarations_dirty = true;
	frontend.m_streams_dirty = true;
	for (long stream_index = 0; stream_index < frontend.m_submitted_decl_fast.m_submitted_stream_count; stream_index++)
		frontend.m_stream_dirty[stream_index] = true;
	frontend.m_vertex_declaration = NULL;
	for (long stream_index = 0; stream_index < 8; stream_index++)
		frontend.m_shader_input_declarations[stream_index] = NULL;
	memset(&frontend.m_submitted_decl_fast, 0, sizeof(frontend.m_submitted_decl_fast));
}
