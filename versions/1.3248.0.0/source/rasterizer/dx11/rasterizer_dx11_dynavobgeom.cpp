#include "mcc/vista.h"

#include "cseries/cseries.h"
#undef memcpy
#include "rasterizer/rasterizer.h"

enum
{
	k_screen_quad_vertex_count = 4
};

bool screen_quad_build_vertices(
	void *data,
	unsigned long size,
	void *context)
{
	memcpy(data, context, k_screen_quad_vertex_count * sizeof(dynamic_screen_vertex));

	return true;
}
