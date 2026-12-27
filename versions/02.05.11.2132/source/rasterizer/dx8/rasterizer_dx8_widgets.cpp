/* ---------- headers */

#include "cseries/cseries.h"
#include "rasterizer/dx8/rasterizer_dx8.h"
#include "rasterizer/rasterizer_widgets.h"
#include "rasterizer/xbox/rasterizer_xbox_widgets.h"

/* ---------- code */

void rasterizer_widget_begin(short type, unsigned short flags)
{
}

bool rasterizer_widget_set_texture(short stage_index, long bitmap_group_index, short sequence_index)
{
	return false;
}

void rasterizer_widget_set_tint_factor(real tint_factor)
{
}

void rasterizer_widget_set_zbuffer_enable(bool zbuffer_enable)
{
}

void rasterizer_widget_draw_sprite2d(real_point2d const *point, real radius, real_vector2d const *scale, real_vector2d const *texture_size, real rotation, unsigned long color)
{
}

void rasterizer_widget_draw_sprite3d(real_point3d const *point, real radius, real_vector2d const *scale, real rotation, unsigned long color)
{
}

void rasterizer_widget_end(void)
{
}

long rasterizer_widget_submit_occlusion_test(real_point3d const *point, real radius, long index)
{
	return 0;
}

long rasterizer_widget_get_occlusion_test_result(long index)
{
	return 0;
}

void rasterizer_widget_submit(long object_index, long widget_index, real_point3d const *centroid, void (*render_proc)(long, long))
{
}
