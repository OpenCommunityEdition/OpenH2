#include "mcc/vista.h"

/*
NEW_HUD_WAYPOINTS.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "game/players.h"
#include "interface/hud.h"
#include "interface/hud_definitions.h"
#include "interface/new_hud.h"
#include "interface/new_hud_definitions.h"
#include "interface/new_hud_draw.h"
#include "interface/new_hud_waypoints.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\new_hud_waypoints.cpp"

static real const k_waypoint_icon_size = 64.0f;
static real const k_waypoint_edge_size = 32.0f;

/* ---------- types */

struct s_waypoint_render_data
{
	real_vector2d direction;
	real_point2d screen_position;
	real arrow_offset;
	bool offscreen;
	bool clamp_to_edge;
	bool occluded;
	bool fading_offscreen;
	real offscreen_fraction;
	real distance;
	real scale;
};

/* ---------- prototypes */

void draw_waypoint_border(s_waypoint_arrow_draw_data *draw_data, s_waypoint_render_data *render_data, real arrow_height, long icon_count);

/* ---------- private code */

void draw_waypoint_border(s_waypoint_arrow_draw_data *draw_data, s_waypoint_render_data *render_data, real arrow_height, long icon_count)
{
	if (hud_globals != NULL &&
		draw_data->arrow_index >= 0 &&
		draw_data->arrow_index < hud_globals->waypoint_arrows.count &&
		draw_data->draw_border)
	{
		s_new_hud_waypoint_arrow_definition *arrow_definition = TAG_BLOCK_GET_ELEMENT(&hud_globals->waypoint_arrows, draw_data->arrow_index, s_new_hud_waypoint_arrow_definition);
		if (arrow_definition->bitmap.index != NONE &&
			arrow_definition->shader.index != NONE &&
			arrow_definition->border_bitmap.index != NONE &&
			!render_data->offscreen &&
			icon_count != 0)
		{
			real half_icon = k_waypoint_icon_size / 2.0f;
			real_point2d center;
			set_real_point2d(&center, render_data->screen_position.x, render_data->screen_position.y - (arrow_height + 1.0f + render_data->scale * half_icon));

			real_rectangle2d rect;
			set_real_rectangle2d(
				&rect,
				center.x - (render_data->scale * (icon_count > 1 ? k_waypoint_icon_size : half_icon) + 1.0f),
				center.x + (render_data->scale * (icon_count > 1 ? k_waypoint_icon_size : half_icon) + 1.0f),
				center.y - (render_data->scale * half_icon + 1.0f),
				center.y + (render_data->scale * half_icon + 1.0f));

			new_hud_global_shader_data.primary_color = draw_data->primary_color;
			new_hud_global_shader_data.secondary_color = draw_data->secondary_color;
			new_hud_global_shader_data.offscreen_amount = 0.0f;
			new_hud_global_shader_data.arrow_t = draw_data->theta;
			if (draw_data->force_full_alpha)
			{
				new_hud_global_shader_data.alpha = draw_data->alpha * new_hud_global_shader_data.user_alpha[render.user_index];
			}
			else
			{
				new_hud_global_shader_data.alpha = render_data->offscreen ? 0.0f : (1.0f - render_data->offscreen_fraction) * draw_data->alpha * new_hud_global_shader_data.user_alpha[render.user_index];
			}

			{
				real_rectangle2d corner_uv;
				corner_uv.x0 = 0.0f;
				corner_uv.x1 = 1.0f;
				corner_uv.y0 = 0.0f;
				corner_uv.y1 = 0.5f;

				long index;
				for (index = 0; index < 4; index++)
				{
					bool top = index < 2;
					real_point2d quad[4];
					bool right = index == 1 || index == 2;
					real_point2d corner;
					corner.x = right ? rect.x1 : rect.x0;
					corner.y = top ? rect.y0 : rect.y1;
					set_real_point2d(&quad[0], corner.x + (right ? 2.0f : -2.0f), corner.y + (top ? -2.0f : 2.0f));
					set_real_point2d(&quad[1], corner.x, corner.y + (top ? -2.0f : 2.0f));
					set_real_point2d(&quad[2], corner.x, corner.y);
					set_real_point2d(&quad[3], corner.x + (right ? 2.0f : -2.0f), corner.y);
					new_hud_draw_bitmap_quad(quad, arrow_definition->border_bitmap.index, 0, &corner_uv, arrow_definition->shader.index);
				}
			}

			{
				real_rectangle2d edge_uv;
				edge_uv.x0 = 0.0f;
				edge_uv.x1 = 1.0f;
				edge_uv.y0 = 0.5f;
				edge_uv.y1 = 1.0f;

				real_point2d edge_quad[4];
				set_real_point2d(&edge_quad[0], rect.x0, rect.y0 - 2.0f);
				set_real_point2d(&edge_quad[1], rect.x1, rect.y0 - 2.0f);
				set_real_point2d(&edge_quad[2], rect.x1, rect.y0);
				set_real_point2d(&edge_quad[3], rect.x0, rect.y0);
				new_hud_draw_bitmap_quad(edge_quad, arrow_definition->border_bitmap.index, 0, &edge_uv, arrow_definition->shader.index);

				set_real_point2d(&edge_quad[0], rect.x1, rect.y0);
				set_real_point2d(&edge_quad[1], rect.x1 + 2.0f, rect.y0);
				set_real_point2d(&edge_quad[2], rect.x1 + 2.0f, rect.y1);
				set_real_point2d(&edge_quad[3], rect.x1, rect.y1);
				new_hud_draw_bitmap_quad(edge_quad, arrow_definition->border_bitmap.index, 0, &edge_uv, arrow_definition->shader.index);

				set_real_point2d(&edge_quad[0], rect.x0, rect.y0);
				set_real_point2d(&edge_quad[1], rect.x0 - 2.0f, rect.y0);
				set_real_point2d(&edge_quad[2], rect.x0 - 2.0f, rect.y1);
				set_real_point2d(&edge_quad[3], rect.x0, rect.y1);
				new_hud_draw_bitmap_quad(edge_quad, arrow_definition->border_bitmap.index, 0, &edge_uv, arrow_definition->shader.index);

				set_real_point2d(&edge_quad[0], rect.x0, rect.y1 + 2.0f);
				set_real_point2d(&edge_quad[1], center.x - render_data->scale * 0.5f * k_waypoint_icon_size + 1.0f, rect.y1 + 2.0f);
				set_real_point2d(&edge_quad[2], center.x - render_data->scale * 0.5f * k_waypoint_icon_size + 1.0f, rect.y1);
				set_real_point2d(&edge_quad[3], rect.x0, rect.y1);
				new_hud_draw_bitmap_quad(edge_quad, arrow_definition->border_bitmap.index, 0, &edge_uv, arrow_definition->shader.index);

				set_real_point2d(&edge_quad[0], rect.x1, rect.y1 + 2.0f);
				set_real_point2d(&edge_quad[1], center.x + render_data->scale * 0.5f * k_waypoint_icon_size, rect.y1 + 2.0f);
				set_real_point2d(&edge_quad[2], center.x + render_data->scale * 0.5f * k_waypoint_icon_size, rect.y1);
				set_real_point2d(&edge_quad[3], rect.x1, rect.y1);
				new_hud_draw_bitmap_quad(edge_quad, arrow_definition->border_bitmap.index, 0, &edge_uv, arrow_definition->shader.index);
			}
		}
	}
}
