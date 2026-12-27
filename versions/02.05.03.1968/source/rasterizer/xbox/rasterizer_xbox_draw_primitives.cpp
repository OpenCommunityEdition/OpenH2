/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_draw_primitives.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\rasterizer\\xbox\\rasterizer_xbox_draw_primitives.cpp"

enum
{
	k_fullscreen_quad_vertex_count = 4,
	k_fullscreen_quad_highest_vertex_register = 15
};

/* The w of a position is computed rather than fixed at one. */
#define FULLSCREEN_QUAD_POSITION_UNIT_W false

/* ---------- code */

void rasterizer_draw_fullscreen_quad(real_rectangle2d const *bounds, fullscreen_quad_callback setup, fullscreen_quad_get_register_callback get_register, fullscreen_quad_callback cleanup, void *data)
{
	bool draw = true;
	long vertex_index;

	match_assert(THIS_FILE, 23, get_register);

	if (setup)
	{
		draw = setup(data);
	}

	if (draw)
	{
		real_point2d locations[k_fullscreen_quad_vertex_count] =
		{
			{ 0.0f, 0.0f },
			{ 0.0f, 1.0f },
			{ 1.0f, 1.0f },
			{ 1.0f, 0.0f }
		};

		rasterizer_synchronize_textures();

		global_d3d_device->Begin(D3DPT_TRIANGLEFAN);
		for (vertex_index = 0; vertex_index < k_fullscreen_quad_vertex_count; vertex_index++)
		{
			for (long register_index = k_fullscreen_quad_highest_vertex_register; register_index >= 0; register_index--)
			{
				real_vector4d value;

				if (get_register(register_index, bounds, &locations[vertex_index], &value, data))
				{
					global_d3d_device->SetVertexData4f(register_index == 0 ? D3DVSDE_VERTEX : register_index, value.i, value.j, value.k, value.l);
				}
			}
		}
		global_d3d_device->End();
	}

	if (cleanup)
	{
		cleanup(data);
	}
}

void rasterizer_fullscreen_quad_set_position(real_rectangle2d const *bounds, real_point2d const *location, real z, real_vector4d *output)
{
	match_assert(THIS_FILE, 75, bounds);
	match_assert(THIS_FILE, 76, location);
	match_assert(THIS_FILE, 77, output);

	output->i = 0.5f + bounds->x0 + (bounds->x1 - bounds->x0) * location->x;
	output->j = 0.5f + bounds->y0 + (bounds->y1 - bounds->y0) * location->y;
	output->k = rasterizer_distance_to_z_value(z, _rasterizer_z_value_z_buffer);
	output->l = FULLSCREEN_QUAD_POSITION_UNIT_W ? 1.0f : rasterizer_distance_to_z_value(z, _rasterizer_z_value_w_buffer);
}

void rasterizer_fullscreen_quad_set_fullscreen_texture(real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output)
{
	match_assert(THIS_FILE, 91, bounds);
	match_assert(THIS_FILE, 92, location);
	match_assert(THIS_FILE, 93, output);

	output->i = 0.5f + bounds->x0 + (bounds->x1 - bounds->x0) * location->x;
	output->j = 0.5f + bounds->y0 + (bounds->y1 - bounds->y0) * location->y;
	output->k = 0.0f;
	output->l = 1.0f;
}
