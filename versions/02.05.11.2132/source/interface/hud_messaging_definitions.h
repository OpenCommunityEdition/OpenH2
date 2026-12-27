#ifndef __HUD_MESSAGING_DEFINITIONS_H__
#define __HUD_MESSAGING_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define HUD_STATE_MESSAGES_TAG 'hmt '

enum
{
	MAX_TEXT_MESSAGES = 4,
	MAX_MESSAGE_LENGTH = 63,
	MAX_STATE_TEXT_PANELS = 8,
	MAX_STATE_MESSAGES = 1024,
	MAXIMUM_MESSAGE_STRING_DATA_SIZE = 65536,
	HUD_CUSTOM_MESSAGE_LENGTH = 255
};

/* hud_state_message_element.type */
enum
{
	_hud_message_type_text = 0,
	_hud_message_type_icon,
	NUMBER_OF_HUD_MESSAGE_TYPES
};

/* hud_state_message_element.data of an icon. The first are the buttons of the gamepad, the next depend on the controls of the player. */
enum
{
	_hud_icon_specific_button_start = 0,
	_hud_icon_left_stick = 16,
	_hud_icon_right_stick,
	_hud_icon_specific_button_end = _hud_icon_right_stick,

	_hud_icon_remapped_button_start,
	_hud_icon_accept = 28,
	_hud_icon_back,
	_hud_icon_move,
	_hud_icon_look,
	_hud_icon_remapped_button_end = _hud_icon_look,

	_hud_icon_misc_start,
	_hud_icon_misc_end = 39,
	NUMBER_OF_HUD_ICON_TYPES,
	NUMBER_OF_HUD_CUSTOM_ICONS = NUMBER_OF_HUD_ICON_TYPES - _hud_icon_misc_start
};

/* ---------- macros */

#define hud_state_messages_get(index) ((hud_state_messages *)tag_get(HUD_STATE_MESSAGES_TAG, (index)))

/* ---------- types */

struct hud_state_message_element
{
	byte type;
	byte data;
};

struct hud_state_message_definition
{
	char name[32];
	word text_start_index;
	word element_start_index;
	byte element_count;
	byte pad[3];
	long unused[6];
};

struct hud_state_messages
{
	tag_data text_data;
	tag_block elements; /* hud_state_message_element */
	tag_block messages; /* hud_state_message_definition */
	long unused[21];
};

#endif // __HUD_MESSAGING_DEFINITIONS_H__
