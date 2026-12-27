/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/hud_messaging_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\hud_messaging_definitions.cpp"

/* ---------- globals */

static TAG_DATA_DEFINITION(string_data_definition, FLAG(_tag_data_is_text_bit), 0, MAXIMUM_MESSAGE_STRING_DATA_SIZE, NULL, NULL);

TAG_BLOCK(hud_message_elements_block, MAX_STATE_MESSAGES*MAX_STATE_TEXT_PANELS, sizeof(hud_state_message_element), NULL, NULL, NULL)
{
	{ _field_char_integer, "type*" },
	{ _field_char_integer, "data*" },
	{ _field_terminator }
};

TAG_BLOCK(hud_messages_block, MAX_STATE_MESSAGES, sizeof(hud_state_message_definition), NULL, NULL, NULL)
{
	{ _field_string, "name*" },
	{ _field_short_integer, "start index into text blob*" },
	{ _field_short_integer, "start index of message block*" },
	{ _field_char_integer, "panel count*" },
	FIELD_PAD(3),
	FIELD_PAD(24),
	{ _field_terminator }
};

TAG_GROUP(hud_message_text, HUD_STATE_MESSAGES_TAG, 1, sizeof(hud_state_messages), FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL)
{
	{ _field_data, "text data*", &string_data_definition },
	{ _field_block, "message elements*", &hud_message_elements_block },
	{ _field_block, "messages*", &hud_messages_block },
	FIELD_PAD(84),
	{ _field_terminator }
};
