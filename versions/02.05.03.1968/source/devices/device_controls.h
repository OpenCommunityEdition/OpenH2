#ifndef __DEVICE_CONTROLS_H__
#define __DEVICE_CONTROLS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "devices/device_definitions.h"
#include "devices/devices.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define CONTROL_DEFINITION_TAG 'ctrl'

/* control_definition.control.type */
enum
{
	_control_toggle_switch = 0,
	_control_on_button,
	_control_off_button,
	_control_call_button,
	NUMBER_OF_CONTROL_TYPES
};

/* control_definition.control.trigger */
enum
{
	_control_trigger_player = 0,
	_control_trigger_destruction,
	NUMBER_OF_CONTROL_TRIGGERS
};

/* control_datum.control.flags */
enum
{
	_control_usable_from_both_sides_bit = 0,
	_control_not_usable_bit,
	NUMBER_OF_CONTROL_DATUM_FLAGS
};

/* s_scenario_control.control.flags */
enum
{
	_scenario_control_usable_from_both_sides_bit = 0,
	NUMBER_OF_SCENARIO_CONTROL_DATUM_FLAGS
};

/* ---------- types */

struct _control_definition
{
	short type;
	short trigger;
	real call_value;
	unsigned long unused[20];
	tag_reference on_effect;
	tag_reference off_effect;
	tag_reference deny_effect;
};

struct control_definition
{
	_object_definition object;
	_device_definition device;
	_control_definition control;
};

struct _control_datum
{
	unsigned long flags;
	short hud_override_index;
};

struct control_datum
{
	long definition_index;
	_object_datum object;
	_device_datum device;
	_control_datum control;
};

struct s_scenario_control_datum
{
	unsigned long flags;
	short hud_override_string_list_index;
};

struct s_scenario_control
{
	s_scenario_object_header header;
	s_scenario_object_datum object;
	s_scenario_device_datum device;
	s_scenario_control_datum control;
};

/* ---------- macros */

#define control_try_and_get(index) ((control_datum *)object_try_and_get_and_verify_type(index, _object_mask_control))
#define control_definition_get(index) ((struct control_definition *)tag_get(CONTROL_DEFINITION_TAG, index))
#define control_get(index) ((control_datum *)object_get_and_verify_type(index, _object_mask_control))

/* ---------- prototypes */

void controls_initialize(void);
void controls_dispose(void);
void controls_initialize_for_new_map(void);
void controls_dispose_from_old_map(void);
void control_place(long control_index, s_scenario_control *scenario_control);
bool control_new(long control_index);
void control_delete(long control_index);
bool control_update(long control_index);
void control_touched(long control_index, long unit_index);
void control_destroyed(long control_index);

#endif // __DEVICE_CONTROLS_H__
