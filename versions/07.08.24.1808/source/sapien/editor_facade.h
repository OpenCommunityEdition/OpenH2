#ifndef __EDITOR_FACADE_H__
#define __EDITOR_FACADE_H__
#pragma once

/* ---------- constants */

enum
{
	_editor_modifier_key_control_bit = 0,
	_editor_modifier_key_shift_bit,
	_editor_modifier_key_alt_bit,
	NUMBER_OF_EDITOR_MODIFIER_KEYS
};

/* ---------- prototypes */

unsigned long editor_get_modifier_keys(void);
void editor_facade_push_ui_state(void);
void editor_facade_pop_ui_state(void);
void editor_facade_delete_ui_states(void);

#endif // __EDITOR_FACADE_H__
