/* ---------- headers */

#include "stdafx.h"
#include "sapien/squad_visual_info.h"

#include "math/real_math.h"
#include "sapien/game_view_interface.h"

/* ---------- code */

/* The squads are gone with the AI: nothing is drawn. */

void squad_visual_info::reset()
{
	m_squad = NULL;
}

void squad_visual_info::render()
{
	if (m_squad)
	{
		real_point3d camera_pos;

		global_game_view->get_camera_position(&camera_pos);
	}
}
