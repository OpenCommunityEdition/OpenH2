/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/track_memory.h"
#include "hs/remote/hs_remote_types.h"
#include "memory/array.h"
#include "networking/tools/remote_command.h"

#include <algorithm>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\hs\\remote\\hs_remote_sound_environment_debug_mixing_board.cpp"

enum
{
	MAXIMUM_REMOTE_FIELD_EXPRESSION_LENGTH = 512
};

/* ---------- types */

struct s_sound_environment_parameter_bounds : public s_hs_remote_real_bounds
{
	s_sound_environment_parameter_bounds(real initial_value, real lower, real upper, long step_count, long page_size)
	{
		this->initial_value = initial_value;
		this->lower = lower;
		this->upper = upper;
		this->step_count = step_count;
		this->page_size = page_size;
	}
};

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
	array_template<c_hs_remote_command_field *> m_fields;
};

/* ---------- prototypes */

c_hs_remote_tag_commands *hs_remote_sound_environment_debug_mixing_board_new();

static void delete_field(c_hs_remote_command_field *field);

/* ---------- public code */

long c_hs_remote_sound_environment_commands::get_control_count()
{
	return m_fields.count + 3;
}

long c_hs_remote_sound_environment_commands::get_control_type(long control_index)
{
	if (IN_RANGE(control_index - 2, 0, m_fields.count - 1))
	{
		return _hs_remote_type_real;
	}

	if (control_index == 0)
	{
		return _mixing_board_control_begin_vertical;
	}

	if (control_index == 1)
	{
		return _hs_remote_type_bool;
	}

	return control_index == m_fields.count ? _mixing_board_control_end : _mixing_board_control_none;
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
		if (IN_RANGE(control_index - 2, 0, m_fields.count - 1))
		{
			field = m_fields.element(control_index - 2);
		}
	}

	return field;
}

bool c_sound_environment_parameter_slider::send()
{
	char expression[MAXIMUM_REMOTE_FIELD_EXPRESSION_LENGTH];
	real new_value;

	get_real(&new_value);

	return remote_hs_expression_send(csnzprintf(expression, sizeof(expression), "%s %d %f", "debug_sound_environment_parameter", m_parameter_index, new_value));
}

c_sound_environment_enable_debug_command::c_sound_environment_enable_debug_command() :
	c_hs_remote_type_value(_hs_remote_type_bool, NULL, "debug sound environment", FLAG(_hs_remote_field_changed_after_update_bit) | FLAG(_hs_remote_field_unchanged_after_update_bit))
{
}

bool c_sound_environment_enable_debug_command::send()
{
	char expression[MAXIMUM_REMOTE_FIELD_EXPRESSION_LENGTH];
	long new_value;

	get_long(&new_value);

	return remote_hs_expression_send(csnzprintf(expression, sizeof(expression), "%s %d", "debug_sound_environment_parameters", new_value));
}

c_hs_remote_sound_environment_commands::c_hs_remote_sound_environment_commands()
{
	m_fields.new_element() = new c_sound_environment_parameter_slider(0, "room_intensity", s_sound_environment_parameter_bounds(-100.0f, -100.0f, 0.0f, 100, NONE));
	m_fields.new_element() = new c_sound_environment_parameter_slider(1, "room_intensity_hf", s_sound_environment_parameter_bounds(0.0f, -100.0f, 0.0f, 100, NONE));
	m_fields.new_element() = new c_sound_environment_parameter_slider(2, "room_rolloff_factor", s_sound_environment_parameter_bounds(0.0f, 0.0f, 10.0f, 100, NONE));
	m_fields.new_element() = new c_sound_environment_parameter_slider(3, "decay_time", s_sound_environment_parameter_bounds(1.0f, 0.1f, 20.0f, 100, NONE));
	m_fields.new_element() = new c_sound_environment_parameter_slider(4, "decay_hf_ratio", s_sound_environment_parameter_bounds(0.5f, 0.1f, 2.0f, 100, NONE));
	m_fields.new_element() = new c_sound_environment_parameter_slider(5, "reflections_intensity", s_sound_environment_parameter_bounds(-100.0f, -100.0f, 10.0f, 110, NONE));
	m_fields.new_element() = new c_sound_environment_parameter_slider(6, "reflections_delay", s_sound_environment_parameter_bounds(0.02f, 0.0f, 0.3f, 100, NONE));
	m_fields.new_element() = new c_sound_environment_parameter_slider(7, "reverb_intensity", s_sound_environment_parameter_bounds(-100.0f, -100.0f, 20.0f, 120, NONE));
	m_fields.new_element() = new c_sound_environment_parameter_slider(8, "reverb_delay", s_sound_environment_parameter_bounds(0.04f, 0.0f, 0.1f, 100, NONE));
	m_fields.new_element() = new c_sound_environment_parameter_slider(9, "diffusion", s_sound_environment_parameter_bounds(1.0f, 0.0f, 1.0f, 100, NONE));
	m_fields.new_element() = new c_sound_environment_parameter_slider(10, "density", s_sound_environment_parameter_bounds(1.0f, 0.0f, 1.0f, 100, NONE));
	m_fields.new_element() = new c_sound_environment_parameter_slider(11, "hf_reference", s_sound_environment_parameter_bounds(5000.0f, 20.0f, 20000.0f, 10000, NONE));
}

/* deletes the fields */
c_hs_remote_sound_environment_commands::~c_hs_remote_sound_environment_commands()
{
	std::for_each(m_fields.begin(), m_fields.end(), delete_field);
	m_fields.clear();
}

c_hs_remote_tag_commands *hs_remote_sound_environment_debug_mixing_board_new()
{
	return match_new(THIS_FILE, 160, c_hs_remote_sound_environment_commands);
}

/* ---------- private code */

static void delete_field(c_hs_remote_command_field *field)
{
	delete field;
}
