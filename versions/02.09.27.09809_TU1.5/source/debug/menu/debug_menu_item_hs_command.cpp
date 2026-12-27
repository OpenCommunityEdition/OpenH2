/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "debug/menu/debug_menu_item_hs_command.h"
#include "debug/menu/debug_menu_main.h"
#include "hs/hs.h"
#include "main/console.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\debug\\menu\\debug_menu_item_hs_command.cpp"

/* ---------- public code */

c_debug_menu_item_hs_command::c_debug_menu_item_hs_command(c_debug_menu *menu, char const *name, char const *command) :
	c_debug_menu_item_numbered(menu, name, NULL)
{
	match_assert(THIS_FILE, 20, name != NULL && command != NULL && menu != NULL);

	long command_length = strlen(command) + 1;
	match_assert(THIS_FILE, 23, command_length > 0);

	m_command = (char *)match_malloc(THIS_FILE, 25, command_length);
	if (m_command)
	{
		csstrnzcpy(m_command, command, command_length);
	}
}

c_debug_menu_item_hs_command::~c_debug_menu_item_hs_command()
{
	if (m_command)
	{
		match_free(THIS_FILE, 37, m_command);
		m_command = NULL;
	}
}

void c_debug_menu_item_hs_command::notify_selected()
{
	if (m_command)
	{
		hs_compile_and_evaluate(m_command, true);
		console_printf(m_command);
	}
}

real_argb_color const *c_debug_menu_item_hs_command::get_enabled_color()
{
	return debug_real_argb_tv_orange;
}
