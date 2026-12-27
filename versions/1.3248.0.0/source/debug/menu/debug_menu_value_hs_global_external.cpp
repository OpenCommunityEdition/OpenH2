#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "debug/menu/debug_menu_value_hs_global_external.h"
#include "hs/hs.h"
#include "hs/hs_globals_external.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\debug\\menu\\debug_menu_value_hs_global_external.cpp"

/* ---------- public code */

c_debug_menu_value_hs_global_external::c_debug_menu_value_hs_global_external(char const *hs_global_name)
{
	match_assert(THIS_FILE, 15, hs_global_name);

	m_hs_global_external_index = NONE;
	for (short global_index = 0; global_index < k_hs_external_global_count && m_hs_global_external_index == NONE; global_index++)
	{
		hs_global_external const *global_external = hs_external_globals[global_index];

		if (csstricmp(hs_global_name, global_external->name) == 0 && hs_external_globals[global_index]->pointer)
		{
			switch (hs_external_globals[global_index]->type)
			{
			case _hs_type_boolean:
			case _hs_type_real:
			case _hs_type_short_integer:
			case _hs_type_long_integer:
				m_hs_global_external_index = global_index;
				break;
			}
		}
	}
}

short c_debug_menu_value_hs_global_external::get_hs_type() const
{
	return m_hs_global_external_index == NONE ? NONE : hs_external_globals[m_hs_global_external_index]->type;
}

unsigned long c_debug_menu_value_hs_global_external::get()
{
	unsigned long value = 0;

	if (m_hs_global_external_index != NONE)
	{
		match_assert(THIS_FILE, 54, hs_external_globals[m_hs_global_external_index]->pointer != NULL);

		value = *(unsigned long *)hs_external_globals[m_hs_global_external_index]->pointer;
		switch (hs_external_globals[m_hs_global_external_index]->type)
		{
		case _hs_type_boolean:
			value &= 0xff;
			break;
		case _hs_type_short_integer:
			value &= 0xffff;
			break;
		case _hs_type_real:
		case _hs_type_long_integer:
			break;
		default:
			match_unreachable(THIS_FILE, 73);
		}
	}

	return value;
}

void c_debug_menu_value_hs_global_external::set(unsigned long value)
{
	if (m_hs_global_external_index != NONE)
	{
		match_assert(THIS_FILE, 86, hs_external_globals[m_hs_global_external_index]->pointer != NULL);

		switch (hs_external_globals[m_hs_global_external_index]->type)
		{
		case _hs_type_boolean:
			*(bool *)hs_external_globals[m_hs_global_external_index]->pointer = *(bool *)&value;
			break;
		case _hs_type_short_integer:
			*(short *)hs_external_globals[m_hs_global_external_index]->pointer = (short)value;
			break;
		case _hs_type_real:
		case _hs_type_long_integer:
			*(unsigned long *)hs_external_globals[m_hs_global_external_index]->pointer = value;
			break;
		default:
			match_unreachable(THIS_FILE, 104);
		}
	}
}
