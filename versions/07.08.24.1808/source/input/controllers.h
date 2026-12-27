#ifndef __CONTROLLERS_H__
#define __CONTROLLERS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

#define CONTROLLERS_H "e:\\h2v\\main\\source\\input\\controllers.h"

enum e_controller_index
{
	_controller0 = 0,
	_controller1,
	_controller2,
	_controller3,
	k_number_of_controllers,
	k_no_controller = NONE,
	k_any_controller = 0xFF
};

/* ---------- public code */

inline e_controller_index first_controller(void)
{
	return _controller0;
}

inline e_controller_index next_controller(e_controller_index controller_index)
{
	e_controller_index next_controller_index = k_no_controller;

	match_assert(CONTROLLERS_H, 43, controller_index==k_no_controller || (controller_index>=0 && controller_index<k_number_of_controllers));

	if (controller_index >= 0 && controller_index < k_number_of_controllers - 1)
	{
		next_controller_index = (e_controller_index)(controller_index + 1);
	}

	return next_controller_index;
}

#endif // __CONTROLLERS_H__
