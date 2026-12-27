/* ---------- headers */

#include "cseries/cseries.h"
#include "input/input.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\input\\input.cpp"

/* ---------- prototypes */

gamepad_state const *input_get_gamepad_state(short gamepad_index);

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
