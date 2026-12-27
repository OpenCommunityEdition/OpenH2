#ifndef __CAMERA_POINT_GAME_VIEW_MESSAGE_HANDLER_H__
#define __CAMERA_POINT_GAME_VIEW_MESSAGE_HANDLER_H__
#pragma once

/* ---------- constants */

/* global_camera_point_editing_flags_value */
enum
{
	_camera_point_editing_edit_selected_bit = 0,

	NUMBER_OF_CAMERA_POINT_EDITING_FLAGS
};

/* ---------- types */

struct flags_definition;

/* ---------- globals */

extern flags_definition camera_point_editing_flags_definition;
extern unsigned long global_camera_point_editing_flags_value;

#endif // __CAMERA_POINT_GAME_VIEW_MESSAGE_HANDLER_H__
