/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_geometry.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\rasterizer\\rasterizer_geometry.cpp"

/* ---------- types */

struct OLD_dynamic_unlit_vertex
{
	real_point3d position;
	real_point2d texcoord;
	pixel32 color;
};

struct OLD_dynamic_screen_vertex
{
	real_point2d position;
	real_point2d texcoord;
	pixel32 color;
};

struct OLD_debug_vertex
{
	real_point3d position;
	pixel32 color;
};

/* ---------- code */

long OLD_rasterizer_vertex_get_size_from_type(long type)
{
	long size= 0;

	switch (type)
	{
	case _OLD_rasterizer_vertex_type_dynamic_unlit:
		size= sizeof(OLD_dynamic_unlit_vertex);
		break;
	case _OLD_rasterizer_vertex_type_dynamic_screen:
		size= sizeof(OLD_dynamic_screen_vertex);
		break;
	case _OLD_rasterizer_vertex_type_debug:
		size= sizeof(OLD_debug_vertex);
		break;
	default:
		match_unreachable(THIS_FILE, 37);
	}

	return size;
}
