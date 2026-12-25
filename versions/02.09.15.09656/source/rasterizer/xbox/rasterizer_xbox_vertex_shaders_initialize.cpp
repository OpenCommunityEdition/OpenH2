/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders_initialize.h"

/* ---------- public code */

bool rasterizer_vertex_shaders_initialize(void)
{
	bool success= true;

	vertex_shader_table[0].vertex_declaration_index= _rasterizer_vertex_declaration_dynamic_screen;

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_vertex_shaders_initialize failed");
	}

	return success;
}

void rasterizer_vertex_shaders_dispose(void)
{
	bool success= true;

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_vertex_shaders_dispose failed");
	}
}
