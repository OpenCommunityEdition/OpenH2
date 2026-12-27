/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/track_memory.h"
#include "hs/remote/hs_remote_types.h"
#include "memory/array.h"
#include "sound/sound_classes.h"

#include <algorithm>

/* ---------- constants */

#define THIS_FILE "..\\hs\\remote\\hs_remote_sound_mixing_board.cpp"

/* ---------- types */

class c_mixing_board_slider : public c_hs_remote_type_value
{
public:
	c_mixing_board_slider(long class_index, long fade_ticks);

	virtual bool send();

private:
	long m_class_index;

	/* the last argument of sound_class_set_gain_db */
	long m_fade_ticks;
};

class c_hs_remote_sound_mixing_board_commands : public c_hs_remote_tag_commands
{
public:
	c_hs_remote_sound_mixing_board_commands();
	virtual ~c_hs_remote_sound_mixing_board_commands();

	virtual void set_tag_index(long)
	{
	}

	virtual long get_control_count();
	virtual long get_control_type(long control_index);
	virtual c_hs_remote_command_field *get_control_field(long control_index);

private:
	/* no method uses it */
	c_hs_remote_type_value m_field;
	array_template<c_mixing_board_slider *> m_fields;
};

/* ---------- prototypes */

c_hs_remote_tag_commands *hs_remote_sound_mixing_board_new();

/* ---------- globals */

static s_remote_real_bounds sound_class_gain_bounds(k_minimum_sound_gain_db.to_real(), k_maximum_sound_gain_db.to_real(), 640, k_maximum_sound_gain_db.to_real(), 30);

/* ---------- public code */

long c_hs_remote_sound_mixing_board_commands::get_control_count()
{
	return 2 * m_fields.size() + 2;
}

long c_hs_remote_sound_mixing_board_commands::get_control_type(long control_index)
{
	long type;

	if (IN_RANGE(control_index - 1, 0, (long)m_fields.size() - 1))
	{
		type = _hs_remote_type_real;
	}
	else if (control_index == 0)
	{
		type = _mixing_board_control_begin_vertical;
	}
	else if (control_index == m_fields.size())
	{
		type = _mixing_board_control_end;
	}
	else
	{
		type = _mixing_board_control_none;
	}

	return type;
}

c_hs_remote_command_field *c_hs_remote_sound_mixing_board_commands::get_control_field(long control_index)
{
	c_hs_remote_command_field *field = NULL;

	if (IN_RANGE(control_index - 1, 0, (long)m_fields.size() - 1))
	{
		field = m_fields.element(control_index - 1);
	}

	return field;
}

c_mixing_board_slider::c_mixing_board_slider(long class_index, long fade_ticks) :
	c_hs_remote_type_value(_hs_remote_type_real, NULL, sound_class_names[class_index], FLAG(_hs_remote_field_read_only_bit), sound_class_gain_bounds),
	m_class_index(class_index),
	m_fade_ticks(fade_ticks)
{
}

bool c_mixing_board_slider::send()
{
	real db;

	if (!get_real(&db))
	{
		return false;
	}

	return true;
}

c_hs_remote_sound_mixing_board_commands::c_hs_remote_sound_mixing_board_commands() :
	m_field(_hs_remote_type_long, NULL, NULL, FLAG(_hs_remote_field_hidden_bit))
{
	for (long class_index = 0; class_index < NUMBER_OF_SOUND_CLASSES; class_index++)
	{
		if (sound_class_names[class_index][0])
		{
			m_fields.new_element() = new c_mixing_board_slider(class_index, 0);
		}
	}
}

/* deletes the fields */
c_hs_remote_sound_mixing_board_commands::~c_hs_remote_sound_mixing_board_commands()
{
	std::for_each(m_fields.begin(), m_fields.end(), s_hs_remote_delete_pointer());
	m_fields.clear();
}

c_hs_remote_tag_commands *hs_remote_sound_mixing_board_new()
{
	return match_new(THIS_FILE, 141, c_hs_remote_sound_mixing_board_commands);
}
