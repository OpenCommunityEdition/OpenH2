#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/director.h"
#include "game/game_time.h"
#include "game/materials.h"
#include "game/players.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "physics/breakable_surfaces.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_debug.h"
#include "physics/collision_features.h"
#include "physics/collision_models.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum e_collision_debug_status_lines
{
	_collision_debug_status_line_type = 0,
	_collision_debug_status_line_material_name,
	_collision_debug_status_line_plane,
	_collision_debug_status_line_surface,
	_collision_debug_status_line_collision_point,
	_collision_debug_status_line_collision_plane,
	_collision_debug_status_line_collision_slope,
	_collision_debug_status_line_collision_steepest_slope,
	_collision_debug_status_line_collision_distance,
	k_collision_debug_status_lines_count
};

/* ---------- globals */

bool g_collision_debug_status_lines_render = false;
s_status_line g_collision_debug_status_lines[k_collision_debug_status_lines_count];

/* ---------- public code */

void collision_debug_initialize(void)
{
	status_lines_initialize(g_collision_debug_status_lines, &g_collision_debug_status_lines_render, NUMBEROF(g_collision_debug_status_lines));
	status_lines_set_flags(g_collision_debug_status_lines, _status_line_left_justify_bit, true, NUMBEROF(g_collision_debug_status_lines));
}

void collision_debug_dispose(void)
{
}
