/* ---------- headers */

#include "stdafx.h"
#include "sapien/editor_facade.h"

#include <stack>

#include "math/real_math.h"
#include "sapien/editor_facade_interface.h"

/* ---------- globals */

/* what the views showed, while a map is unloaded for a moment */
static std::stack<void *> ui_states;

/* ---------- code */

void editor_facade_push_ui_state(void)
{
	void *current_ui_state;

	global_editor_facade->save_ui_state(&current_ui_state);
	global_editor_facade->dispose_from_old_map();
	ui_states.push(current_ui_state);
}

void editor_facade_pop_ui_state(void)
{
	void *old_ui_state = ui_states.top();

	global_editor_facade->initialize_for_new_map();
	global_editor_facade->restore_ui_state(&old_ui_state);
	ui_states.pop();
}

void editor_facade_delete_ui_states(void)
{
	while (!ui_states.empty())
	{
		void *old_ui_state = ui_states.top();

		global_editor_facade->delete_ui_state(&old_ui_state);
		ui_states.pop();
	}
}
