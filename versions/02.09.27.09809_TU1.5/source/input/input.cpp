/* ---------- headers */

#include "cseries/cseries.h"
#include "input/input.h"
#include "input/input_xbox.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\input\\input.cpp"

/* ---------- public code */

bool input_any_controller_button_down(e_gamepad_button button)
{
	bool button_down = false;

	match_assert(THIS_FILE, 16, (button >= 0) && (button < NUMBER_OF_GAMEPAD_BUTTONS));

	for (e_controller_index controller_index = first_controller(); controller_index != k_no_controller; controller_index = next_controller(controller_index))
	{
		gamepad_state const *gamepad = input_get_gamepad_state(controller_index);

		if (gamepad && gamepad->button_frames[button])
		{
			button_down = true;
		}
	}

	return button_down;
}

e_controller_index gamepad_from_memory_unit(e_memory_unit mu)
{
	e_controller_index controller_index;

	match_assert(THIS_FILE, 38, mu!=_memory_unit_hard_drive);

	controller_index = (e_controller_index)((mu - k_number_of_default_memory_units) * k_memory_unit_slots_per_gamepad / k_number_of_controllers);

	match_assert(THIS_FILE, 40, 0<=controller_index && controller_index<k_number_of_controllers);

	return controller_index;
}
