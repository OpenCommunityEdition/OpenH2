/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "rasterizer/dx8/rasterizer_dx8.h"
#include "rasterizer/dx8/rasterizer_dx8_errors.h"
#include "rasterizer/dx8/rasterizer_dx8_vertex_shaders.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_buffers.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders_initialize.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\rasterizer\\dx8\\rasterizer_dx8_vertex_shaders_initialize.cpp"

/* ---------- globals */

static unsigned long vertex_declaration_debug[]=
{
	D3DVSD_STREAM(0),
	D3DVSD_REG(0, D3DVSDT_FLOAT3),
	D3DVSD_REG(9, D3DVSDT_D3DCOLOR),
	D3DVSD_END()
};

static unsigned long vertex_declaration_screen[]=
{
	D3DVSD_STREAM(0),
	D3DVSD_REG(0, D3DVSDT_FLOAT2),
	D3DVSD_REG(3, D3DVSDT_FLOAT2),
	D3DVSD_REG(9, D3DVSDT_D3DCOLOR),
	D3DVSD_END()
};

static unsigned long vertex_declaration_model_fakelight[]=
{
	D3DVSD_STREAM(0),
	D3DVSD_REG(0, D3DVSDT_FLOAT3),
	D3DVSD_REG(1, D3DVSDT_D3DCOLOR),
	D3DVSD_STREAM(2),
	D3DVSD_REG(3, D3DVSDT_FLOAT2),
	D3DVSD_STREAM(3),
	D3DVSD_REG(4, D3DVSDT_FLOAT3),
	D3DVSD_REG(5, D3DVSDT_FLOAT3),
	D3DVSD_REG(6, D3DVSDT_FLOAT3),
	D3DVSD_END()
};

static unsigned long vertex_declaration_unknown3[]=
{
	D3DVSD_STREAM(0),
	D3DVSD_REG(0, D3DVSDT_FLOAT3),
	D3DVSD_REG(1, D3DVSDT_D3DCOLOR),
	D3DVSD_END()
};

static unsigned long vertex_declaration_environment_fakelight[]=
{
	D3DVSD_STREAM(0),
	D3DVSD_REG(0, D3DVSDT_FLOAT3),
	D3DVSD_STREAM(2),
	D3DVSD_REG(3, D3DVSDT_FLOAT2),
	D3DVSD_STREAM(3),
	D3DVSD_REG(4, D3DVSDT_FLOAT3),
	D3DVSD_REG(5, D3DVSDT_FLOAT3),
	D3DVSD_REG(6, D3DVSDT_FLOAT3),
	D3DVSD_END()
};

static unsigned long vertex_declaration_instanced_geometry_fakelight[]=
{
	D3DVSD_STREAM(0),
	D3DVSD_REG(0, D3DVSDT_FLOAT3),
	D3DVSD_STREAM(2),
	D3DVSD_REG(3, D3DVSDT_FLOAT2),
	D3DVSD_STREAM(3),
	D3DVSD_REG(4, D3DVSDT_FLOAT3),
	D3DVSD_REG(5, D3DVSDT_FLOAT3),
	D3DVSD_REG(6, D3DVSDT_FLOAT3),
	D3DVSD_END()
};

static unsigned long vertex_declaration_decorator_model[]=
{
	D3DVSD_STREAM(0),
	D3DVSD_REG(0, D3DVSDT_FLOAT3),
	D3DVSD_REG(4, D3DVSDT_FLOAT3),
	D3DVSD_REG(6, D3DVSDT_FLOAT3),
	D3DVSD_REG(5, D3DVSDT_FLOAT3),
	D3DVSD_REG(3, D3DVSDT_FLOAT2),
	D3DVSD_END()
};

static unsigned long vertex_declaration_decorator_decal[]=
{
	D3DVSD_STREAM(0),
	D3DVSD_REG(0, D3DVSDT_FLOAT3),
	D3DVSD_REG(3, D3DVSDT_FLOAT4),
	D3DVSD_REG(9, D3DVSDT_D3DCOLOR),
	D3DVSD_END()
};

static unsigned long vertex_declaration_decorator_sprite[]=
{
	D3DVSD_STREAM(0),
	D3DVSD_REG(0, D3DVSDT_FLOAT3),
	D3DVSD_REG(1, D3DVSDT_FLOAT3),
	D3DVSD_REG(2, D3DVSDT_FLOAT3),
	D3DVSD_REG(3, D3DVSDT_FLOAT2),
	D3DVSD_REG(4, D3DVSDT_D3DCOLOR),
	D3DVSD_END()
};

static unsigned long vertex_declaration_particle_model[]=
{
	D3DVSD_STREAM(0),
	D3DVSD_REG(0, D3DVSDT_FLOAT3),
	D3DVSD_REG(4, D3DVSDT_FLOAT3),
	D3DVSD_REG(6, D3DVSDT_FLOAT3),
	D3DVSD_REG(5, D3DVSDT_FLOAT3),
	D3DVSD_REG(3, D3DVSDT_FLOAT2),
	D3DVSD_END()
};

static unsigned long vertex_declaration_effect[]=
{
	D3DVSD_STREAM(0),
	D3DVSD_REG(0, D3DVSDT_FLOAT3),
	D3DVSD_REG(3, rasterizer_vertex_element_type_to_d3d(_vertex_element_type_float2)),
	D3DVSD_REG(9, D3DVSDT_D3DCOLOR),
	D3DVSD_END()
};

static unsigned long const vertex_declaration_particle_drawprim[]=
{
	D3DVSD_STREAM(0),
	D3DVSD_REG(0, D3DVSDT_FLOAT3),
	D3DVSD_REG(3, D3DVSDT_FLOAT3),
	D3DVSD_REG(9, D3DVSDT_D3DCOLOR),
	D3DVSD_END()
};

static unsigned long const vertex_declaration_particle[]=
{
	D3DVSD_STREAM(0),
	D3DVSD_REG(0, D3DVSDT_FLOAT4),
	D3DVSD_REG(1, D3DVSDT_FLOAT3),
	D3DVSD_SKIP(1),
	D3DVSD_REG(3, D3DVSDT_FLOAT4),
	D3DVSD_REG(5, D3DVSDT_FLOAT3),
	D3DVSD_REG(6, D3DVSDT_FLOAT1),
	D3DVSD_REG(7, D3DVSDT_FLOAT1),
	D3DVSD_SKIP(4),
	D3DVSD_SKIP(4),
	D3DVSD_REG(9, D3DVSDT_D3DCOLOR),
	D3DVSD_END()
};

/* ---------- public code */

bool rasterizer_vertex_shaders_initialize(void)
{
	short vertex_shader_index;

	for (vertex_shader_index= 0; vertex_shader_index<NUMBER_OF_VERTEX_SHADERS; vertex_shader_index++)
	{
		vertex_shader_table[vertex_shader_index].declaration= NULL;
	}

	vertex_shader_table[_vertex_shader_debug].declaration= vertex_declaration_debug;
	vertex_shader_table[_vertex_shader_screen].declaration= vertex_declaration_screen;
	vertex_shader_table[_vertex_shader_model_fakelight].declaration= vertex_declaration_model_fakelight;
	vertex_shader_table[_vertex_shader_unknown3].declaration= vertex_declaration_unknown3;
	vertex_shader_table[_vertex_shader_environment_fakelight].declaration= vertex_declaration_environment_fakelight;
	vertex_shader_table[_vertex_shader_effect].declaration= vertex_declaration_effect;
	vertex_shader_table[_vertex_shader_particle_drawprim].declaration= vertex_declaration_particle_drawprim;
	vertex_shader_table[_vertex_shader_particle_camera_facing].declaration= vertex_declaration_particle;
	vertex_shader_table[_vertex_shader_particle_direction_facing].declaration= vertex_declaration_particle;
	vertex_shader_table[_vertex_shader_particle_axis_aligned].declaration= vertex_declaration_particle;
	vertex_shader_table[_vertex_shader_instanced_geometry_fakelight].declaration= vertex_declaration_instanced_geometry_fakelight;
	vertex_shader_table[_vertex_shader_decorator_model].declaration= vertex_declaration_decorator_model;
	vertex_shader_table[_vertex_shader_decorator_decal].declaration= vertex_declaration_decorator_decal;
	vertex_shader_table[_vertex_shader_decorator_screen_sprite].declaration= vertex_declaration_decorator_sprite;
	vertex_shader_table[_vertex_shader_decorator_axis_sprite].declaration= vertex_declaration_decorator_sprite;
	vertex_shader_table[_vertex_shader_decorator_cross_sprite].declaration= vertex_declaration_decorator_sprite;
	vertex_shader_table[_vertex_shader_particle_model].declaration= vertex_declaration_particle_model;

	for (vertex_shader_index= 0; vertex_shader_index<NUMBER_OF_VERTEX_SHADERS; vertex_shader_index++)
	{
		bool success= true;

		match_assert(THIS_FILE, 193, vertex_shader_table[vertex_shader_index].declaration);
		match_assert(THIS_FILE, 194, vertex_shader_table[vertex_shader_index].code);

		RASTERIZER_DX8_CALL(IDirect3DDevice8_CreateVertexShader(global_d3d_device, (DWORD*)vertex_shader_table[vertex_shader_index].declaration, (DWORD*)vertex_shader_table[vertex_shader_index].code, (DWORD*)&vertex_shader_table[vertex_shader_index].handle, 0));
		if (!success)
		{
			error(_error_log, "### MAJOR FUCK - vertex shader #%d is fucked", vertex_shader_index);
			match_vassert(THIS_FILE, 205, false, "### MAJOR FUCK - vertex shader is fucked");
		}
	}

	return true;
}

void rasterizer_vertex_shaders_dispose(void)
{
	bool success= true;
	short vertex_shader_index;

	for (vertex_shader_index= 0; vertex_shader_index<NUMBER_OF_VERTEX_SHADERS; vertex_shader_index++)
	{
		if (vertex_shader_table[vertex_shader_index].handle!=NONE)
		{
			RASTERIZER_DX8_CALL(IDirect3DDevice8_DeleteVertexShader(global_d3d_device, (DWORD)vertex_shader_table[vertex_shader_index].handle));
			vertex_shader_table[vertex_shader_index].handle= NONE;
		}
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_vertex_shaders_dispose failed");
	}
}
