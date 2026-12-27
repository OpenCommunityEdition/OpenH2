/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/track_memory.h"
#include "hs/remote/hs_remote_types.h"
#include "memory/array.h"

#include <algorithm>

/* ---------- constants */

#define THIS_FILE "..\\hs\\remote\\hs_remote_sound_environment_debug_mixing_board.cpp"

/* ---------- types */

class c_sound_environment_parameter_slider : public c_hs_remote_type_value
{
public:
	c_sound_environment_parameter_slider(long parameter_index, char const *name, s_hs_remote_real_bounds const &bounds) :
		c_hs_remote_type_value(_hs_remote_type_real, NULL, name, FLAG(_hs_remote_field_read_only_bit), bounds),
		m_parameter_index(parameter_index)
	{
	}

	virtual bool send();

private:
	long m_parameter_index;
};

class c_sound_environment_enable_debug_command : public c_hs_remote_type_value
{
public:
	c_sound_environment_enable_debug_command();

	virtual bool send();
};

class c_hs_remote_sound_environment_commands : public c_hs_remote_tag_commands
{
public:
	c_hs_remote_sound_environment_commands();
	virtual ~c_hs_remote_sound_environment_commands();

	virtual void set_tag_index(long)
	{
	}

	virtual long get_control_count();
	virtual long get_control_type(long control_index);
	virtual c_hs_remote_command_field *get_control_field(long control_index);

private:
	c_sound_environment_enable_debug_command m_debug_field;
	array_template<c_sound_environment_parameter_slider *> m_fields;
};

/* ---------- prototypes */

c_hs_remote_tag_commands *hs_remote_sound_environment_debug_mixing_board_new();

/* ---------- public code */

long c_hs_remote_sound_environment_commands::get_control_count()
{
	return m_fields.size() + 3;
}

long c_hs_remote_sound_environment_commands::get_control_type(long control_index)
{
	long type;

	if (IN_RANGE(control_index - 2, 0, (long)m_fields.size() - 1))
	{
		type = _hs_remote_type_real;
	}
	else if (control_index == 0)
	{
		type = _mixing_board_control_begin_vertical;
	}
	else if (control_index == 1)
	{
		type = _hs_remote_type_bool;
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

c_hs_remote_command_field *c_hs_remote_sound_environment_commands::get_control_field(long control_index)
{
	c_hs_remote_command_field *field = NULL;

	if (control_index == 1)
	{
		field = &m_debug_field;
	}
	else
	{
		if (IN_RANGE(control_index - 2, 0, (long)m_fields.size() - 1))
		{
			field = m_fields.element(control_index - 2);
		}
	}

	return field;
}

bool c_sound_environment_parameter_slider::send()
{
	real new_value;

	if (!get_real(&new_value))
	{
		return false;
	}

	return true;
}

c_sound_environment_enable_debug_command::c_sound_environment_enable_debug_command() :
	c_hs_remote_type_value(_hs_remote_type_bool, NULL, "debug sound environment", FLAG(_hs_remote_field_changed_after_update_bit) | FLAG(_hs_remote_field_unchanged_after_update_bit))
{
}

bool c_sound_environment_enable_debug_command::send()
{
	long new_value;

	get_long(&new_value);

	return true;
}

c_hs_remote_sound_environment_commands::c_hs_remote_sound_environment_commands()
{
	m_fields.new_element() = new c_sound_environment_parameter_slider(0, "room_intensity", s_remote_real_bounds(-100.0f, 0.0f, 100, -100.0f, NONE));
	m_fields.new_element() = new c_sound_environment_parameter_slider(1, "room_intensity_hf", s_remote_real_bounds(-100.0f, 0.0f, 100, 0.0f, NONE));
	m_fields.new_element() = new c_sound_environment_parameter_slider(2, "room_rolloff_factor", s_remote_real_bounds(0.0f, 10.0f, 100, 0.0f, NONE));
	m_fields.new_element() = new c_sound_environment_parameter_slider(3, "decay_time", s_remote_real_bounds(0.1f, 20.0f, 100, 1.0f, NONE));
	m_fields.new_element() = new c_sound_environment_parameter_slider(4, "decay_hf_ratio", s_remote_real_bounds(0.1f, 2.0f, 100, 0.5f, NONE));
	m_fields.new_element() = new c_sound_environment_parameter_slider(5, "reflections_intensity", s_remote_real_bounds(-100.0f, 10.0f, 110, -100.0f, NONE));
	m_fields.new_element() = new c_sound_environment_parameter_slider(6, "reflections_delay", s_remote_real_bounds(0.0f, 0.3f, 100, 0.02f, NONE));
	m_fields.new_element() = new c_sound_environment_parameter_slider(7, "reverb_intensity", s_remote_real_bounds(-100.0f, 20.0f, 120, -100.0f, NONE));
	m_fields.new_element() = new c_sound_environment_parameter_slider(8, "reverb_delay", s_remote_real_bounds(0.0f, 0.1f, 100, 0.04f, NONE));
	m_fields.new_element() = new c_sound_environment_parameter_slider(9, "diffusion", s_remote_real_bounds(0.0f, 1.0f, 100, 1.0f, NONE));
	m_fields.new_element() = new c_sound_environment_parameter_slider(10, "density", s_remote_real_bounds(0.0f, 1.0f, 100, 1.0f, NONE));
	m_fields.new_element() = new c_sound_environment_parameter_slider(11, "hf_reference", s_remote_real_bounds(20.0f, 20000.0f, 10000, 5000.0f, NONE));
}

/* deletes the fields */
c_hs_remote_sound_environment_commands::~c_hs_remote_sound_environment_commands()
{
	std::for_each(m_fields.begin(), m_fields.end(), s_hs_remote_delete_pointer());
	m_fields.clear();
}

c_hs_remote_tag_commands *hs_remote_sound_environment_debug_mixing_board_new()
{
	return match_new(THIS_FILE, 174, c_hs_remote_sound_environment_commands);
}
