/* The functions that create the classes of hs_remote_glue.cpp. Two assertions have the name of this file and that of the parameter. */

/* ---------- constants */

#define HS_REMOTE_COMMAND_CLASS_FACTORY_INL "e:\\h2v\\main\\source\\hs\\remote\\hs_remote_command_class_factory.inl"

/* ---------- macros */

/* The original goes through all classes in both functions, also through those whose condition is always false. */
#define CREATE_REMOTE_COMMANDS(name, condition) \
	create = c_hs_remote_##name##_commands::create; \
	if (condition) \
	{ \
		c_hs_remote_tag_commands *commands = create(); \
		if (commands) \
		{ \
			out_remote_commands->new_element() = commands; \
		} \
	}

/* ---------- code */

#define REMOTE_FIELD(line, name, field_class, type, arguments)
#define REMOTE_LAYOUT_CONTROL(line, type)
#define END_REMOTE_COMMANDS()

void hs_remote_boards_new_for_tag_group(unsigned long group_tag, array_template<c_hs_remote_tag_commands *> *out_remote_commands)
{
	match_assert(HS_REMOTE_COMMAND_CLASS_FACTORY_INL, 16, out_remote_commands);

	c_hs_remote_tag_commands *(*create)() = NULL;

#define BEGIN_REMOTE_TAG_COMMANDS(line, name, tag_group_name) CREATE_REMOTE_COMMANDS(name, false || tag_is_of_tag(group_tag, tag_group_name##_group.group_tag))
#define BEGIN_REMOTE_BOARD_COMMANDS(line, name, board_name) CREATE_REMOTE_COMMANDS(name, false)

#include "hs/remote/hs_remote_commands.h"
#include "hs/remote/hs_remote_cinematic_mixing_board_commands.h"

#undef BEGIN_REMOTE_TAG_COMMANDS
#undef BEGIN_REMOTE_BOARD_COMMANDS
}

void hs_remote_boards_new_for_name(char const *name, array_template<c_hs_remote_tag_commands *> *out_remote_commands)
{
	match_assert(HS_REMOTE_COMMAND_CLASS_FACTORY_INL, 45, out_remote_commands);

	c_hs_remote_tag_commands *(*create)() = NULL;

#define BEGIN_REMOTE_TAG_COMMANDS(line, class_name, tag_group_name) CREATE_REMOTE_COMMANDS(class_name, false)
#define BEGIN_REMOTE_BOARD_COMMANDS(line, class_name, board_name) CREATE_REMOTE_COMMANDS(class_name, false || csstricmp(board_name, name) == 0)

#include "hs/remote/hs_remote_commands.h"
#include "hs/remote/hs_remote_cinematic_mixing_board_commands.h"

#undef BEGIN_REMOTE_TAG_COMMANDS
#undef BEGIN_REMOTE_BOARD_COMMANDS

	if (csstricmp(name, SOUND_MIXING_BOARD_NAME) == 0)
	{
		c_hs_remote_tag_commands *commands = hs_remote_sound_mixing_board_new();

		if (commands)
		{
			out_remote_commands->new_element() = commands;
		}

		commands = hs_remote_sound_mixbins_mixing_board_new();

		if (commands)
		{
			out_remote_commands->new_element() = commands;
		}

		commands = hs_remote_sound_environment_debug_mixing_board_new();

		if (commands)
		{
			out_remote_commands->new_element() = commands;
		}
	}
}

bool tag_group_has_remote_commands(unsigned long group_tag)
{
	bool result = false;

#define BEGIN_REMOTE_TAG_COMMANDS(line, name, tag_group_name) result = result || group_tag == tag_group_name##_group.group_tag;
#define BEGIN_REMOTE_BOARD_COMMANDS(line, name, board_name)

#include "hs/remote/hs_remote_commands.h"
#include "hs/remote/hs_remote_cinematic_mixing_board_commands.h"

#undef BEGIN_REMOTE_TAG_COMMANDS
#undef BEGIN_REMOTE_BOARD_COMMANDS

	return result;
}

bool hs_remote_command_name_valid(char const *name)
{
	bool valid = false;

#define BEGIN_REMOTE_TAG_COMMANDS(line, class_name, tag_group_name)
#define BEGIN_REMOTE_BOARD_COMMANDS(line, class_name, board_name) valid = valid || csstricmp(board_name, name) == 0;

#include "hs/remote/hs_remote_commands.h"
#include "hs/remote/hs_remote_cinematic_mixing_board_commands.h"

#undef BEGIN_REMOTE_TAG_COMMANDS
#undef BEGIN_REMOTE_BOARD_COMMANDS

	if (csstricmp(name, SOUND_MIXING_BOARD_NAME) == 0)
	{
		valid = true;
	}

	return valid;
}

#undef CREATE_REMOTE_COMMANDS
#undef REMOTE_FIELD
#undef REMOTE_LAYOUT_CONTROL
#undef END_REMOTE_COMMANDS
