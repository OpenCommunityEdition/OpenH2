/* ---------- headers */

#include "stdafx.h"
#include "sapien/ide_frame.h"
#include "ai/ai.h"
#include "architect/architect_directories.h"
#include "architect/h2alang/h2alang.h"
#include "editor/editor_flags.h"
#include "interface/terminal.h"
#include "main/console.h"
#include "main/main.h"
#include "main/main_game.h"
#include "objects/object_placement.h"
#include "objects/object_scenario_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "sapien/aboutdlg.h"
#include "sapien/editor.h"
#include "sapien/editor_can_edit.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/editor_save.h"
#include "sapien/field_information_extractor.h"
#include "sapien/object_editing_message_board.h"
#include "sapien/sapien_autobackup.h"
#include "sapien/sapien_ui_extensions.h"
#include "sapien/scenario_block_field_extractor.h"
#include "sapien/tag_block_interface.h"
#include "sapien/undo_redo.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "scenario/scenario_lights.h"
#include "scenario/scenario_resource_definitions.h"
#include "shell/shell_xbox.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "toolbox/misc_helpers.h"
#include "toolbox/tag_helpers.h"

#include <malloc.h>
#include <process.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\ide_frame.cpp"

enum
{
	MAXIMUM_OBJECTS_AT_MARKER = 256,
	MAXIMUM_STATUS_LENGTH = 128,

	/* The lights of the scenario can be dropped, too, but they are not among the objects. */
	_droppable_object_light = NUMBER_OF_OBJECT_TYPES
};

/* ---------- prototypes */

bool validate_scenario_and_show_warnings(scenario *scenario, CWarningDlg *dialog);
bool sapien_autobackup_initialize(void);
bool sapien_autobackup_dispose(void);
void main_load_map_and_wait(void); // in main.cpp, new; the name is a guess

void editor_cancel_save_on_exit(void);

static void export_hs_names(void);
static bool save_current_tag(void);

/* ---------- globals */

extern tag_block_definition editor_comment_block;

static bool unknown_1147335; // nothing sets it
CPreferencesDlg *global_preferences_dialog;

/* ---------- code */

/* The texts behind the numbers of string resources are those of 2004: h2alang.dll, which has them in 2007, is not at hand. */

static inline char const *tag_name_get_file_name(char const *name)
{
	char const *file_name = strrchr(name, '\\');

	if (file_name == NULL)
	{
		file_name = name;
	}
	else
	{
		file_name++;
	}

	return file_name;
}

static long get_droppable_object_type(field_information_extractor *extractor)
{
	long object_type = NONE;

	if (extractor && extractor->can_edit() && extractor->get_tag_block())
	{
		object_type = object_type_from_block_interface(extractor->get_tag_block());
		if (object_type == NONE && extractor->get_tag_block()->matches_real_block(&global_scenario_get()->lights))
		{
			object_type = _droppable_object_light;
		}
	}

	return object_type;
}

static tag_block *get_droppable_object_palette(long object_type)
{
	match_line_base(93);

	tag_block *palette_block = NULL;

	if (PIN(object_type, 0, NUMBER_OF_OBJECT_TYPES - 1) == object_type)
	{
		palette_block = scenario_get_object_type_scenario_palette(global_scenario_get(), (e_object_type)object_type);
	}
	else if (object_type == _droppable_object_light)
	{
		palette_block = &global_scenario_get()->lights_palette;
	}

	match_assert(THIS_FILE, __LINE__Var + 11, palette_block);

	return palette_block;
}

/* CreateSimpleToolBarCtrl of the WTL, for buttons of which one is down. Nothing calls it; the name and those of the last arguments are guesses. */
HWND create_radio_tool_bar(HWND parent, UINT resource_id, BOOL initial_separator, DWORD style, int checked_command_id, UINT id, INT_PTR *strings)
{
	match_line_base(111);

	HINSTANCE instance = _Module.GetResourceInstance();
	HRSRC resource = ::FindResource(instance, MAKEINTRESOURCE(resource_id), RT_TOOLBAR);

	if (resource == NULL)
	{
		return NULL;
	}

	HGLOBAL global = ::LoadResource(instance, resource);

	if (global == NULL)
	{
		return NULL;
	}

	CFrameWindowImplBase<>::_AtlToolBarData *pData = (CFrameWindowImplBase<>::_AtlToolBarData *)::LockResource(global);

	if (pData == NULL)
	{
		return NULL;
	}
	match_atlassert(THIS_FILE, __LINE__Var + 13, pData->wVersion == 1);

	WORD *items = pData->items();
	int item_count = pData->wItemCount + (initial_separator ? 1 : 0);
	TBBUTTON *buttons = (TBBUTTON *)_MarkAllocaS(debug_malloc(item_count * sizeof(TBBUTTON) + _ALLOCA_S_MARKER_SIZE, false, THIS_FILE, __LINE__Var + 18, NULL, NULL, NULL), _ALLOCA_S_HEAP_MARKER);

	if (initial_separator)
	{
		buttons[0].iBitmap = 4;
		buttons[0].idCommand = 0;
		buttons[0].fsState = 0;
		buttons[0].fsStyle = TBSTYLE_SEP;
		buttons[0].dwData = 0;
		buttons[0].iString = 0;
	}

	int bitmap_count = 0;
	bool first_in_group = true;

	for (int i = 0, j = initial_separator ? 1 : 0; i < pData->wItemCount; i++, j++)
	{
		if (items[i] != 0)
		{
			buttons[j].iBitmap = bitmap_count++;
			buttons[j].idCommand = items[i];
			buttons[j].fsState = (checked_command_id == items[i]) | TBSTATE_ENABLED;
			buttons[j].fsStyle = TBSTYLE_CHECKGROUP;
			buttons[j].dwData = 0;
			buttons[j].iString = strings ? strings[i] : 0;
		}
		else
		{
			buttons[j].iBitmap = 8;
			buttons[j].idCommand = 0;
			buttons[j].fsState = 0;
			buttons[j].fsStyle = TBSTYLE_SEP;
			buttons[j].dwData = 0;
			buttons[j].iString = 0;
			first_in_group = true;
		}
	}

	HWND tool_bar = ::CreateWindowEx(0, TOOLBARCLASSNAME, NULL, style, 0, 0, 100, 100, parent, (HMENU)LongToHandle(id), _Module.GetModuleInstance(), NULL);

	::SendMessage(tool_bar, TB_BUTTONSTRUCTSIZE, sizeof(TBBUTTON), 0);

	TBADDBITMAP tbab;

	tbab.hInst = instance;
	tbab.nID = resource_id;
	::SendMessage(tool_bar, TB_ADDBITMAP, bitmap_count, (LPARAM)&tbab);
	::SendMessage(tool_bar, TB_ADDBUTTONS, item_count, (LPARAM)buttons);
	::SendMessage(tool_bar, TB_SETBITMAPSIZE, 0, MAKELONG(pData->wWidth, pData->wHeight));
	::SendMessage(tool_bar, TB_SETBUTTONSIZE, 0, MAKELONG(pData->wWidth + 7, pData->wHeight + 7));
	_freea(buttons);

	return tool_bar;
}

LRESULT CMainFrame::OnCreate(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	m_hMenu = ::LoadMenu(_Module.GetResourceInstance(), MAKEINTRESOURCE(GetWndClassInfo().m_uCommonResourceID));
	m_hAccel = ::LoadAccelerators(_Module.GetResourceInstance(), MAKEINTRESOURCE(GetWndClassInfo().m_uCommonResourceID));

	HWND command_bar = m_CmdBar.Create(m_hWnd, rcDefault, NULL, ATL_SIMPLE_CMDBAR_PANE_STYLE);

	m_CmdBar.LoadImages(IDR_MAINFRAME);
	SetMenu(m_hMenu);
	SetWindowLong(GWL_STYLE, GetWndStyle(0));
	SetWindowLong(GWL_EXSTYLE, GetWndExStyle(0));
	CreateSimpleReBar(ATL_SIMPLE_REBAR_NOBORDER_STYLE);
	AddSimpleReBarBand(command_bar);
	CreateSimpleStatusBar();
	CreateMDIClient();
	m_CmdBar.SetMDIClient(m_hWndMDIClient);
	UISetCheck(ID_VIEW_TOOLBAR, TRUE);
	UISetCheck(ID_VIEW_STATUS_BAR, TRUE);

	CMessageLoop *message_loop = _Module.GetMessageLoop();

	message_loop->AddMessageFilter(this);
	message_loop->AddIdleHandler(this);
	m_hierarchy_frame.CreateEx(m_hWndClient);
	m_property_frame.CreateEx(m_hWndClient);
	m_options_frame.CreateEx(m_hWndClient);
	m_output_frame.CreateEx(m_hWndClient);
	m_output_frame.ShowWindow(SW_HIDE);
	m_warning_dialog.Create(m_hWnd);
	global_preferences_dialog = &m_preferences_dialog;
	if (!editor_globals.no_render)
	{
		m_child_frame.CreateEx(m_hWndClient, NULL, NULL, CChildFrame::GetWndStyle(0) & ~WS_MAXIMIZEBOX);
	}
	else
	{
		UIEnable(ID_VIEW_GAME, FALSE);
	}
	UISetCheck(ID_VIEW_GAME, !editor_globals.no_render);
	UISetCheck(ID_VIEW_HIERARCHY, TRUE);
	UISetCheck(ID_VIEW_PROPERTY, TRUE);
	UISetCheck(ID_VIEW_OPTIONS, TRUE);
	if (!load_window_pref(*this))
	{
		ShowWindow(SW_SHOWMAXIMIZED);
	}
	m_folder_menu.reset(new c_manual_accelerator_handler(*this));
	window_globals.hWnd = *this;
	window_globals.hWndPresentTarget = m_child_frame.m_hWndClient;
	SetWindowText(sapien_get_window_title(editor_globals.options.scenario_path));
	sapien_autobackup_initialize();
	sapien_autobackup_reset_path();

	return 0;
}

LRESULT CMainFrame::OnClose(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	if (!editor_check_should_save())
	{
		main_exit_game();
		editor_cancel_save_on_exit();
		if (editor_globals.no_render)
		{
			::PostQuitMessage(0);
		}
	}

	return 0;
}

LRESULT CMainFrame::OnDestroy(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	save_window_pref(*this);
	bHandled = FALSE;
	sapien_autobackup_dispose();
	m_output_frame.DestroyWindow();
	m_options_frame.DestroyWindow();
	m_hierarchy_frame.DestroyWindow();
	m_property_frame.DestroyWindow();

	return 0;
}

static bool undo_stack_empty()
{
	return g_undo_stack.empty();
}

static bool redo_stack_empty()
{
	return g_redo_stack.empty();
}

static CString &get_undo_name(CString &name)
{
	name = undo_stack_empty() ? CString("") : g_undo_stack.top()->m_name;

	return name;
}

static CString &get_redo_name(CString &name)
{
	name = redo_stack_empty() ? CString("") : g_redo_stack.top()->m_name;

	return name;
}

LRESULT CMainFrame::OnInitMenu(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	bool can_edit = global_scenario_index != NONE
		&& (!tag_file_read_only(tag_get_group_tag(global_scenario_index), tag_get_name(global_scenario_index)) || editor_globals.expert_mode);

	if (!editor_globals.no_render)
	{
		UISetCheck(ID_VIEW_GAME, m_child_frame.IsWindowVisible());
	}
	UISetCheck(ID_VIEW_PROPERTY, m_property_frame.IsWindowVisible());
	UISetCheck(ID_VIEW_HIERARCHY, m_hierarchy_frame.IsWindowVisible());
	UISetCheck(ID_VIEW_OPTIONS, m_options_frame.IsWindowVisible());
	UISetCheck(ID_EDIT_EXPERT_MODE, editor_globals.expert_mode);
	UISetCheck(ID_VIEW_HEXADECIMAL_MODE, editor_globals.hexadecimal_integers);
	UIEnable(ID_SCENARIO_ADD_SCRIPT, can_edit && scenario_has_split_hs_source(global_scenario_index));
	UIEnable(ID_SCENARIO_SPLIT_AI, can_edit && !scenario_has_split_ai_resources(global_scenario_index));
	UIEnable(ID_SCENARIO_SET_ACTIVE_AI, global_scenario_index != NONE && scenario_has_split_ai_resources(global_scenario_index));
	UIEnable(ID_EDIT_UNDO, !undo_stack_empty());
	UIEnable(ID_EDIT_REDO, !redo_stack_empty());

	{
		CString undo_text;
		CString friendly_name;

		undo_text.Format(c_string_resource(0x13bb).c_str(), get_undo_name(friendly_name));
		UISetText(ID_EDIT_UNDO, undo_text);
		undo_text.Format(c_string_resource(0x141d).c_str(), get_redo_name(friendly_name));
		UISetText(ID_EDIT_REDO, undo_text);
	}

	CMenuHandle menu = (HMENU)wParam;
	CString menu_str;
	MENUITEMINFO mii = { sizeof(mii), MIIM_TYPE, 0 };
	long tag_index = editor_get_current_tag_index();

	if (tag_index != NONE)
	{
		menu_str.Format(c_string_resource(2121).c_str(), c_string_converter(tag_group_get(tag_get_group_tag(tag_index))->name).get_wide()); // "&Save %s\tCtrl-S"
		mii.dwTypeData = menu_str.LockBuffer();
		mii.cch = menu_str.GetLength();
		menu.SetMenuItemInfo(ID_FILE_SAVE, FALSE, &mii);
		menu_str.ReleaseBuffer();
		menu_str.Format(c_string_resource(2122).c_str(), c_string_converter(tag_group_get(tag_get_group_tag(tag_index))->name).get_wide()); // &Save %s &As
		mii.dwTypeData = menu_str.LockBuffer();
		mii.cch = menu_str.GetLength();
		menu.SetMenuItemInfo(ID_FILE_SAVE_AS, FALSE, &mii);
		menu_str.ReleaseBuffer();
		menu.EnableMenuItem(ID_FILE_SAVE_AS, tag_index == NONE || tag_get_group_tag(tag_index) != SCENARIO_GROUP_TAG);
	}
	menu.EnableMenuItem(ID_EDIT_DROP_OBJECTS, get_droppable_object_type(global_editor_facade->get_field_extractor()) == NONE);

	return 0;
}

LRESULT CMainFrame::OnEditUndo(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	undo_redo_undo();

	return 0;
}

LRESULT CMainFrame::OnEditRedo(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	undo_redo_redo();

	return 0;
}

LRESULT CMainFrame::OnEditExpertMode(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	editor_globals.expert_mode = !editor_globals.expert_mode;
	global_editor_facade->reset_views(true);

	return 0;
}

LRESULT CMainFrame::OnViewHexadecimalMode(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	editor_globals.hexadecimal_integers = !editor_globals.hexadecimal_integers;
	global_editor_facade->reset_views(true);

	return 0;
}

LRESULT CMainFrame::OnEditPreferences(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	m_preferences_dialog.Create(m_hWndClient);
	m_preferences_dialog.ShowWindow(SW_SHOW);

	return 0;
}

LRESULT CMainFrame::OnFileExit(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	PostMessage(WM_CLOSE);

	return 0;
}

LRESULT CMainFrame::OnFileRevert(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	console_printf("shift escape to quit");

	return 0;
}

LRESULT CMainFrame::OnViewToolBar(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	static BOOL visible = TRUE;

	visible = !visible;
	::SendMessage(m_hWndToolBar, RB_SHOWBAND, 1, visible);
	UISetCheck(ID_VIEW_TOOLBAR, visible);
	UpdateLayout();

	return 0;
}

LRESULT CMainFrame::OnViewStatusBar(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	BOOL visible = !::IsWindowVisible(m_hWndStatusBar);

	::ShowWindow(m_hWndStatusBar, visible ? SW_SHOWNOACTIVATE : SW_HIDE);
	UISetCheck(ID_VIEW_STATUS_BAR, visible);
	UpdateLayout();

	return 0;
}

LRESULT CMainFrame::OnViewGame(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	if (!editor_globals.no_render)
	{
		m_child_frame.ShowWindow(m_child_frame.IsWindowVisible() ? SW_HIDE : SW_SHOWNOACTIVATE);
		shell_screen_pause(!m_child_frame.IsWindowVisible());
	}

	return 0;
}

LRESULT CMainFrame::OnViewProperty(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	m_property_frame.ShowWindow(m_property_frame.IsWindowVisible() ? SW_HIDE : SW_SHOWNOACTIVATE);

	return 0;
}

LRESULT CMainFrame::OnViewHierarchy(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	m_hierarchy_frame.ShowWindow(m_hierarchy_frame.IsWindowVisible() ? SW_HIDE : SW_SHOWNOACTIVATE);

	return 0;
}

LRESULT CMainFrame::OnViewOptions(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	m_options_frame.ShowWindow(m_options_frame.IsWindowVisible() ? SW_HIDE : SW_SHOWNOACTIVATE);

	return 0;
}

LRESULT CMainFrame::OnWindowResetLayout(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	/* The frames keep their places while the window is maximized, and get them back when it has its former size again. */
	ShowWindow(SW_SHOWMAXIMIZED);
	m_child_frame.save_window_pref(m_child_frame);
	m_hierarchy_frame.save_window_pref(m_hierarchy_frame);
	m_property_frame.save_window_pref(m_property_frame);
	m_options_frame.save_window_pref(m_options_frame);
	m_output_frame.save_window_pref(m_output_frame);
	save_window_pref(*this);
	ShowWindow(SW_RESTORE);
	load_window_pref(*this);
	m_output_frame.load_window_pref(m_output_frame);
	m_options_frame.load_window_pref(m_options_frame);
	m_hierarchy_frame.load_window_pref(m_hierarchy_frame);
	m_property_frame.load_window_pref(m_property_frame);
	m_child_frame.load_window_pref(m_child_frame);

	return 0;
}

LRESULT CMainFrame::OnAppAbout(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	CAboutDlg dlg;

	dlg.DoModal();

	return 0;
}

LRESULT CMainFrame::OnWindowCascade(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	MDICascade();

	return 0;
}

LRESULT CMainFrame::OnWindowTile(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	MDITile();

	return 0;
}

LRESULT CMainFrame::OnWindowArrangeIcons(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	MDIIconArrange();

	return 0;
}

LRESULT CMainFrame::OnFileOpen(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	if (!editor_check_should_save())
	{
		bool loaded = false;

		loaded = editor_get_scenario(true);
		SetWindowText(sapien_get_window_title(editor_globals.options.scenario_path));
		sapien_autobackup_reset_path();
		if (loaded)
		{
			sapien_progress_show();
			main_load_map_and_wait();
			loaded = false;
		}
	}

	return 0;
}

LRESULT CMainFrame::OnFileSave(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	validate_scenario_and_show_warnings((scenario *)tag_get(SCENARIO_GROUP_TAG, global_scenario_index), &m_warning_dialog);
	if (save_current_tag())
	{
		wchar_t s[MAXIMUM_STATUS_LENGTH];
		time_t timer;
		tm tm;

		time(&timer);
		localtime_s(&tm, &timer);
		wcscpy_s(s, NUMBEROF(s), c_string_resource(0x13ad).c_str());
		_wasctime_s(&s[wcslen(s)], NUMBEROF(s) - wcslen(s), &tm);
		m_warning_dialog.m_status.SetWindowText(s);
		SetWindowText(sapien_get_window_title(editor_globals.options.scenario_path));
	}
	else
	{
		m_warning_dialog.m_status.SetWindowText(c_string_resource(0x13ae).c_str());
	}

	return 0;
}

LRESULT CMainFrame::OnFileSaveAs(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	validate_scenario_and_show_warnings((scenario *)tag_get(SCENARIO_GROUP_TAG, global_scenario_index), &m_warning_dialog);
	if (editor_save_as_scenario())
	{
		wchar_t s[MAXIMUM_STATUS_LENGTH];
		time_t timer;
		tm tm;

		time(&timer);
		localtime_s(&tm, &timer);
		wcscpy_s(s, NUMBEROF(s), c_string_resource(0x13ad).c_str());
		_wasctime_s(&s[wcslen(s)], NUMBEROF(s) - wcslen(s), &tm);
		m_warning_dialog.m_status.SetWindowText(s);
		terminal_printf(global_real_argb_white, c_string_resource(0x1017).c_str()); // mission saved
		export_hs_names();
		SetWindowText(sapien_get_window_title(editor_globals.options.scenario_path));
	}
	else
	{
		m_warning_dialog.m_status.SetWindowText(c_string_resource(0x13ae).c_str());
	}

	return 0;
}

LRESULT CMainFrame::OnFileXSync(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	c_reentrancy_guard xsync_lock(&m_xbox_resync_running);

	if (xsync_lock.entered())
	{
		if (save_current_tag())
		{
			char const *tool = "tool";

			_spawnl(_P_WAIT, tool, tool, "xsync", NULL);
		}
	}

	return 0;
}

/* 2007 has emptied the commands from here on whose body is only a return. The map does not name them and three are not in the message map of the frame:
which is which is a guess from the order in the file. */
LRESULT CMainFrame::OnXboxResync(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	return 0;
}

static bool save_current_tag(void)
{
	bool succeeded = false;

	if (editor_save() || editor_save_as())
	{
		real_argb_color white = { 1.0f, 1.0f, 1.0f, 1.0f };

		terminal_printf(&white, c_string_resource(0x1018).c_str(), c_string_converter(tag_get_name(editor_get_current_tag_index())).get_wide(),
			tag_group_get(tag_get_group_tag(editor_get_current_tag_index()))->name); // %s.%s saved
		export_hs_names();
		succeeded = true;
	}

	return succeeded;
}

static void export_hs_names(void)
{
}

LRESULT CMainFrame::OnFileExportNames(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	return 0;
}

LRESULT CMainFrame::OnFileCompile(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	return 0;
}

LRESULT CMainFrame::OnFileSplitScripts(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	return 0;
}

LRESULT CMainFrame::OnScenarioAddScript(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	return 0;
}

LRESULT CMainFrame::OnScenarioSplitAi(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	return 0;
}

LRESULT CMainFrame::OnScenarioSetActiveAi(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	return 0;
}

LRESULT CMainFrame::OnScenarioGeneratePathfindingData(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	return 0;
}

LRESULT CMainFrame::OnXboxConnect(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	return 0;
}

LRESULT CMainFrame::OnDropObjects(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	long object_type = get_droppable_object_type(global_editor_facade->get_field_extractor());

	if (object_type != NONE)
	{
		/* Asks for an object of the palette, and for a part of the names of the markers where it is put. */
		class DropObjectDialog : public CSimpleDialog<IDD_DROP_OBJECTS>
		{
		public:
			DropObjectDialog(tag_block *palette) :
				m_palette(palette)
			{
			}

			BEGIN_MSG_MAP(DropObjectDialog)
				MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
				COMMAND_RANGE_HANDLER(IDOK, IDNO, OnCloseCmd)
				CHAIN_MSG_MAP(CSimpleDialog<IDD_DROP_OBJECTS>)
			match_end_msg_map(THIS_FILE, 1169)

			LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
			{
				m_palette_list.Attach(GetDlgItem(IDC_DROP_OBJECTS_PALETTE));
				m_name_edit.Attach(GetDlgItem(IDC_DROP_OBJECTS_NAME));

				int count = m_palette.size();

				for (int index = 0; index < count; index++)
				{
					m_palette_list.AddString(c_string_converter(tag_name_strip_path(m_palette[index].reference.name)).get_wide());
				}
				m_palette_list.SetCurSel(0);

				return CSimpleDialog<IDD_DROP_OBJECTS>::OnInitDialog(uMsg, wParam, lParam, bHandled);
			}

			LRESULT OnCloseCmd(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
			{
				if (wID == IDOK)
				{
					m_palette_index = m_palette_list.GetCurSel();
					m_name_edit.GetWindowText(m_name, NUMBEROF(m_name) - 1);
				}
				::EndDialog(m_hWnd, wID);

				return 0;
			}

			CComboBox m_palette_list;
			CEdit m_name_edit;
			wchar_t m_name[32];
			short m_palette_index;
			tag_block_wrapper<scenario_object_palette_entry> m_palette;
		};

		DropObjectDialog dropDlg(get_droppable_object_palette(object_type));

		if (dropDlg.DoModal() == IDOK)
		{
			field_information_extractor *extractor = global_editor_facade->get_field_extractor();
			tag_block_wrapper<structure_marker> markers(&global_structure_bsp_get()->markers);

			for (short marker_index = 0; marker_index < markers.size(); marker_index++)
			{
				structure_marker *marker = &markers[marker_index];
				bool empty = true;

				if (PIN(object_type, 0, NUMBER_OF_OBJECT_TYPES - 1) == object_type)
				{
					long intersected_objects[MAXIMUM_OBJECTS_AT_MARKER];
					location location;

					scenario_location_from_point(&location, &marker->position);

					long object_count = objects_in_sphere(0, 0, &location, &marker->position, 0.01f, intersected_objects, MAXIMUM_OBJECTS_AT_MARKER);

					for (long index = 0; index < object_count && empty; index++)
					{
						real_point3d object_pos;

						object_get_origin(intersected_objects[index], &object_pos);
						empty = !point_in_sphere(&object_pos, &marker->position, 0.01f);
					}
				}
				else
				{
					for (long index = 0, light_count = extractor->get_tag_block()->count(); empty && index < light_count; index++)
					{
						s_scenario_light *light = (s_scenario_light *)extractor->get_tag_block()->get_element(index);

						empty = !point_in_sphere(&light->object.position, &marker->position, 0.01f);
					}
				}
				if (empty && strstr(marker->name, c_string_converter(dropDlg.m_name).get_utf8()))
				{
					long datum_index = global_editor_facade->add_item(false);

					if (datum_index != NONE)
					{
						real_matrix4x3 matrix;

						matrix4x3_rotation_from_quaternion(&matrix, &marker->rotation);

						s_scenario_object *datum = (s_scenario_object *)extractor->get_tag_block()->get_element(datum_index);

						if (datum)
						{
							datum->object.position = marker->position;
							matrix4x3_rotation_to_angles(&matrix, &datum->object.rotation);
							datum->header.palette_entry_index = dropDlg.m_palette_index;

							object_edit_message message;

							message.type = _object_edit_message_new_object;
							/* one statement: with two the original's registers differ */
							message.extractor = global_editor_facade->get_field_extractor(),
							message.index = datum_index;
							global_object_editing_blackboard->post_message(message);
						}
						editor_set_modified(NONE, true);
					}
					else
					{
						::MessageBox(window_globals.hWnd, c_string_resource(0x13af).c_str(), c_string_resource(585).c_str(), MB_ICONINFORMATION); // Couldn't add another object...
						break;
					}
				}
			}
		}
		global_editor_facade->reset_views(true);
	}

	return 0;
}

/* Asks for a structure bsp. */
class BSPDialog :
	public CSimpleDialog<IDD_SWITCH_BSP>,
	public CWinDataExchange<BSPDialog>
{
public:
	BEGIN_MSG_MAP(BSPDialog)
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		COMMAND_RANGE_HANDLER(IDOK, IDNO, OnCloseCmd)
		CHAIN_MSG_MAP(CSimpleDialog<IDD_SWITCH_BSP>)
	match_end_msg_map(THIS_FILE, 1316)

	BEGIN_DDX_MAP(BSPDialog)
	END_DDX_MAP()

	LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		m_structure_bsps.Attach(GetDlgItem(IDC_STRUCTURE_BSP_LIST));
		for (int index = 0; index < global_scenario_get()->structure_bsp_references.count; index++)
		{
			char const *path =
				TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1330, global_scenario_get())->structure_bsp_references, index, scenario_structure_bsp_reference)->structure_bsp.name;

			m_structure_bsps.AddString(c_string_converter(tag_name_get_file_name(path)).get_wide());
		}
		m_structure_bsp_index = global_scenario_get()->structure_bsp_references.count > 0 ? 0 : NONE;
		m_structure_bsps.SetCurSel(global_structure_bsp_index);
		DoDataExchange(DDX_LOAD);

		return CSimpleDialog<IDD_SWITCH_BSP>::OnInitDialog(uMsg, wParam, lParam, bHandled);
	}

	LRESULT OnCloseCmd(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		if (wID == IDOK)
		{
			m_structure_bsp_index = m_structure_bsps.GetCurSel();
			DoDataExchange(DDX_SAVE);
		}
		::EndDialog(m_hWnd, wID);

		return 0;
	}

	CComboBox m_structure_bsps;
	short m_structure_bsp_index;
};

LRESULT CMainFrame::OnSwitchBsp(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	match_line_base(1357);

	bool can_switch = true;

	if (can_switch)
	{
		short structure_bsp_index = NONE;

		{
			BSPDialog bspDialog;

			if (bspDialog.DoModal() == IDOK)
			{
				structure_bsp_index = bspDialog.m_structure_bsp_index;
			}
		}
		if (structure_bsp_index != NONE && structure_bsp_index != global_structure_bsp_index)
		{
			void *current_ui_state;

			global_editor_facade->save_ui_state(&current_ui_state);
			global_editor_facade->dispose_from_old_map();
			scenario_switch_structure_bsp(structure_bsp_index);
			global_editor_facade->initialize_for_new_map();

			char const *path =
				TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, __LINE__Var + 48, global_scenario_get())->structure_bsp_references, structure_bsp_index, scenario_structure_bsp_reference)->structure_bsp.name;

			console_printf("switched bsp to %s", tag_name_get_file_name(path));
			global_editor_facade->restore_ui_state(&current_ui_state);
		}
	}

	return 0;
}

/* Nothing calls it; the name is a guess. */
bool main_frame_get_unknown_1147335(void)
{
	return unknown_1147335;
}

void editor_set_option_dialog(int dialog_id, CMessageMap *message_map)
{
	match_line_base(1438);

	match_assert(THIS_FILE, __LINE__Var + 1, main_frame);
	main_frame->m_options_frame.m_view.SetDialog(dialog_id, message_map);
}

LRESULT CMainFrame::OnNavigate(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	if (wID == ID_NAVIGATE_BACK)
	{
		global_editor_facade->navigate_back();
	}
	else if (wID == ID_NAVIGATE_FORWARD)
	{
		global_editor_facade->navigate_forward();
	}

	return 0;
}

LRESULT CMainFrame::OnFileImportComments(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	c_string_resource filter_from_table(0x13b0); // exported comment file|*.txt
	CString filter(filter_from_table.c_str());

	filter.Replace('|', '\0');

	CFileDialog file_box(TRUE, L"txt", NULL, OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR, filter, *this);

	if (file_box.DoModal() == IDOK)
	{
		if (!editor_can_edit_block(global_scenario_index, global_editor_facade->get_root_block_interface()->resolve_block_reference(&editor_comment_block)))
		{
			tag_block_delete_all_elements(&global_scenario_get()->comments);
		}
		editor_flags_import(c_string_converter(file_box.m_ofn.lpstrFile).get_utf8());
		global_editor_facade->reset_views(true);
	}

	return 0;
}

LRESULT CMainFrame::OnOutputClear(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	m_output_frame.m_view.SetWindowText(L"");

	return 0;
}

LRESULT CMainFrame::OnHelpContents(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	wchar_t toolsDir[MAX_PATH];

	if (!architect_get_tools_directory(toolsDir, MAX_PATH))
	{
		return 0;
	}
	::ShellExecute(::GetActiveWindow(), L"open", L"halo 2 map editor.chm", NULL, toolsDir, SW_SHOW);

	return 0;
}
