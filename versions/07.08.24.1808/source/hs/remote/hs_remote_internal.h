#ifndef __HS_REMOTE_INTERNAL_H__
#define __HS_REMOTE_INTERNAL_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "hs/hs_remote.h"
#include "memory/array.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define HS_REMOTE_INTERNAL_H "e:\\h2v\\main\\source\\hs\\remote\\hs_remote_internal.h"

/* the names are guesses, after what the methods do with them */
enum
{
	_hs_remote_field_read_only_bit = 0,
	_hs_remote_field_constant_bit,
	_hs_remote_field_no_update_bit,
	_hs_remote_field_changed_after_update_bit,
	_hs_remote_field_unchanged_after_update_bit,
	_hs_remote_field_hidden_bit,
	_hs_remote_field_update_on_close_bit,
	_hs_remote_field_never_updates_bit
};

/* ---------- prototypes */

/* in hs_remote.cpp */
void hs_remote_command_build_expression(char const *command, c_hs_remote_command_field *const *fields, long field_count, char *expression, long expression_size);

/* ---------- types */

/* The run-time type information of Halo 2 Vista has the names of these classes. Those of their members and of most methods are guesses. */

/* a field that no dialog shows: the user cannot change it */
class c_hs_remote_default_field : public c_hs_remote_command_field
{
public:
	virtual char const *get_name()
	{
		match_vwarn(HS_REMOTE_INTERNAL_H, 26, false, NULL);

		return NULL;
	}

	virtual void update(bool active, bool *changed)
	{
		match_vwarn(HS_REMOTE_INTERNAL_H, 32, false, NULL);
	}

	virtual bool needs_connection()
	{
		return false;
	}

	virtual void close(bool active)
	{
	}

	virtual bool is_hidden()
	{
		return true;
	}

	virtual bool never_updates()
	{
		return false;
	}

	virtual bool set_value(bool active, hs_remote_type type, void const *value)
	{
		match_vwarn(HS_REMOTE_INTERNAL_H, 59, false, NULL);

		return false;
	}

	virtual void const *get_data(hs_remote_type type)
	{
		match_vwarn(HS_REMOTE_INTERNAL_H, 65, false, NULL);

		return NULL;
	}
};

/* no object or tag */
class c_hs_remote_none_value : public c_hs_remote_default_field
{
public:
	virtual void get_string(char *string, long string_size) const
	{
		csstrnzcpy(string, "NONE", string_size);
	}
};

/* the tag that is open */
class c_hs_remote_tag : public c_hs_remote_default_field
{
public:
	c_hs_remote_tag() :
		m_tag_index(NONE)
	{
	}

	virtual void get_string(char *string, long string_size) const
	{
		if (m_tag_index != NONE)
		{
			csnzprintf(string, string_size, string_size, "\"%s\"", tag_get_name(m_tag_index));
		}
		else
		{
			csstrnzcpy(string, "\"\"", string_size);
		}
	}

	void set_tag_index(long tag_index)
	{
		m_tag_index = tag_index;
	}

private:
	long m_tag_index;
};

/* a field that a dialog shows */
class c_hs_remote_type_base : public c_hs_remote_command_field
{
public:
	c_hs_remote_type_base(char const *name, unsigned long flags) :
		m_name(name),
		m_flags(flags)
	{
	}

	virtual char const *get_name()
	{
		return m_name;
	}

	virtual bool is_hidden()
	{
		return TEST_BIT(m_flags, _hs_remote_field_hidden_bit);
	}

	virtual bool never_updates()
	{
		return TEST_BIT(m_flags, _hs_remote_field_never_updates_bit);
	}

protected:
	bool read_only()
	{
		return TEST_BIT(m_flags, _hs_remote_field_read_only_bit);
	}

	bool constant()
	{
		return TEST_BIT(m_flags, _hs_remote_field_constant_bit);
	}

	bool no_update()
	{
		return TEST_BIT(m_flags, _hs_remote_field_no_update_bit);
	}

	bool changed_after_update()
	{
		return TEST_BIT(m_flags, _hs_remote_field_changed_after_update_bit);
	}

	bool unchanged_after_update()
	{
		return TEST_BIT(m_flags, _hs_remote_field_unchanged_after_update_bit);
	}

	bool update_on_close()
	{
		return TEST_BIT(m_flags, _hs_remote_field_update_on_close_bit);
	}

	char const *m_name;
	unsigned long m_flags;
};

/* a function of the scripts with its arguments: a button, or hidden and sent when one of the values changes */
class c_hs_remote_command : public c_hs_remote_type_base
{
public:
	c_hs_remote_command(char const *command, char const *name, unsigned long flags) :
		c_hs_remote_type_base(name, flags),
		m_command(command),
		m_field_count(0)
	{
	}

	c_hs_remote_command(char const *command, char const *name, unsigned long flags, c_hs_remote_command_field *field0) :
		c_hs_remote_type_base(name, flags),
		m_command(command),
		m_field_count(1)
	{
		m_fields.resize(m_field_count);
		m_fields.element(0) = field0;
	}

	c_hs_remote_command(char const *command, char const *name, unsigned long flags, c_hs_remote_command_field *field0, c_hs_remote_command_field *field1) :
		c_hs_remote_type_base(name, flags),
		m_command(command),
		m_field_count(2)
	{
		m_fields.resize(m_field_count);
		m_fields.element(0) = field0;
		m_fields.element(1) = field1;
	}

	c_hs_remote_command(char const *command, char const *name, unsigned long flags, c_hs_remote_command_field *field0, c_hs_remote_command_field *field1, c_hs_remote_command_field *field2) :
		c_hs_remote_type_base(name, flags),
		m_command(command),
		m_field_count(3)
	{
		m_fields.resize(m_field_count);
		m_fields.element(0) = field0;
		m_fields.element(1) = field1;
		m_fields.element(2) = field2;
	}

	c_hs_remote_command(char const *command, char const *name, unsigned long flags, c_hs_remote_command_field *field0, c_hs_remote_command_field *field1, c_hs_remote_command_field *field2, c_hs_remote_command_field *field3) :
		c_hs_remote_type_base(name, flags),
		m_command(command),
		m_field_count(4)
	{
		m_fields.resize(m_field_count);
		m_fields.element(0) = field0;
		m_fields.element(1) = field1;
		m_fields.element(2) = field2;
		m_fields.element(3) = field3;
	}

	c_hs_remote_command(char const *command, char const *name, unsigned long flags, c_hs_remote_command_field *field0, c_hs_remote_command_field *field1, c_hs_remote_command_field *field2, c_hs_remote_command_field *field3, c_hs_remote_command_field *field4) :
		c_hs_remote_type_base(name, flags),
		m_command(command),
		m_field_count(5)
	{
		m_fields.resize(m_field_count);
		m_fields.element(0) = field0;
		m_fields.element(1) = field1;
		m_fields.element(2) = field2;
		m_fields.element(3) = field3;
		m_fields.element(4) = field4;
	}

	c_hs_remote_command(char const *command, char const *name, unsigned long flags, c_hs_remote_command_field *field0, c_hs_remote_command_field *field1, c_hs_remote_command_field *field2, c_hs_remote_command_field *field3, c_hs_remote_command_field *field4, c_hs_remote_command_field *field5) :
		c_hs_remote_type_base(name, flags),
		m_command(command),
		m_field_count(6)
	{
		m_fields.resize(m_field_count);
		m_fields.element(0) = field0;
		m_fields.element(1) = field1;
		m_fields.element(2) = field2;
		m_fields.element(3) = field3;
		m_fields.element(4) = field4;
		m_fields.element(5) = field5;
	}

	c_hs_remote_command(char const *command, char const *name, unsigned long flags, c_hs_remote_command_field *field0, c_hs_remote_command_field *field1, c_hs_remote_command_field *field2, c_hs_remote_command_field *field3, c_hs_remote_command_field *field4, c_hs_remote_command_field *field5, c_hs_remote_command_field *field6) :
		c_hs_remote_type_base(name, flags),
		m_command(command),
		m_field_count(7)
	{
		m_fields.resize(m_field_count);
		m_fields.element(0) = field0;
		m_fields.element(1) = field1;
		m_fields.element(2) = field2;
		m_fields.element(3) = field3;
		m_fields.element(4) = field4;
		m_fields.element(5) = field5;
		m_fields.element(6) = field6;
	}

	virtual void update(bool active, bool *out_command_now_active)
	{
		match_assert(HS_REMOTE_INTERNAL_H, 271, out_command_now_active);

		if (!never_updates() && (active || !no_update()))
		{
			bool sent = send();

			if (sent)
			{
				if (!active && changed_after_update())
				{
					*out_command_now_active = true;
				}
				else if (active && unchanged_after_update())
				{
					*out_command_now_active = false;
				}
			}
		}
	}

	virtual bool needs_connection()
	{
		return !no_update();
	}

	virtual void close(bool active)
	{
		if (update_on_close())
		{
			bool unused_command_now_active;

			update(active, &unused_command_now_active);
		}
	}

	virtual void get_string(char *string, long string_size) const
	{
		hs_remote_command_build_expression(m_command, m_fields.get_elements(), m_field_count, string, string_size);
	}

	virtual bool set_value(bool active, hs_remote_type type, void const *value)
	{
		match_vwarn(HS_REMOTE_INTERNAL_H, 324, false, NULL);

		return false;
	}

	virtual void const *get_data(hs_remote_type type)
	{
		match_vwarn(HS_REMOTE_INTERNAL_H, 330, false, NULL);

		return NULL;
	}

	/* sends the command with the values of its fields to the game */
	bool send()
	{
		return hs_send_remote_command(m_command, m_fields.get_elements(), m_field_count);
	}

private:
	char const *m_command;
	array_template<c_hs_remote_command_field *> m_fields;
	long m_field_count;
};

#endif // __HS_REMOTE_INTERNAL_H__
