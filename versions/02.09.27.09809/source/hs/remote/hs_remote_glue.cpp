/* ---------- headers */

#include "cseries/atl_debug_memory.h"
#include "cseries/cseries.h"
#include "cseries/track_memory.h"
#include "hs/remote/hs_remote_glue.h"
#include "hs/remote/hs_remote_types.h"
#include "memory/array.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tag_groups_list.h"
#include "toolbox/tag_helpers.h"

/* The program does not tell the name of this file: it is that of the object with the same code in guerilla.exe of May 2003.

Each group of commands is a class with a member for each field and each command. The names of the classes come from the run-time type information of
Halo 2 Vista, those of the constants with the number of fields from the assertions. */

/* ---------- constants */

#define SOUND_MIXING_BOARD_NAME "sound_mixing_board"
#define CINEMATIC_MIXING_BOARD_NAME "cinematic_mixing_board"

/* ---------- macros */

/* the kinds of fields, which hs_remote_commands.h names, in terms of the two macros that each part of this file defines for itself */

#define REMOTE_LAYOUT(line, kind) \
	REMOTE_LAYOUT_CONTROL(line, _mixing_board_control_##kind)
#define REMOTE_VALUE(line, name, type, command, title, flags) \
	REMOTE_FIELD(line, name, c_hs_remote_type_value, _hs_remote_type_##type, (_hs_remote_type_##type, command, title, flags))
#define REMOTE_STRING(line, name, command, title, flags, initial_value) \
	REMOTE_FIELD(line, name, c_hs_remote_type_value, _hs_remote_type_string, (_hs_remote_type_string, command, title, flags, s_hs_remote_string(initial_value)))
#define REMOTE_REAL(line, name, command, title, flags, lower, upper, step_count, initial_value) \
	REMOTE_FIELD(line, name, c_hs_remote_type_value, _hs_remote_type_real, (_hs_remote_type_real, command, title, flags, s_remote_real_bounds(lower, upper, step_count, initial_value, NONE)))
#define REMOTE_LONG(line, name, command, title, flags, lower, upper, initial_value) \
	REMOTE_FIELD(line, name, c_hs_remote_type_value, _hs_remote_type_long, (_hs_remote_type_long, command, title, flags, s_remote_long_bounds(lower, upper, initial_value, NONE)))
#define REMOTE_EXPLANATION(line, name, command, title) \
	REMOTE_FIELD(line, name, c_hs_remote_type_value, _hs_remote_type_explanation, (_hs_remote_type_explanation, command, title, 0, s_hs_remote_explanation(NULL)))

#define REMOTE_COMMAND(line, name, arguments) \
	REMOTE_FIELD(line, name, c_hs_remote_command, _hs_remote_type_command, arguments)
#define REMOTE_COMMAND_0(line, name, command, title, flags) \
	REMOTE_COMMAND(line, name, (command, title, flags))
#define REMOTE_COMMAND_1(line, name, command, title, flags, field0) \
	REMOTE_COMMAND(line, name, (command, title, flags, field0))
#define REMOTE_COMMAND_2(line, name, command, title, flags, field0, field1) \
	REMOTE_COMMAND(line, name, (command, title, flags, field0, field1))
#define REMOTE_COMMAND_3(line, name, command, title, flags, field0, field1, field2) \
	REMOTE_COMMAND(line, name, (command, title, flags, field0, field1, field2))
#define REMOTE_COMMAND_4(line, name, command, title, flags, field0, field1, field2, field3) \
	REMOTE_COMMAND(line, name, (command, title, flags, field0, field1, field2, field3))
#define REMOTE_COMMAND_5(line, name, command, title, flags, field0, field1, field2, field3, field4) \
	REMOTE_COMMAND(line, name, (command, title, flags, field0, field1, field2, field3, field4))
#define REMOTE_COMMAND_6(line, name, command, title, flags, field0, field1, field2, field3, field4, field5) \
	REMOTE_COMMAND(line, name, (command, title, flags, field0, field1, field2, field3, field4, field5))
#define REMOTE_COMMAND_7(line, name, command, title, flags, field0, field1, field2, field3, field4, field5, field6) \
	REMOTE_COMMAND(line, name, (command, title, flags, field0, field1, field2, field3, field4, field5, field6))

#define BEGIN_REMOTE_TAG_COMMANDS(line, name, tag_group_name) BEGIN_REMOTE_COMMANDS(line, name)
#define BEGIN_REMOTE_BOARD_COMMANDS(line, name, board_name) BEGIN_REMOTE_COMMANDS(line, name)

/* ---------- types */

struct s_remote_real_bounds : public s_hs_remote_real_bounds
{
	s_remote_real_bounds(real lower, real upper, long step_count, real initial_value, long page_size)
	{
		this->initial_value = initial_value;
		this->lower = lower;
		this->upper = upper;
		this->step_count = step_count;
		this->page_size = page_size;
	}
};

struct s_remote_long_bounds : public s_hs_remote_long_bounds
{
	s_remote_long_bounds(long lower, long upper, long initial_value, long page_size)
	{
		this->initial_value = initial_value;
		this->lower = lower;
		this->upper = upper;
		this->page_size = page_size;
	}
};

/* the classes */

#define BEGIN_REMOTE_COMMANDS(line, name) \
	class c_hs_remote_##name##_commands : public c_hs_remote_tag_commands \
	{ \
	public: \
		c_hs_remote_##name##_commands(); \
		\
		virtual ~c_hs_remote_##name##_commands() \
		{ \
			delete [] m_fields; \
			m_fields = NULL; \
		} \
		\
		static c_hs_remote_tag_commands *create() \
		{ \
			return match_new(REMOTE_COMMANDS_FILE, line, c_hs_remote_##name##_commands); \
		} \
		\
		virtual void set_tag_index(long tag_index) \
		{ \
			m_tag.set_tag_index(tag_index); \
		} \
		\
		virtual long get_control_count() \
		{ \
			return internal_##name##_field_count; \
		} \
		\
		virtual long get_control_type(long index) \
		{ \
			match_assert(REMOTE_COMMANDS_FILE, line, IN_RANGE((dword)index, 0, internal_##name##_field_count-1)); \
			\
			return x_field_types[index]; \
		} \
		\
		virtual c_hs_remote_command_field *get_control_field(long index) \
		{ \
			match_assert(REMOTE_COMMANDS_FILE, line, IN_RANGE((dword)index, 0, internal_##name##_field_count-1)); \
			\
			return m_fields[index]; \
		} \
		\
	private: \
		void initialize_fields(); \
		\
		static long const internal_##name##_field_count; \
		static long const x_field_types[]; \
		\
		c_hs_remote_command_field **m_fields; \
		c_hs_remote_tag m_tag; \
		c_hs_remote_none_value m_none;
#define REMOTE_FIELD(line, name, field_class, type, arguments) field_class m_##name;
#define REMOTE_LAYOUT_CONTROL(line, type)
#define END_REMOTE_COMMANDS() };

#include "hs/remote/hs_remote_commands.h"
#include "hs/remote/hs_remote_cinematic_mixing_board_commands.h"

#undef BEGIN_REMOTE_COMMANDS
#undef REMOTE_FIELD
#undef REMOTE_LAYOUT_CONTROL
#undef END_REMOTE_COMMANDS

/* ---------- prototypes */

c_hs_remote_tag_commands *hs_remote_sound_environment_debug_mixing_board_new();
c_hs_remote_tag_commands *hs_remote_sound_mixbins_mixing_board_new();
c_hs_remote_tag_commands *hs_remote_sound_mixing_board_new();

/* ---------- globals */

/* the numbers of fields */

#define BEGIN_REMOTE_COMMANDS(line, name) long const c_hs_remote_##name##_commands::internal_##name##_field_count = 0
#define REMOTE_FIELD(line, name, field_class, type, arguments) + 1
#define REMOTE_LAYOUT_CONTROL(line, type) + 1
#define END_REMOTE_COMMANDS() ;

#include "hs/remote/hs_remote_commands.h"
#include "hs/remote/hs_remote_cinematic_mixing_board_commands.h"

#undef BEGIN_REMOTE_COMMANDS
#undef REMOTE_FIELD
#undef REMOTE_LAYOUT_CONTROL
#undef END_REMOTE_COMMANDS

/* their types */

#define BEGIN_REMOTE_COMMANDS(line, name) long const c_hs_remote_##name##_commands::x_field_types[] = {
#define REMOTE_FIELD(line, name, field_class, type, arguments) type,
#define REMOTE_LAYOUT_CONTROL(line, type) type,
#define END_REMOTE_COMMANDS() };

#include "hs/remote/hs_remote_commands.h"
#include "hs/remote/hs_remote_cinematic_mixing_board_commands.h"

#undef BEGIN_REMOTE_COMMANDS
#undef REMOTE_FIELD
#undef REMOTE_LAYOUT_CONTROL
#undef END_REMOTE_COMMANDS

/* ---------- code */

/* the lists of fields; what only changes the layout has none */

#define ADD_REMOTE_FIELD(line, field) \
	match_assert(REMOTE_COMMANDS_FILE, line, field_iterator-m_fields<internal_field_count); \
	*field_iterator = field; \
	field_iterator++;

#define BEGIN_REMOTE_COMMANDS(line, name) \
	void c_hs_remote_##name##_commands::initialize_fields() \
	{ \
		long const internal_field_count = internal_##name##_field_count; \
		\
		m_fields = new c_hs_remote_command_field *[internal_field_count]; \
		\
		c_hs_remote_command_field **field_iterator = m_fields;
#define REMOTE_FIELD(line, name, field_class, type, arguments) ADD_REMOTE_FIELD(line, &m_##name)
#define REMOTE_LAYOUT_CONTROL(line, type) ADD_REMOTE_FIELD(line, NULL)
#define END_REMOTE_COMMANDS() }

#include "hs/remote/hs_remote_commands.h"
#include "hs/remote/hs_remote_cinematic_mixing_board_commands.h"

#undef BEGIN_REMOTE_COMMANDS
#undef REMOTE_FIELD
#undef REMOTE_LAYOUT_CONTROL
#undef END_REMOTE_COMMANDS

/* the constructors */

#define BEGIN_REMOTE_COMMANDS(line, name) \
	inline c_hs_remote_##name##_commands::c_hs_remote_##name##_commands() : \
		m_fields(NULL)
#define REMOTE_FIELD(line, name, field_class, type, arguments) , m_##name arguments
#define REMOTE_LAYOUT_CONTROL(line, type)
#define END_REMOTE_COMMANDS() \
	{ \
		initialize_fields(); \
	}

#include "hs/remote/hs_remote_commands.h"
#include "hs/remote/hs_remote_cinematic_mixing_board_commands.h"

#undef BEGIN_REMOTE_COMMANDS
#undef REMOTE_FIELD
#undef REMOTE_LAYOUT_CONTROL
#undef END_REMOTE_COMMANDS

#undef BEGIN_REMOTE_TAG_COMMANDS
#undef BEGIN_REMOTE_BOARD_COMMANDS

#include "hs/remote/hs_remote_command_class_factory.inl"
