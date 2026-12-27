#ifndef __HS_REMOTE_TYPES_H__
#define __HS_REMOTE_TYPES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "hs/hs_remote.h"
#include "hs/remote/hs_remote_internal.h"
#include "math/color_math.h"

/* the files of guerilla have the strings of MFC */
#ifndef __AFX_H__
#include "cseries/atl_debug_memory.h"

#include <atlstr.h>
#endif

/* ---------- constants */

#define HS_REMOTE_TYPES_H "e:\\h2v\\main\\source\\hs\\remote\\hs_remote_types.h"

/* what a control of a mixing board is: a hs_remote_type or one of these, which only change the layout. The names are guesses. */
enum
{
	_mixing_board_control_begin_horizontal = _hs_remote_type_explanation + 1,
	_mixing_board_control_begin_vertical,
	_mixing_board_control_end,
	_mixing_board_control_none
};

/* ---------- types */

/* The names of the two structures are guesses. */
struct s_hs_remote_explanation
{
	s_hs_remote_explanation(char const *explanation) :
		explanation(explanation)
	{
	}

	char const *explanation;
};

struct s_hs_remote_string
{
	s_hs_remote_string(char const *initial_value) :
		initial_value(initial_value)
	{
	}

	char const *initial_value;
};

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

/* A field with its value. Halo 2 Vista has the name of the class; those of its members and of most methods are guesses. */
class c_hs_remote_type_value : public c_hs_remote_type_base
{
public:
	c_hs_remote_type_value(hs_remote_type type, c_hs_remote_command *command, char const *name, unsigned long flags) :
		c_hs_remote_type_base(name, flags),
		m_command(command),
		m_type(type),
		m_has_data(false)
	{
		initialize();
	}

	c_hs_remote_type_value(hs_remote_type type, c_hs_remote_command *command, char const *name, unsigned long flags, s_hs_remote_real_bounds const &bounds) :
		c_hs_remote_type_base(name, flags),
		m_command(command),
		m_type(_hs_remote_type_real),
		m_has_data(true)
	{
		match_vwarn(HS_REMOTE_TYPES_H, 91, type == m_type, "created type doesn't match argument type");

		m_data.real_bounds = bounds;
		initialize();

		set_real(false, bounds.initial_value);
	}

	c_hs_remote_type_value(hs_remote_type type, c_hs_remote_command *command, char const *name, unsigned long flags, s_hs_remote_long_bounds const &bounds) :
		c_hs_remote_type_base(name, flags),
		m_command(command),
		m_type(_hs_remote_type_long),
		m_has_data(true)
	{
		match_vwarn(HS_REMOTE_TYPES_H, 109, type == m_type, "created type doesn't match argument type");

		m_data.long_bounds = bounds;
		initialize();

		set_long(false, bounds.initial_value);
	}

	c_hs_remote_type_value(hs_remote_type type, c_hs_remote_command *command, char const *name, unsigned long flags, s_hs_remote_explanation const &explanation) :
		c_hs_remote_type_base(name, flags),
		m_command(command),
		m_type(_hs_remote_type_explanation),
		m_has_data(true)
	{
		match_vwarn(HS_REMOTE_TYPES_H, 127, type == m_type, "created type doesn't match argument type");

		m_data.explanation = explanation.explanation;
	}

	c_hs_remote_type_value(hs_remote_type type, c_hs_remote_command *command, char const *name, unsigned long flags, s_hs_remote_string const &string) :
		c_hs_remote_type_base(name, flags),
		m_command(command),
		m_type(_hs_remote_type_string),
		m_has_data(false)
	{
		match_vwarn(HS_REMOTE_TYPES_H, 143, type == m_type, "created type doesn't match argument type");

		initialize();

		set_string(false, string.initial_value);
	}

	virtual ~c_hs_remote_type_value()
	{
		switch (m_type)
		{
			case _hs_remote_type_string:
				if (m_value.string_value)
				{
					delete m_value.string_value;
					m_value.string_value = NULL;
				}
				break;
		}
	}

	virtual void to_string(char *string, long string_size)
	{
		switch (m_type)
		{
			case _hs_remote_type_string:
				if (!m_value.string_value || m_value.string_value->IsEmpty())
				{
					csstrnzcat(string, "\"\"", string_size);
				}
				else
				{
					get_string(string, string_size);
				}
				break;

			default:
				get_string(string, string_size);
				break;
		}
	}

	virtual void get_string(char *string, long string_size) const
	{
		switch (m_type)
		{
			case _hs_remote_type_string:
				csstrnzcpy(string, m_value.string_value ? *m_value.string_value : CStringA(""), string_size);
				break;

			case _hs_remote_type_bool:
				csstrnzcpy(string, m_value.bool_value ? "1" : "0", string_size);
				break;

			case _hs_remote_type_real:
				csnzprintf(string, string_size, string_size, "%f", m_value.real_value);
				break;

			case _hs_remote_type_long:
				csnzprintf(string, string_size, string_size, "%d", m_value.long_value);
				break;

			case _hs_remote_type_color:
			{
				real_rgb_color real_color;

				pixel32_to_real_rgb_color(m_value.color_value, &real_color);
				csnzprintf(string, string_size, string_size, "%.6g %.6g %.6g", real_color.red, real_color.green, real_color.blue);
				break;
			}

			case _hs_remote_type_explanation:
				if (m_command)
				{
					m_command->get_string(string, string_size);
				}
				break;

			default:
				match_vassert(HS_REMOTE_TYPES_H, 231, false, "unsupported remote type");
				break;
		}
	}

	virtual void update(bool active, bool *out_command_now_active)
	{
		if (!never_updates() && (active || !no_update()))
		{
			bool sent = send();

			if (sent)
			{
				if (changed_after_update())
				{
					*out_command_now_active = true;
				}
				else if (unchanged_after_update())
				{
					*out_command_now_active = false;
				}
			}
		}
	}

	virtual bool needs_connection()
	{
		return m_command && !never_updates() && !no_update() && !read_only();
	}

	virtual void close(bool active)
	{
		if (update_on_close())
		{
			bool unused_command_now_active;

			update(active, &unused_command_now_active);
		}
	}

	virtual bool set_value(bool active, hs_remote_type type, void const *value)
	{
		bool result = false;

		match_assert(HS_REMOTE_TYPES_H, 285, type==m_type);

		if (active || !constant())
		{
			switch (m_type)
			{
				case _hs_remote_type_string:
					if (m_value.string_value)
					{
						*m_value.string_value = (char const *)value;
					}
					break;

				case _hs_remote_type_bool:
					m_value.bool_value = *(bool const *)value;
					break;

				case _hs_remote_type_real:
					m_value.real_value = *(real const *)value;
					break;

				case _hs_remote_type_long:
					m_value.long_value = *(long const *)value;
					break;

				case _hs_remote_type_color:
					m_value.color_value = *(unsigned long const *)value;
					break;

				default:
					match_vassert(HS_REMOTE_TYPES_H, 316, false, "unsupported remote type");
					break;
			}

			result = true;
		}

		return result;
	}

	virtual void const *get_data(hs_remote_type type)
	{
		void const *data = NULL;

		match_assert(HS_REMOTE_TYPES_H, 328, type==m_type);

		if (m_has_data)
		{
			switch (m_type)
			{
				case _hs_remote_type_real:
					data = &m_data.real_bounds;
					break;

				case _hs_remote_type_long:
					data = &m_data.long_bounds;
					break;

				case _hs_remote_type_explanation:
					data = m_data.explanation;
					break;
			}
		}

		return data;
	}

	/* sends the command with this field to the game */
	virtual bool send()
	{
		return m_command ? m_command->send() : false;
	}

protected:
	void initialize()
	{
		switch (m_type)
		{
			case _hs_remote_type_string:
				m_value.string_value = new CStringA;
				break;

			case _hs_remote_type_bool:
				m_value.bool_value = false;
				break;

			case _hs_remote_type_real:
				m_value.real_value = 0.0f;
				break;

			case _hs_remote_type_long:
				m_value.long_value = 0;
				break;

			case _hs_remote_type_color:
				m_value.color_value = 0;
				break;

			default:
				match_vassert(HS_REMOTE_TYPES_H, 380, false, "unsupported remote type");
				break;
		}
	}

	c_hs_remote_command *m_command;
	hs_remote_type m_type;
	union
	{
		CStringA *string_value;
		bool bool_value;
		real real_value;
		long long_value;
		unsigned long color_value;
	} m_value;
	bool m_has_data;
	union
	{
		s_hs_remote_real_bounds real_bounds;
		s_hs_remote_long_bounds long_bounds;
		char const *explanation;
	} m_data;
};

/* A group of commands for a tag or a mixing board, whose fields a window of guerilla shows. The names of the methods are guesses. */
class c_hs_remote_tag_commands
{
public:
	virtual ~c_hs_remote_tag_commands()
	{
	}

	virtual void set_tag_index(long tag_index) = 0;
	virtual long get_control_count() = 0;
	virtual long get_control_type(long control_index) = 0;
	virtual c_hs_remote_command_field *get_control_field(long control_index) = 0;
};

/* for std::for_each: deletes what the pointers of a list point to. One type serves the lists of the three mixing boards; its name is a guess. */
struct s_hs_remote_delete_pointer
{
	template<typename t_type>
	void operator()(t_type *pointer) const
	{
		delete pointer;
	}
};

#endif // __HS_REMOTE_TYPES_H__
