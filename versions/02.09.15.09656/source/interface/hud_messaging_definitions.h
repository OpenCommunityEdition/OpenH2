#ifndef __HUD_MESSAGING_DEFINITIONS_H__
#define __HUD_MESSAGING_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define HUD_STATE_MESSAGES_TAG 'hmt '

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
};

#endif // __HUD_MESSAGING_DEFINITIONS_H__
