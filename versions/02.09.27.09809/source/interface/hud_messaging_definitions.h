#ifndef __HUD_MESSAGING_DEFINITIONS_H__
#define __HUD_MESSAGING_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define HUD_STATE_MESSAGES_TAG 'hmt '

#ifdef TAG_BUILD
enum
{
	MAX_STATE_TEXT_PANELS = 8,
	MAX_STATE_MESSAGES = 1024,
	MAXIMUM_MESSAGE_STRING_DATA_SIZE = 65536
};

/* ---------- macros */

#define hud_state_messages_get(index) ((hud_state_messages *)tag_get(HUD_STATE_MESSAGES_TAG, (index)))
#endif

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
