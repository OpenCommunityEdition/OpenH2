#ifndef __DEBUG_MENU_ITEM_TYPE_H__
#define __DEBUG_MENU_ITEM_TYPE_H__
#pragma once

/* ---------- headers */

#include "debug/menu/debug_menu_item.h"
#include "debug/menu/debug_menu_value_hs_global_external.h"

/* ---------- classes */

/* An item that shows a value to its left. It owns the value. */
class c_debug_menu_item_type :
	public c_debug_menu_item_numbered
{
public:
	c_debug_menu_item_type(c_debug_menu *menu, char const *name, bool readonly, c_debug_menu_value *value);
	virtual ~c_debug_menu_item_type();

	virtual void update();
	virtual void render(point2d const &position);
	virtual void notify_selected()
	{
		c_debug_menu_item::notify_selected();
		notify_right();
	}

	c_debug_menu_value *get_value();
	bool get_readonly() { return m_readonly; }

protected:
	virtual void to_string(char *string, long size) { strncpy_s(string, sizeof("overload toString"), "overload toString", size); }
	virtual void render_value(point2d const &position);

private:
	bool m_readonly;
	c_debug_menu_value *m_value;
};

class c_debug_menu_item_type_bool :
	public c_debug_menu_item_type
{
public:
	c_debug_menu_item_type_bool(c_debug_menu *menu, char const *name, bool readonly, c_debug_menu_value *value);

	virtual void notify_left();
	virtual void notify_right();

protected:
	virtual void to_string(char *string, long size)
	{
		csnzprintf(string, size, "%s", debug_value_to_type<bool>(get_value()->get()) ? "True" : "False");
	}
};

class c_debug_menu_item_type_short :
	public c_debug_menu_item_type
{
public:
	c_debug_menu_item_type_short(c_debug_menu *menu, char const *name, bool readonly, c_debug_menu_value *value, short min, short max, short inc);

	virtual void notify_left();
	virtual void notify_right();

protected:
	virtual void to_string(char *string, long size)
	{
		csnzprintf(string, size, "%d", debug_value_to_type<short>(get_value()->get()));
	}

private:
	short const m_min;
	short const m_max;
	short const m_inc;
};

class c_debug_menu_item_type_long :
	public c_debug_menu_item_type
{
public:
	c_debug_menu_item_type_long(c_debug_menu *menu, char const *name, bool readonly, c_debug_menu_value *value, long min, long max, long inc);

	virtual void notify_left();
	virtual void notify_right();

protected:
	virtual void to_string(char *string, long size)
	{
		csnzprintf(string, size, "%d", debug_value_to_type<long>(get_value()->get()));
	}

private:
	long const m_min;
	long const m_max;
	long const m_inc;
};

class c_debug_menu_item_type_real :
	public c_debug_menu_item_type
{
public:
	c_debug_menu_item_type_real(c_debug_menu *menu, char const *name, bool readonly, c_debug_menu_value *value, real min, real max, real inc);

	virtual void notify_left();
	virtual void notify_right();

protected:
	virtual void to_string(char *string, long size)
	{
		csnzprintf(string, size, "%f", debug_value_to_type<real>(get_value()->get()));
	}

private:
	real const m_min;
	real const m_max;
	real const m_inc;
};

#endif // __DEBUG_MENU_ITEM_TYPE_H__
