/* ---------- headers */

#include "cseries/cseries.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"

/* ---------- constants */

static unsigned long const k_screen_vertex_shader_code[]=
{
#include "generated/screen_vertex_shader_code.inl"
};

/* ---------- globals */

vertex_shader_desc vertex_shader_table[NUMBER_OF_VERTEX_SHADERS]=
{
	{ NULL, k_screen_vertex_shader_code, (unsigned long)NONE, sizeof(k_screen_vertex_shader_code), NONE }
};
