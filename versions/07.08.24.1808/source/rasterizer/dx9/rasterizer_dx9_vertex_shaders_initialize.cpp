/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_errors.h"
#include "rasterizer/dx9/rasterizer_dx9_vertex_shaders.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders_initialize.h"

/* ---------- public code */

/* vertex_shader_table and its compiled code stand in a generated file, as rasterizer_dx8_vertex_shaders.cpp did in 2004 */
bool rasterizer_vertex_shaders_initialize(void)
{
	bool success= true;
	long i;

	for (i= 0; i<NUMBER_OF_VERTEX_SHADERS; i++)
	{
		RASTERIZER_DX9_CALL(global_d3d_device->CreateVertexShader(vertex_shader_table[i].code, &vertex_shader_table[i].shader));
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_vertex_shaders_initialize failed");
	}

	return success;
}

void rasterizer_vertex_shaders_dispose(void)
{
	long i;

	for (i= 0; i<NUMBER_OF_VERTEX_SHADERS; i++)
	{
		if (vertex_shader_table[i].shader)
		{
			vertex_shader_table[i].shader->Release();
			vertex_shader_table[i].shader= NULL;
		}
	}
}

#ifdef TAG_BUILD
/* Five empty functions: what the tools have of rasterizer_dx9_motion_sensor.cpp, which only the game has. The device calls the first when it is made and the second when it goes;
   the others are rasterizer_hud_motion_sensor_blip_begin, _draw and _end. The names are ours. */
void rasterizer_vertex_shaders_reset(void)
{
}

void rasterizer_vertex_shaders_unused_dispose(void)
{
}

void rasterizer_vertex_shaders_unused0(void)
{
}

void rasterizer_vertex_shaders_unused1(void)
{
}

void rasterizer_vertex_shaders_unused2(void)
{
}
#endif
