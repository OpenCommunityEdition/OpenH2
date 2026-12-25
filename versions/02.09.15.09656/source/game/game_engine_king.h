#ifndef __GAME_ENGINE_KING_H__
#define __GAME_ENGINE_KING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_engine.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"

/* ---------- constants */

enum
{
	k_maximum_hills = 8,
	k_maximum_hill_netpoints = 16,
	k_maximum_hill_splines = 8,
	k_maximum_hill_points = 32,
	k_dynamic_quad_color_count = 4
};

/* ---------- forward declarations */

struct s_spawn_influencer_proxy_collection;
struct s_rendered_geometry;
class c_game_engine;

/* ---------- types */

class c_king_hill
{
public:
	void initialize(long hill_index);
	void update();
	void render();
	bool valid();
	void render_nav_points(long user_index);
	bool player_in_hill(long player_index);
	void build_starting_location_influencers(long player_index, s_spawn_influencer_proxy_collection *influencers);

private:
	void get_netpoint_positions(real_point3d positions[]);
	void get_spline_control_points(real_point3d const positions[], long spline_index, real_point3d *control_points);
	void compute_test_shell(long hill_index);

	friend void king_hill_opaque_render_proc(long shader_index, short part_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry const *geometry);

	c_static_array<long, k_maximum_hill_netpoints> m_netpoint_indices;
	c_static_array<long, k_maximum_hill_splines> m_spline_point_counts;
	long m_netpoint_count;
	c_static_array<real_point2d, k_maximum_hill_points> m_points;
	real_point3d m_center;
	real m_radius;
	real m_bottom;
	real m_top;
	real m_perimeter;
};

struct s_king_globals
{
	c_king_hill hill;
	c_static_array<long, k_multiplayer_team_count> team_ticks_in_hill;
	long hill_index;
	long hill_timer;
	word players_in_hill;
	c_static_array<real_rgb_color, k_dynamic_quad_color_count> dynamic_quad_colors;
};

/* ---------- prototypes */

void game_engine_king_set_hill(long hill_index);

/* ---------- globals */

extern c_game_engine *king_engine;

#endif // __GAME_ENGINE_KING_H__
