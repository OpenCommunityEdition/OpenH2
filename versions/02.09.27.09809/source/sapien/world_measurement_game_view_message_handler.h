#ifndef __WORLD_MEASUREMENT_GAME_VIEW_MESSAGE_HANDLER_H__
#define __WORLD_MEASUREMENT_GAME_VIEW_MESSAGE_HANDLER_H__
#pragma once

/* ---------- headers */

#include "physics/collisions.h"
#include "sapien/game_view_message.h"

/* ---------- types */

/* Lets the user drag two points over the world, one with each button of the mouse; what lies between them is shown by the derived class. */
class c_world_measurement_game_view_message_handler : public self_registered_game_view_message_handler
{
protected:
	enum
	{
		k_point_count = 2
	};

	virtual void cleanup_handler()
	{
		active_point_index = NONE;
		valid_point_flags = 0;
	}

	virtual void process_post(game_view_message const &message)
	{
		switch (message.type)
		{
		case _game_view_message_left_button_down:
		case _game_view_message_left_button_up:
		case _game_view_message_right_button_down:
		case _game_view_message_right_button_up:
		case _game_view_message_mouse_move:
			switch (message.type)
			{
			case _game_view_message_left_button_down:
				active_point_index = 0;
				break;

			case _game_view_message_right_button_down:
				active_point_index = 1;
				break;
			}

			if (IN_RANGE(active_point_index, 0, k_point_count - 1))
			{
				collision_result collision;
				unsigned long collision_flags = get_collision_flags();

				if (collision_test_vector(collision_flags, &message.ray_origin, &message.ray_vector, NONE, NONE, &collision))
				{
					points[active_point_index] = collision.point;
					valid_point_flags |= FLAG(active_point_index);
				}
				else
				{
					valid_point_flags &= ~FLAG(active_point_index);
				}
			}

			switch (message.type)
			{
			case _game_view_message_left_button_up:
			case _game_view_message_right_button_up:
				active_point_index = NONE;
				break;
			}
			break;

		case _game_view_message_render:
			render_points(points, k_point_count, valid_point_flags);
			break;
		}
	}

	virtual unsigned long get_collision_flags() = 0;
	virtual void render_points(real_point3d const *points, long point_count, unsigned long valid_point_flags) = 0;

	long active_point_index;
	unsigned long valid_point_flags;
	real_point3d points[k_point_count];
};

#endif // __WORLD_MEASUREMENT_GAME_VIEW_MESSAGE_HANDLER_H__
