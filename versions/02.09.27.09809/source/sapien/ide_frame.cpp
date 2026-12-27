/* ---------- headers */

#include "stdafx.h"
#include "sapien/ide_frame.h"
#include "ai/ai.h"
#include "ai/sector.h"
#include "cache/cache_files.h"
#include "cseries/progress.h"
#include "editor/editor_flags.h"
#include "hs/hs.h"
#include "interface/terminal.h"
#include "main/console.h"
#include "main/main.h"
#include "main/main_game.h"
#include "main/main_time.h"
#include "networking/tools/remote_command.h"
#include "objects/object_placement.h"
#include "objects/object_scenario_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "sapien/editor.h"
#include "sapien/editor_can_edit.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/editor_names.h"
#include "sapien/editor_save.h"
#include "sapien/field_information_extractor.h"
#include "sapien/object_editing_message_board.h"
#include "sapien/scenario_block_field_extractor.h"
#include "sapien/tag_block_interface.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "scenario/scenario_lights.h"
#include "scenario/scenario_resource_definitions.h"
#include "shell/shell_xbox.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_files_sync.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tool_files_windows.h"

#include <process.h>
#include <shlwapi.h>
#include <stdio.h>
#include <string.h>
#include <xboxdbg.h>

/* The assertions of tag_helpers.h are missing in this object, unlike in the others: here the macro was that of the C library's assert.h,
probably, which is empty. */
#undef match_assert
#define match_assert(file, line, expression) ((void)0)

#include "toolbox/file_helpers.h"
#include "toolbox/tag_helpers.h"

/* ---------- constants */

enum
{
	MAXIMUM_HS_TOKENS = 4096,
	NUMBER_OF_HS_KEYWORD_GROUPS = 20,
	MAXIMUM_OBJECTS_AT_MARKER = 256,
	MAXIMUM_HS_ERROR_LENGTH = 1024,

	/* The lights of the scenario can be dropped, too, but they are not among the objects. */
	_droppable_object_light = NUMBER_OF_OBJECT_TYPES
};

/* ---------- types */

class CAboutDlg : public CDialogImpl<CAboutDlg>
{
public:
	enum
	{
		IDD = IDD_ABOUTBOX
	};

	BEGIN_MSG_MAP(CAboutDlg)
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		COMMAND_ID_HANDLER(IDOK, OnCloseCmd)
		COMMAND_ID_HANDLER(IDCANCEL, OnCloseCmd)
	END_MSG_MAP()

	LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		CenterWindow(GetParent());

		return TRUE;
	}

	LRESULT OnCloseCmd(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		EndDialog(wID);

		return 0;
	}
};

/* Asks for the name of the Xbox to connect to. */
class CXboxNameDlg : public CDialogImpl<CXboxNameDlg>, public CWinDataExchange<CXboxNameDlg>
{
public:
	enum
	{
		IDD = IDD_XBOX_NAME
	};

	BEGIN_MSG_MAP(CXboxNameDlg)
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		COMMAND_ID_HANDLER(IDOK, OnOK)
		COMMAND_ID_HANDLER(IDCANCEL, OnCancel)
	END_MSG_MAP()

	BEGIN_DDX_MAP(CXboxNameDlg)
		DDX_TEXT(IDC_XBOX_NAME, m_name)
	END_DDX_MAP()

	LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		CenterWindow();
		SetWindowText("Target machine");
		DoDataExchange(DDX_LOAD);

		return TRUE;
	}

	LRESULT OnOK(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		if (DoDataExchange(DDX_SAVE))
		{
			EndDialog(wID);
		}

		return 0;
	}

	LRESULT OnCancel(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		EndDialog(wID);

		return 0;
	}

	CString m_name;
};

/* Asks for one of the two ai resources of the scenario. */
class CSelectAiDlg : public CDialogImpl<CSelectAiDlg>, public CWinDataExchange<CSelectAiDlg>
{
public:
	enum
	{
		IDD = IDD_SELECT_AI
	};

	BEGIN_MSG_MAP(CSelectAiDlg)
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		COMMAND_ID_HANDLER(IDOK, OnOK)
		COMMAND_ID_HANDLER(IDCANCEL, OnCancel)
	END_MSG_MAP()

	BEGIN_DDX_MAP(CSelectAiDlg)
		DDX_TEXT(IDC_AI_DESCRIPTION, m_description)
		DDX_INT(IDC_AI_TYPE_LIST, m_type)
	END_DDX_MAP()

	LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		CenterWindow();
		SetWindowText(m_title);

		CListBox list = GetDlgItem(IDC_AI_TYPE_LIST);

		list.InsertString(_scenario_ai_resource0, "master");
		list.InsertString(_scenario_ai_resource1, "cinematic");
		list.SetCurSel(m_type);
		DoDataExchange(DDX_LOAD);

		return TRUE;
	}

	LRESULT OnOK(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		if (DoDataExchange(DDX_SAVE))
		{
			CListBox list = GetDlgItem(IDC_AI_TYPE_LIST);

			m_type = list.GetCurSel();
			EndDialog(wID);
		}

		return 0;
	}

	LRESULT OnCancel(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		EndDialog(wID);

		return 0;
	}

	int m_type;
	CString m_title;
	CString m_description;
};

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
	END_MSG_MAP()

	LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		m_structure_bsps = GetDlgItem(IDC_STRUCTURE_BSP_LIST);
		for (int index = 0; index < global_scenario_get()->structure_bsp_references.count; index++)
		{
			scenario_structure_bsp_reference *reference =
				TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->structure_bsp_references, index, scenario_structure_bsp_reference);
			char const *path = reference->structure_bsp.name;
			char const *name = strrchr(path, '\\');

			if (name == NULL)
			{
				name = path;
			}
			else
			{
				name++;
			}
			m_structure_bsps.AddString(name);
		}
		m_structure_bsps.SetCurSel(global_structure_bsp_index);

		return CSimpleDialog<IDD_SWITCH_BSP>::OnInitDialog(uMsg, wParam, lParam, bHandled);
	}

	LRESULT OnCloseCmd(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		if (wID == IDOK)
		{
			m_structure_bsp_index = m_structure_bsps.GetCurSel();
		}
		::EndDialog(m_hWnd, wID);

		return 0;
	}

	CComboBox m_structure_bsps;
	short m_structure_bsp_index;
};

/* Keeps a command of the frame from running while it runs already. */
class c_command_running
{
public:
	c_command_running(bool *running) :
		m_running(running),
		m_was_running(*running)
	{
		if (!m_was_running)
		{
			*m_running = true;
		}
	}

	~c_command_running()
	{
		if (!m_was_running)
		{
			*m_running = false;
		}
	}

	bool was_running() const
	{
		return m_was_running;
	}

private:
	bool *m_running;
	bool m_was_running;
};

/* ---------- prototypes */

void hs_rebuild_and_compile(char *error_buffer, long buffer_length);
void hs_scenario_get_script_directories(char const *tag_path, char *data_directory, long data_directory_size, char *tag_directory, long tag_directory_size);
bool scenario_add_hs_source(long scenario_index, char const *name);
bool scenario_rebuild_hs_source(long scenario_index);
bool scenario_split_hs_source(long scenario_index);
void tag_files_sync_get_xbox_directory(char *directory, long maximum_length);

void editor_cancel_save_on_exit(void);
void editor_facade_push_ui_state(void);
void editor_facade_pop_ui_state(void);
bool editor_save_scenario(bool check_read_only);
bool editor_save_scenario_resources(long scenario_index, bool split, bool save, bool save_as);

static void export_hs_names(void);
static bool save_current_tag(void);

static long get_droppable_object_type(field_information_extractor *extractor);

/* ---------- globals */

extern tag_block_definition editor_comment_block;

/* also the text of the errors of the names, in editor_names.cpp */
extern char editor_names_errors[MAXIMUM_HS_ERROR_LENGTH];

/* ---------- code */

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
	if (!editor_globals.no_render)
	{
		m_child_frame.CreateEx(m_hWndClient, NULL, NULL,
			WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | WS_MINIMIZEBOX);
	}
	else
	{
		UIEnable(ID_VIEW_GAME, FALSE);
	}
	UISetCheck(ID_VIEW_GAME, !editor_globals.no_render);
	UISetCheck(ID_VIEW_HIERARCHY, TRUE);
	UISetCheck(ID_VIEW_PROPERTY, TRUE);
	UISetCheck(ID_VIEW_OPTIONS, TRUE);
	if (!load_window_pref(m_hWnd))
	{
		ShowWindow(SW_SHOWMAXIMIZED);
	}
	m_folder_menu.reset(new c_manual_accelerator_handler(*this));
	window_globals.hWnd = m_hWnd;
	window_globals.hWndPresentTarget = m_child_frame.m_hWndClient;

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
	m_output_frame.DestroyWindow();
	m_options_frame.DestroyWindow();
	m_hierarchy_frame.DestroyWindow();
	m_property_frame.DestroyWindow();

	return 0;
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
	UIEnable(ID_SCENARIO_SPLIT_RESOURCES, can_edit && !scenario_has_split_scenario_resources(global_scenario_index));
	UISetCheck(ID_EDIT_EXPERT_MODE, editor_globals.expert_mode);
	UISetCheck(ID_VIEW_HEXADECIMAL_MODE, editor_globals.hexadecimal_integers);
	UIEnable(ID_SCENARIO_SPLIT_SCRIPTS, can_edit && !scenario_has_split_hs_source(global_scenario_index));
	UIEnable(ID_SCENARIO_ADD_SCRIPT, can_edit && scenario_has_split_hs_source(global_scenario_index));
	UIEnable(ID_SCENARIO_SPLIT_AI, can_edit && !scenario_has_split_ai_resources(global_scenario_index));
	UIEnable(ID_SCENARIO_SET_ACTIVE_AI, global_scenario_index != NONE && scenario_has_split_ai_resources(global_scenario_index));

	CMenuHandle menu = (HMENU)wParam;
	CString menu_str;
	MENUITEMINFO mii = { sizeof(mii), MIIM_TYPE, 0 };
	long tag_index = editor_get_current_tag_index();

	if (tag_index != NONE)
	{
		menu_str.Format("&Save %s\tCtrl-S", tag_group_get(tag_get_group_tag(tag_index))->name);
		mii.dwTypeData = menu_str.LockBuffer();
		mii.cch = menu_str.GetLength();
		menu.SetMenuItemInfo(ID_FILE_SAVE, FALSE, &mii);
		menu_str.ReleaseBuffer();
		menu_str.Format("&Save %s &As", tag_group_get(tag_get_group_tag(tag_index))->name);
		mii.dwTypeData = menu_str.LockBuffer();
		mii.cch = menu_str.GetLength();
		menu.SetMenuItemInfo(ID_FILE_SAVE_AS, FALSE, &mii);
		menu_str.ReleaseBuffer();
		menu.EnableMenuItem(ID_FILE_SAVE_AS, tag_get_group_tag(tag_index) != SCENARIO_GROUP_TAG);
	}
	menu.EnableMenuItem(ID_EDIT_DROP_OBJECTS, get_droppable_object_type(global_editor_facade->get_field_extractor()) == NONE);

	return 0;
}

LRESULT CMainFrame::OnFileOpen(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	if (!editor_check_should_save())
	{
		editor_get_scenario(true);
	}

	return 0;
}

static bool save_current_tag(void)
{
	bool succeeded = false;

	if (editor_save() || editor_save_as())
	{
		real_argb_color white = { 1.0f, 1.0f, 1.0f, 1.0f };

		terminal_printf(&white, "%s.%s saved", tag_get_name(editor_get_current_tag_index()),
			tag_group_get(tag_get_group_tag(editor_get_current_tag_index()))->name);
		export_hs_names();
		succeeded = true;
	}

	return succeeded;
}

LRESULT CMainFrame::OnFileSave(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	save_current_tag();

	return 0;
}

LRESULT CMainFrame::OnFileSaveAs(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	if (editor_save_as_scenario())
	{
		terminal_printf(global_real_argb_white, "mission saved");
		export_hs_names();
	}

	return 0;
}

LRESULT CMainFrame::OnFileXSync(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	c_command_running xsync_lock(&m_xbox_resync_running);

	if (!xsync_lock.was_running())
	{
		if (save_current_tag())
		{
			_spawnl(_P_WAIT, "tool", "tool", "xsync", NULL);
		}
	}

	return 0;
}

/* Writes the names of the scripts for the editor of texts, if the user has chosen a file for them. */
static void export_hs_names(void)
{
	char path[MAX_PATH + 1];
	int size = sizeof(path);

	if (editor_get_registry_string("default_hs_export_path", path, &size))
	{
		FILE *file = fopen(path, "w+");

		if (file)
		{
			char const *names[MAXIMUM_HS_TOKENS];
			char const *keyword_groups[NUMBER_OF_HS_KEYWORD_GROUPS] =
			{
				"keyword", "keyword", "keyword", "keyword", "user3", "keyword",
				"user1", "user1", "user3", "user1", "user1", "user1",
				"user2", "user2", "user2",
				"user3", "user3", "user3", "user3", "user3"
			};

			for (int type = 0; type < NUMBER_OF_HS_KEYWORD_GROUPS; type++)
			{
				short count = hs_tokens_enumerate(NULL, FLAG(type), names, MAXIMUM_HS_TOKENS);

				fprintf(file, "%s ", keyword_groups[type]);
				for (short index = 0; index < count; index++)
				{
					fprintf(file, "%s ", names[index]);
				}
				fprintf(file, "\n");
			}
			fclose(file);
			console_printf("script names successfully exported");
		}
		else
		{
			::MessageBox(NULL, "Couldn't export scenario script syntax data.", "Whoops", MB_OK);
		}
	}
}

LRESULT CMainFrame::OnFileExportNames(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	char path[MAX_PATH + 1];
	int size = sizeof(path);

	if (!editor_get_registry_string("default_hs_export_path", path, &size))
	{
		::GetCurrentDirectory(sizeof(path), path);
		::PathAppend(path, "hsc_scenario.syninc");
	}

	CFileDialog dialog(FALSE, "syninc", path, OFN_HIDEREADONLY | OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR, "hsc syntax file\0*.syninc", *this);

	if (dialog.DoModal() == IDOK)
	{
		editor_set_registry_string("default_hs_export_path", dialog.m_ofn.lpstrFile);
		export_hs_names();
	}

	return 0;
}

LRESULT CMainFrame::OnFileCompile(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	bool split_ai = false;

	if (scenario_has_split_ai_resources(global_scenario_index))
	{
		split_ai = true;
		if (editor_is_tag_modified(global_scenario_index))
		{
			switch (MessageBox("Would you like to save the current AI resource?", "", MB_YESNOCANCEL))
			{
			case IDYES:
				split_ai = scenario_save_ai_resource(global_scenario_index, scenario_get_active_ai_type());
				if (!split_ai)
				{
					MessageBox("Couldn't save ai...", "ERROR!", MB_OK);
				}
				break;
			case IDNO:
				break;
			default:
				split_ai = false;
				break;
			}
		}
	}
	if (split_ai == scenario_has_split_ai_resources(global_scenario_index))
	{
		CString error_string;
		void *ui_state;

		global_editor_facade->save_ui_state(&ui_state);
		ai_reset();
		progress_new("compiling scripts");
		if (scenario_has_split_ai_resources(global_scenario_index) && split_ai)
		{
			progress_update_with_description(0, 2, "merging ai resources");
			scenario_merge_ai_resources(global_scenario_index, false);
		}
		if (validate_names(&error_string) && scenario_rebuild_hs_source(global_scenario_index))
		{
			progress_update_with_description(1, 2, "compiling");
			hs_rebuild_and_compile(editor_names_errors, sizeof(editor_names_errors));
			m_output_frame.m_view.AppendText(editor_names_errors);
			editor_set_modified(global_scenario_index, true);
		}
		if (!error_string.IsEmpty())
		{
			m_output_frame.m_view.AppendText(error_string);
			m_output_frame.m_view.AppendText("\n");
		}
		if (scenario_has_split_ai_resources(global_scenario_index) && split_ai)
		{
			progress_update_with_description(2, 2, "reloading ai resource");
			scenario_merge_ai_resources(global_scenario_index, true);
			terminal_suppress_output(true);
			hs_rebuild_and_compile(NULL, 0);
			terminal_suppress_output(false);
		}
		global_editor_facade->reset_views(true);
		global_editor_facade->restore_ui_state(&ui_state);
		progress_done();
		main_time_reset();
	}

	return 0;
}

LRESULT CMainFrame::OnFileSplitResources(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	if (editor_save_scenario(false) || editor_save_as_scenario())
	{
		bool succeeded = editor_save_scenario_resources(global_scenario_index, true, true, true) && editor_save_scenario(false);

		console_printf("resource split %s.", succeeded ? "succeeded" : "failed");
		if (succeeded)
		{
			global_editor_facade->update_undo_resource_state();
		}
	}

	return 0;
}

LRESULT CMainFrame::OnFileSplitScripts(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	scenario_rebuild_hs_source(global_scenario_index);

	bool succeeded = scenario_split_hs_source(global_scenario_index);

	if (succeeded)
	{
		global_editor_facade->update_undo_resource_state();
		editor_set_modified(global_scenario_index, true);
	}
	console_printf("script split %s.", succeeded ? "succeeded" : "failed");

	return 0;
}

LRESULT CMainFrame::OnFileExit(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	PostMessage(WM_CLOSE);

	return 0;
}

LRESULT CMainFrame::OnXboxConnect(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	CXboxNameDlg dialog;
	DWORD length = MAX_PATH;

	DmGetXboxName(dialog.m_name.GetBuffer(MAX_PATH + 1), &length);
	dialog.m_name.ReleaseBuffer();

	bool done;

	do
	{
		if (dialog.DoModal() == IDOK)
		{
			done = remote_command_connect(dialog.m_name) != 0;
			if (done && xbox_initialize_connection(NULL))
			{
				char root_directory[256];

				tag_files_sync_get_xbox_directory(root_directory, sizeof(root_directory));
				xbox_set_root_directory(root_directory);
			}
		}
		else
		{
			done = true;
		}
	}
	while (!done);

	return 0;
}

LRESULT CMainFrame::OnXboxResync(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	c_command_running running(&m_xbox_resync_running);

	if (!running.was_running())
	{
		if (tag_file_read_only(tag_get_group_tag(global_scenario_index), tag_get_name(global_scenario_index)) || save_current_tag())
		{
			s_file_reference file;
			unsigned long error;

			if (file_reference_create_temporary(&file) && file_open(&file, FLAG(_permission_write_bit), &error))
			{
				{
					c_file_formatted_output output(&file);
					tag_iterator iterator;

					tag_iterator_new(&iterator, NONE);
					long tag_index = tag_iterator_next(&iterator);

					while (tag_index != NONE)
					{
						output.printf("%s.%s\r\n", tag_get_name(tag_index), tag_group_get(tag_get_group_tag(tag_index))->name);

						tag_index = tag_iterator_next(&iterator);
					}
				}
				file_close(&file);

				char path[256];

				file_reference_get_fullpath(&file, path);
				_spawnl(_P_WAIT, "tool", "tool", "xsync-list-only-newer", path, NULL);
				file_delete(&file);
			}
		}
	}

	return 0;
}

LRESULT CMainFrame::OnScenarioAddScript(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	if (!tag_file_read_only(tag_get_group_tag(global_scenario_index), tag_get_name(global_scenario_index))
		&& scenario_has_split_hs_source(global_scenario_index))
	{
		CFileDialog dialog(TRUE, "hsc", NULL, OFN_HIDEREADONLY | OFN_NOCHANGEDIR, "hsc files\0*.hsc", window_globals.hWnd);
		char data_directory[256];
		char tag_directory[256];

		hs_scenario_get_script_directories(tag_get_name(global_scenario_index), data_directory, sizeof(data_directory), tag_directory, sizeof(tag_directory));
		dialog.m_ofn.lpstrInitialDir = data_directory;
		if (dialog.DoModal() == IDOK)
		{
			char current_directory[MAX_PATH + 1];
			char path[MAX_PATH + 1];
			char relative_path[MAX_PATH + 1];

			::GetCurrentDirectory(MAX_PATH, current_directory);
			::PathRelativePathTo(relative_path, current_directory, FILE_ATTRIBUTE_DIRECTORY, dialog.m_ofn.lpstrFile, 0);
			::PathCanonicalize(path, relative_path);
			csstrnlwr(path, sizeof(path));
			if (scenario_add_hs_source(global_scenario_index, path))
			{
				console_printf("added '%s' successfully.", tag_name_strip_path(relative_path));
				global_editor_facade->update_undo_resource_state();
				editor_set_modified(global_scenario_index, true);
			}
			else
			{
				console_printf("failed to add '%s'.", tag_name_strip_path(relative_path));
			}
		}
	}

	return 0;
}

LRESULT CMainFrame::OnScenarioSplitAi(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	if (!scenario_has_split_ai_resources(global_scenario_index))
	{
		CSelectAiDlg dialog;

		dialog.m_type = scenario_get_active_ai_type();
		dialog.m_description = "Select AI type to save to";
		dialog.m_title = "Split AI";
		if (dialog.DoModal() == IDOK)
		{
			bool succeeded = scenario_split_ai_resources(global_scenario_index, (scenario_ai_resource_type)dialog.m_type);

			console_printf("AI split %s.", succeeded ? "succeeded" : "failed");
			if (succeeded)
			{
				global_editor_facade->update_undo_resource_state();
				editor_set_modified(global_scenario_index, true);
			}
		}
	}

	return 0;
}

LRESULT CMainFrame::OnScenarioSetActiveAi(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	CSelectAiDlg dialog;

	dialog.m_type = (scenario_get_active_ai_type() + 1) % k_number_of_scenario_ai_types;
	dialog.m_description = "Select AI type to switch to";
	dialog.m_title = "Split AI";

	bool switch_ai = dialog.DoModal() == IDOK;
	scenario_ai_resource_type old_type = scenario_get_active_ai_type();

	if (switch_ai)
	{
		if (editor_is_tag_modified(global_scenario_index))
		{
			switch (MessageBox("Would you like to save the current AI resource?", "", MB_YESNOCANCEL))
			{
			case IDYES:
				switch_ai = scenario_save_ai_resource(global_scenario_index, old_type);
				break;
			case IDNO:
				break;
			default:
				switch_ai = false;
				break;
			}
		}
		if (switch_ai)
		{
			bool succeeded = scenario_set_active_ai_resource(global_scenario_index, (scenario_ai_resource_type)dialog.m_type);

			console_printf("AI switch to %s %s.", scenario_get_ai_type_name((scenario_ai_resource_type)dialog.m_type), succeeded ? "succeeded" : "failed");
			if (succeeded)
			{
				global_editor_facade->update_undo_resource_state();
				editor_set_modified(global_scenario_index, true);
			}
			else
			{
				console_printf("Attempting to reset AI resource...");
				if (!scenario_set_active_ai_resource(global_scenario_index, old_type))
				{
					MessageBox("AI resource failed to reload. You should restart sapien.", "Uh oh...", MB_OK);
				}
			}
			main_game_reset_map();
			global_editor_facade->reset_views(true);
		}
	}

	return 0;
}

LRESULT CMainFrame::OnScenarioGeneratePathfindingData(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	editor_facade_push_ui_state();
	if (pathfinding_data_generate_all())
	{
		console_printf("new pathfinding data generated for scenario");
		editor_set_modified(global_scenario_index, true);
	}
	editor_facade_pop_ui_state();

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
	tag_block *palette_block = NULL;

	if (PIN(object_type, 0, NUMBER_OF_OBJECT_TYPES - 1) == object_type)
	{
		palette_block = scenario_get_object_type_scenario_palette(global_scenario_get(), (e_object_type)object_type);
	}
	else if (object_type == _droppable_object_light)
	{
		palette_block = &global_scenario_get()->lights_palette;
	}

	return palette_block;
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
			END_MSG_MAP()

			LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
			{
				m_palette_list.Attach(GetDlgItem(IDC_DROP_OBJECTS_PALETTE));
				m_name_edit.Attach(GetDlgItem(IDC_DROP_OBJECTS_NAME));

				int count = m_palette.size();

				for (int index = 0; index < count; index++)
				{
					m_palette_list.AddString(tag_name_strip_path(m_palette[index].reference.name));
				}
				m_palette_list.SetCurSel(0);
				ExecuteDlgInit(IDD_DROP_OBJECTS);
				CenterWindow(GetParent());

				return TRUE;
			}

			LRESULT OnCloseCmd(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
			{
				if (wID == IDOK)
				{
					m_palette_index = m_palette_list.GetCurSel();
					m_name_edit.GetWindowText(m_name, sizeof(m_name) - 1);
				}
				::EndDialog(m_hWnd, wID);

				return 0;
			}

			CComboBox m_palette_list;
			CEdit m_name_edit;
			char m_name[32];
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
				if (empty && strstr(marker->name, dropDlg.m_name))
				{
					long datum_index = global_editor_facade->add_item(false);

					if (datum_index == NONE)
					{
						::MessageBox(window_globals.hWnd, "Couldn't add another object...", "Ooops", MB_ICONINFORMATION);
						break;
					}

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
						message.extractor = global_editor_facade->get_field_extractor();
						message.index = datum_index;
						global_object_editing_blackboard->post_message(message);
					}
					editor_set_modified(NONE, true);
				}
			}
		}
		global_editor_facade->reset_views(true);
	}

	return 0;
}

LRESULT CMainFrame::OnSwitchBsp(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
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

		char const *path = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->structure_bsp_references, structure_bsp_index, scenario_structure_bsp_reference)->structure_bsp.name;
		char const *name = strrchr(path, '\\');

		if (name == NULL)
		{
			name = path;
		}
		else
		{
			name++;
		}
		console_printf("switched bsp to %s", name);
		global_editor_facade->restore_ui_state(&current_ui_state);
	}

	return 0;
}

LRESULT CMainFrame::OnEditUndo(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	global_editor_facade->revert_to_undo_state();

	return 0;
}

LRESULT CMainFrame::OnEditRedo(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	global_editor_facade->redo_last_undo_action();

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

LRESULT CMainFrame::OnWindowResetLayout(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	/* The frames keep their places while the window is maximized, and get them back when it has its former size again. */
	ShowWindow(SW_SHOWMAXIMIZED);
	m_child_frame.save_window_pref(m_child_frame);
	m_hierarchy_frame.save_window_pref(m_hierarchy_frame);
	m_property_frame.save_window_pref(m_property_frame);
	m_options_frame.save_window_pref(m_options_frame);
	m_output_frame.save_window_pref(m_output_frame);
	save_window_pref(m_hWnd);
	ShowWindow(SW_RESTORE);
	load_window_pref(m_hWnd);
	m_output_frame.load_window_pref(m_output_frame);
	m_options_frame.load_window_pref(m_options_frame);
	m_hierarchy_frame.load_window_pref(m_hierarchy_frame);
	m_property_frame.load_window_pref(m_property_frame);
	m_child_frame.load_window_pref(m_child_frame);

	return 0;
}

LRESULT CMainFrame::OnFileImportComments(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	CFileDialog file_box(TRUE, "txt", NULL, OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR, "exported comment file\0*.txt", *this);

	if (file_box.DoModal() == IDOK)
	{
		if (!editor_can_edit_block(global_scenario_index, global_editor_facade->get_root_block_interface()->resolve_block_reference(&editor_comment_block)))
		{
			tag_block_delete_all_elements(&global_scenario_get()->comments);
		}
		editor_flags_import(file_box.m_ofn.lpstrFile);
		global_editor_facade->reset_views(true);
	}

	return 0;
}

LRESULT CMainFrame::OnOutputClear(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	m_output_frame.m_view.SetWindowText("");

	return 0;
}

LRESULT CMainFrame::OnFileRevert(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	console_printf("shift escape to quit");

	return 0;
}

void editor_set_option_dialog(int dialog_id, CMessageMap *message_map)
{
	main_frame->m_options_frame.m_view.SetDialog(dialog_id, message_map);
}
