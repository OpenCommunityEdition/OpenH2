#ifndef __DEBUG_MENU_VALUE_HS_GLOBAL_EXTERNAL_H__
#define __DEBUG_MENU_VALUE_HS_GLOBAL_EXTERNAL_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- classes */

/* The value a menu item shows and changes. It is passed around as 32 bits, whatever its type is:
   see debug_value_to_type and debug_type_to_value. */
class c_debug_menu_value
{
public:
	virtual unsigned long get() = 0;
	virtual void set(unsigned long value) = 0;
};

class c_debug_menu_value_hs_global_external :
	public c_debug_menu_value
{
public:
	c_debug_menu_value_hs_global_external(char const *hs_global_name);

	virtual unsigned long get();
	virtual void set(unsigned long value);

	short get_hs_type() const;

private:
	short m_hs_global_external_index;
};

/* ---------- templates */

template<typename t_type>
t_type debug_value_to_type(unsigned long value)
{
	t_type result = *(t_type *)&value;

	return result;
}

template<typename t_type>
unsigned long debug_type_to_value(t_type value)
{
	unsigned long result = 0;

	result = *(unsigned long *)&value;

	return result;
}

#endif // __DEBUG_MENU_VALUE_HS_GLOBAL_EXTERNAL_H__
