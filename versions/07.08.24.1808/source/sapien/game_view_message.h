#ifndef __GAME_VIEW_MESSAGE_H__
#define __GAME_VIEW_MESSAGE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries_platform.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "sapien/bit_vector.h"
#include "sapien/generic_blackboard.h"

/* ---------- constants */

enum e_game_view_message_type
{
	_game_view_message_left_button_down = 0,
	_game_view_message_left_button_up,
	_game_view_message_right_button_down,
	_game_view_message_right_button_up,
	_game_view_message_mouse_move,
	_game_view_message_mouse_wheel,
	_game_view_message_key_down,
	_game_view_message_set_selection,
	_game_view_message_render,
	_game_view_message_activate_selection,
	_game_view_message_update,

	NUMBER_OF_GAME_VIEW_MESSAGE_TYPES
};

/* ---------- types */

class field_information_extractor;
class game_view_interface;

struct game_view_message_descriptor
{
	game_view_message_descriptor(field_information_extractor *new_field_extractor) :
		field_extractor(new_field_extractor)
	{
	}

	field_information_extractor *field_extractor;
};

struct game_view_message
{
	game_view_message() :
		wheel_delta(0),
		key(0)
	{
	}

	long type;
	game_view_interface *view;
	field_information_extractor *field_extractor;
	bit_vector selection;
	long focus_index;
	HWND window;
	point2d mouse_position;
	rectangle2d view_bounds;
	long wheel_delta;
	real_point3d ray_origin;
	real_vector3d ray_vector;
	long key;
	bool mouse_in_view;
};

typedef self_registered_post_handler<game_view_message, game_view_message_descriptor> self_registered_game_view_message_handler;
typedef self_registered_blackboard<game_view_message, game_view_message_descriptor> game_view_message_board;

#endif // __GAME_VIEW_MESSAGE_H__
