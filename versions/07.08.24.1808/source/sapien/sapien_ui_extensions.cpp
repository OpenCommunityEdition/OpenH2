/* ---------- headers */

#include "stdafx.h"
#include "architect/sapien/sapien_loading_window.h"
#include "guerilla/enum_items.h"
#include "sapien/ide_frame.h"
#include "sapien/resource.h"
#include "sapien/sapien_ui_extensions.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"

/* The names of this file's functions are not in the program. */

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\architect\\sapien\\sapien_ui_extensions.cpp"

/* ---------- types */

struct s_enum_item_list_reference
{
	enum_definition const *definition;
	s_enum_item_list const *list;
};

struct s_new_element_initializer
{
	tag_block_definition const *definition;
	void (*initialize)(void *element);
};

/* ---------- prototypes */

static void netgame_equipment_initialize(void *element);

/* ---------- globals */

extern CMainFrame *main_frame;
extern tag_block_definition scenario_netgame_equipment_block;
extern enum_definition scenario_game_type_enum;
extern enum_definition scenario_team_designator_enum;

static c_sapien_loading_window sapien_loading_window;

/* The names are numbers of string resources. */
static s_enum_item const game_type_items[] =
{
	{ (char const *)113, 0 },
	{ (char const *)115, 1 },
	{ (char const *)117, 2 },
	{ (char const *)119, 3 },
	{ (char const *)121, 4 },
	{ (char const *)127, 7 },
	{ (char const *)129, 8 },
	{ (char const *)137, 12 },
	{ (char const *)139, 13 }
};

static s_enum_item const team_designator_items[] =
{
	{ (char const *)166, 0 },
	{ (char const *)168, 1 },
	{ (char const *)170, 2 },
	{ (char const *)172, 3 },
	{ (char const *)174, 4 },
	{ (char const *)176, 5 },
	{ (char const *)178, 6 },
	{ (char const *)180, 7 },
	{ (char const *)182, 8 }
};

static s_enum_item_list game_type_item_list = { NUMBEROF(game_type_items), game_type_items };
static s_enum_item_list team_designator_item_list = { NUMBEROF(team_designator_items), team_designator_items };

static s_enum_item_list_reference const enum_item_list_references[] =
{
	{ &scenario_game_type_enum, &game_type_item_list },
	{ &scenario_team_designator_enum, &team_designator_item_list }
};

static struct
{
	long count;
	s_enum_item_list_reference const *references;
} enum_item_lists = { NUMBEROF(enum_item_list_references), enum_item_list_references };

static s_new_element_initializer new_element_initializers[] =
{
	{ &scenario_netgame_equipment_block, netgame_equipment_initialize },
	{ NULL, NULL }
};

/* ---------- code */

void sapien_progress_show(void)
{
	::EnableMenuItem(::GetMenu(main_frame->m_hWnd), 0, MF_BYPOSITION | MF_DISABLED | MF_GRAYED);
	::EnableMenuItem(::GetMenu(main_frame->m_hWnd), 1, MF_BYPOSITION | MF_DISABLED | MF_GRAYED);
	::EnableMenuItem(::GetMenu(main_frame->m_hWnd), 2, MF_BYPOSITION | MF_DISABLED | MF_GRAYED);
	::EnableMenuItem(::GetMenu(main_frame->m_hWnd), 3, MF_BYPOSITION | MF_DISABLED | MF_GRAYED);
	::EnableMenuItem(::GetMenu(main_frame->m_hWnd), 4, MF_BYPOSITION | MF_DISABLED | MF_GRAYED);
	::EnableWindow(main_frame->m_hierarchy_frame.m_dialog_bar.GetDlgItem(IDC_HIERARCHY_EDIT_TYPES), FALSE);
	main_loaded_tag_count = 0;
	sapien_loading_window.set_shows_loaded_tags(true);
	if (sapien_loading_window.m_hWnd)
	{
		sapien_progress_hide();
	}
	sapien_loading_window.Create(main_frame->m_hWnd);
	sapien_loading_window.ShowWindow(SW_SHOW);
}

void sapien_progress_set_text(CString text)
{
	if (!sapien_loading_window.m_hWnd)
	{
		return;
	}

	CStatic message(sapien_loading_window.GetDlgItem(IDC_LOADING_WINDOW_MESSAGE));

	message.SetWindowText(text);
}

void sapien_progress_set_range(int lower, int upper)
{
	if (!sapien_loading_window.m_hWnd)
	{
		return;
	}

	sapien_loading_window.set_shows_loaded_tags(false);
	sapien_loading_window.m_progress_bar.SetRange32(lower, upper);
	sapien_loading_window.m_progress_bar.SetPos(lower);
}

void sapien_progress_set_position(int position)
{
	if (!sapien_loading_window.m_hWnd)
	{
		return;
	}

	sapien_loading_window.m_progress_bar.SetPos(position);
}

void sapien_progress_hide(void)
{
	if (sapien_loading_window.m_hWnd)
	{
		sapien_loading_window.DestroyWindow();
	}
	::EnableMenuItem(::GetMenu(main_frame->m_hWnd), 0, MF_BYPOSITION | MF_ENABLED);
	::EnableMenuItem(::GetMenu(main_frame->m_hWnd), 1, MF_BYPOSITION | MF_ENABLED);
	::EnableMenuItem(::GetMenu(main_frame->m_hWnd), 2, MF_BYPOSITION | MF_ENABLED);
	::EnableMenuItem(::GetMenu(main_frame->m_hWnd), 3, MF_BYPOSITION | MF_ENABLED);
	::EnableMenuItem(::GetMenu(main_frame->m_hWnd), 4, MF_BYPOSITION | MF_ENABLED);
	::EnableWindow(main_frame->m_hierarchy_frame.m_dialog_bar.GetDlgItem(IDC_HIERARCHY_EDIT_TYPES), TRUE);
}

CString sapien_get_window_title(CString scenario_path)
{
	scenario_path.Delete(0, scenario_path.ReverseFind('\\') + 1);
	scenario_path += ".scenario";

	CString window_title(_T(""));

	if (window_title.LoadString(IDR_MAINFRAME))
	{
		window_title += _T(" - ");
	}
	window_title += scenario_path;

	return window_title;
}

c_enum_items::c_enum_items(enum_definition const *definition)
{
	set_definition(definition);
}

void c_enum_items::set_definition(enum_definition const *definition)
{
	m_definition = definition;
	m_list = NULL;

	for (long list_index = 0; list_index < enum_item_lists.count; list_index++)
	{
		if (m_definition == enum_item_lists.references[list_index].definition)
		{
			m_list = enum_item_lists.references[list_index].list;
		}
	}
}

long c_enum_items::get_count() const
{
	if (m_list)
	{
		return m_list->count;
	}
	else
	{
		return m_definition ? m_definition->count : 0;
	}
}

char const *c_enum_items::get_name(long item_index) const
{
	if (item_index < 0)
	{
		return "";
	}

	if (!m_definition)
	{
		return "";
	}

	if (m_list)
	{
		if (item_index >= m_list->count)
		{
			return "";
		}

		return m_list->items[item_index].name;
	}
	else
	{
		if (item_index >= m_definition->count)
		{
			return "";
		}

		return m_definition->strings[item_index];
	}
}

long c_enum_items::get_item_index(long value) const
{
	if (!m_definition)
	{
		return NONE;
	}

	if (!m_list)
	{
		return value;
	}

	if (value < 0 || value >= m_definition->count)
	{
		return 0;
	}

	for (long item_index = 0; item_index < m_list->count; item_index++)
	{
		if (m_list->items[item_index].value == value)
		{
			return item_index;
		}
	}

	return 0;
}

long c_enum_items::get_value(long item_index) const
{
	if (!m_list)
	{
		return item_index;
	}

	if (item_index < 0 || item_index >= m_list->count)
	{
		return 0;
	}

	return m_list->items[item_index].value;
}

static void netgame_equipment_initialize(void *element)
{
	scenario_netgame_equipment *equipment = (scenario_netgame_equipment *)element;

	equipment->flags = 1;
	equipment->game_types[0] = 12;
	equipment->spawn_time = 30;
	equipment->respawn_on_empty_time = 500;
	equipment->respawn_timer_starts = 1;
}

/* Gives a new element of some blocks useful values. */
void sapien_ui_extensions_new_element(tag_block_definition const *definition, tag_block *block, long index)
{
	match_line_base(170);

	match_assert(THIS_FILE, __LINE__Var + 1, index >= 0);
	match_assert(THIS_FILE, __LINE__Var + 2, block);
	match_assert(THIS_FILE, __LINE__Var + 3, index < block->count);

	for (long initializer_index = 0; new_element_initializers[initializer_index].definition; initializer_index++)
	{
		if (new_element_initializers[initializer_index].definition == definition && new_element_initializers[initializer_index].initialize)
		{
			new_element_initializers[initializer_index].initialize(tag_block_get_element(block, index));
		}
	}
}
