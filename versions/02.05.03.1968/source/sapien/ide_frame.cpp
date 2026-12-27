/* ---------- headers */

#include "sapien/stdafx.h"
#include "sapien/ide_frame.h"
#include "ai/ai.h"
#include "ai/sector.h"
#include "camera/editor_flying_camera.h"
#include "cseries/progress.h"
#include "hs/hs.h"
#include "interface/terminal.h"
#include "main/console.h"
#include "main/main.h"
#include "networking/tools/remote_command.h"
#include "objects/object_placement.h"
#include "objects/object_scenario_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "sapien/editor.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/editor_names.h"
#include "sapien/editor_save.h"
#include "sapien/field_information_extractor.h"
#include "sapien/object_editing_message_board.h"
#include "sapien/scenario_save.h"
#include "sapien/tag_block_interface.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "scenario/scenario_resource_definitions.h"
#include "shell/shell_xbox.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_files_xbox.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tool_files_windows.h"

#include <shlwapi.h>
#include <stdio.h>
#include <string.h>
#include <xboxdbg.h>

/* The assertions of tag_helpers.h are missing in this object, unlike in the others: here the macro was that of the C library's assert.h,
probably, which is empty. */
#undef match_assert
#define match_assert(file, line, expression) ((void)0)

#include "toolbox/tag_helpers.h"

/* ---------- constants */

enum
{
	MAXIMUM_HS_TOKENS = 4096,
	NUMBER_OF_HS_KEYWORD_GROUPS = 20,
	MAXIMUM_OBJECTS_AT_MARKER = 512,
	NUMBER_OF_COPIED_PALETTES = 4
};

/* ---------- macros */

/* DDX_CHECK for a flag of a variable. */
#define DDX_CHECK_FLAG(nID, flags, bit) \
	if (nCtlID == (UINT)-1 || nCtlID == nID) \
	{ \
		int value = TEST_FLAG(flags, bit); \
		DDX_Check(nID, value, bSaveAndValidate); \
		if (bSaveAndValidate) \
		{ \
			SET_FLAG(flags, bit, value); \
		} \
	}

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

/* Asks for a structure bsp, and for the palettes that are copied from the present one to it. */
class BSPDialog : public CSimpleDialog<IDD_SWITCH_BSP>, public CWinDataExchange<BSPDialog>
{
public:
	enum
	{
		_copy_fog_palette_bit = 0,
		_copy_background_sound_palette_bit,
		_copy_sound_environment_palette_bit,
		_copy_weather_palette_bit
	};

	BEGIN_MSG_MAP(BSPDialog)
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		COMMAND_RANGE_HANDLER(IDOK, IDNO, OnCloseCmd)
		CHAIN_MSG_MAP(CSimpleDialog<IDD_SWITCH_BSP>)
	END_MSG_MAP()

	BEGIN_DDX_MAP(BSPDialog)
		DDX_CHECK_FLAG(IDC_COPY_FOG_PALETTE, m_flags, _copy_fog_palette_bit)
		DDX_CHECK_FLAG(IDC_COPY_BACKGROUND_SOUND_PALETTE, m_flags, _copy_background_sound_palette_bit)
		DDX_CHECK_FLAG(IDC_COPY_SOUND_ENVIRONMENT_PALETTE, m_flags, _copy_sound_environment_palette_bit)
		DDX_CHECK_FLAG(IDC_COPY_WEATHER_PALETTE, m_flags, _copy_weather_palette_bit)
	END_DDX_MAP()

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
		m_flags = 0;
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
	word m_flags;
};

/* ---------- prototypes */

static long get_droppable_object_type(field_information_extractor *extractor);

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
	/* Nothing uses these handles, but the machine code shows that there were as many more variables here. */
	HWND hierarchy_window = m_hierarchy_frame.CreateEx(m_hWndClient);
	HWND property_window = m_property_frame.CreateEx(m_hWndClient);
	HWND options_window = m_options_frame.CreateEx(m_hWndClient);
	HWND output_window = m_output_frame.CreateEx(m_hWndClient);
	if (!editor_globals.no_render)
	{
		HWND child_window = m_child_frame.CreateEx(m_hWndClient, NULL, NULL,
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
	if (!editor_globals.no_render)
	{
		PostMessage(WM_IDE_FRAME_CREATED);
	}

	return 0;
}

LRESULT CMainFrame::OnClose(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	main_exit_game();
	if (editor_globals.no_render)
	{
		::PostQuitMessage(0);
	}

	return 0;
}

LRESULT CMainFrame::OnDestroy(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	bHandled = FALSE;
	m_output_frame.DestroyWindow();
	m_options_frame.DestroyWindow();
	m_hierarchy_frame.DestroyWindow();
	m_property_frame.DestroyWindow();

	return 0;
}

LRESULT CMainFrame::OnInitMenu(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	bool can_edit = !tag_file_read_only(tag_get_group_tag(global_scenario_index), tag_get_name(global_scenario_index));

	if (!editor_globals.no_render)
	{
		UISetCheck(ID_VIEW_GAME, m_child_frame.IsWindowVisible());
	}
	UISetCheck(ID_VIEW_PROPERTY, m_property_frame.IsWindowVisible());
	UISetCheck(ID_VIEW_HIERARCHY, m_hierarchy_frame.IsWindowVisible());
	UISetCheck(ID_VIEW_OPTIONS, m_options_frame.IsWindowVisible());
	UIEnable(ID_SCENARIO_SPLIT_RESOURCES, can_edit && !scenario_has_split_scenario_resources(global_scenario_index));
	UISetCheck(ID_EDIT_EXPERT_MODE, editor_globals.expert_mode);
	UIEnable(ID_SCENARIO_SPLIT_SCRIPTS, can_edit && !scenario_has_split_hs_source(global_scenario_index));
	UIEnable(ID_SCENARIO_ADD_SCRIPT, can_edit && scenario_has_split_hs_source(global_scenario_index));
	UIEnable(ID_SCENARIO_SPLIT_AI, can_edit && !scenario_has_split_ai_resources(global_scenario_index));
	UIEnable(ID_SCENARIO_SET_ACTIVE_AI, scenario_has_split_ai_resources(global_scenario_index));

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

LRESULT CMainFrame::OnFileSave(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	if (editor_save() || editor_save_as())
	{
		real_argb_color color = { 1.0f, 1.0f, 1.0f, 1.0f };

		terminal_printf(&color, "%s.%s saved", tag_get_name(editor_get_current_tag_index()),
			tag_group_get(tag_get_group_tag(editor_get_current_tag_index()))->name);
	}

	return 0;
}

LRESULT CMainFrame::OnFileSaveAs(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	if (editor_save_as_scenario())
	{
		terminal_printf(global_real_argb_white, "mission saved");
	}

	return 0;
}

LRESULT CMainFrame::OnFileXSync(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	if (xbox_initialize_connection(NULL))
	{
		tag_files_xbox_synchronize_xbox_with_pc(0);
	}
	else
	{
		char name[512];

		xbox_get_target_system_name(name, sizeof(name));

		CString message;

		message.Format("could not connect to '%s' to xsync", name);
		::MessageBox(window_globals.hWnd, message, "xsync error", MB_ICONERROR);
	}

	return 0;
}

LRESULT CMainFrame::OnFileExportNames(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	CString file_name("hsc_scenario.syninc");
	FILE *file = fopen(file_name, "w+");

	if (file)
	{
		char const *names[MAXIMUM_HS_TOKENS];
		char const *keyword_groups[NUMBER_OF_HS_KEYWORD_GROUPS] =
		{
			"keyword", "keyword", "keyword", "keyword", "keyword", "keyword",
			"user1", "user1", "user1", "user1", "user1", "user1",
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
		void *ui_state;

		global_editor_facade->save_ui_state(&ui_state);
		progress_new("compiling scripts");
		if (scenario_has_split_ai_resources(global_scenario_index) && split_ai)
		{
			progress_update_with_description(0, 2, "merging ai resources");
			scenario_merge_ai_resources(global_scenario_index, false);
		}
		if (validate_names() && scenario_rebuild_hs_source(global_scenario_index))
		{
			progress_update_with_description(1, 2, "compiling");
			hs_hack();
			editor_set_modified(global_scenario_index, true);
		}
		if (scenario_has_split_ai_resources(global_scenario_index) && split_ai)
		{
			progress_update_with_description(2, 2, "reloading ai resource");
			scenario_merge_ai_resources(global_scenario_index, true);
			terminal_suppress_output(true);
			hs_hack();
			terminal_suppress_output(false);
			ai_reset();
		}
		global_editor_facade->restore_ui_state(&ui_state);
		global_editor_facade->reset_views(true);
		progress_done();
	}

	return 0;
}

LRESULT CMainFrame::OnFileSplitResources(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	if (editor_save_scenario() || editor_save_as_scenario())
	{
		bool succeeded = editor_save_scenario_resources(global_scenario_index, true, true) && editor_save_scenario();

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
	if (!editor_check_should_save())
	{
		PostMessage(WM_CLOSE);
	}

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

				xsync_get_directory(root_directory);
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
	global_editor_facade->synchronize_xbox_state();

	return 0;
}

LRESULT CMainFrame::OnScenarioAddScript(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	if (!tag_file_read_only(tag_get_group_tag(global_scenario_index), tag_get_name(global_scenario_index))
		&& scenario_has_split_hs_source(global_scenario_index))
	{
		CFileDialog dialog(TRUE, "hsc", NULL, OFN_HIDEREADONLY | OFN_NOCHANGEDIR, "hsc files\0*.hsc", window_globals.hWnd);
		char directory[256];

		sprintf(directory, "data\\%s", tag_get_name(global_scenario_index));
		sprintf(strrchr(directory, '\\') + 1, "scripts");
		dialog.m_ofn.lpstrInitialDir = directory;
		if (dialog.DoModal() == IDOK)
		{
			char current_directory[MAX_PATH + 1];
			char path[MAX_PATH + 1];
			char relative_path[MAX_PATH + 1];

			::GetCurrentDirectory(MAX_PATH, current_directory);
			::PathRelativePathTo(relative_path, current_directory, FILE_ATTRIBUTE_DIRECTORY, dialog.m_ofn.lpstrFile, 0);
			::PathCanonicalize(path, relative_path);
			_strlwr(path);
			if (scenario_add_hs_source(global_scenario_index, path))
			{
				console_printf("added '%s' successfully.", tag_name_strip_path(relative_path));
				global_editor_facade->update_undo_resource_state();
				editor_set_modified(NONE, true);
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
			ai_reset();
			global_editor_facade->reset_views(true);
		}
	}

	return 0;
}

LRESULT CMainFrame::OnScenarioGeneratePathfindingData(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	if (pathfinding_data_generate_all())
	{
		console_printf("new pathfinding data generated for scenario");
		editor_set_modified(global_scenario_index, true);
	}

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

	if (extractor && extractor->get_tag_block())
	{
		for (object_type = 0; object_type < NUMBER_OF_OBJECT_TYPES; object_type++)
		{
			if (object_type_definition_get(object_type)->placement_tag_block_offset != NONE)
			{
				if (extractor->get_tag_block()->matches_real_block(scenario_get_object_type_scenario_datums(global_scenario_get(), object_type, NULL)))
				{
					break;
				}
			}
		}
		if (object_type == NUMBER_OF_OBJECT_TYPES)
		{
			object_type = NONE;
		}
	}

	return object_type;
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

		DropObjectDialog dropDlg(scenario_get_object_type_scenario_palette(global_scenario_get(), object_type));

		if (dropDlg.DoModal() == IDOK)
		{
			field_information_extractor *extractor = global_editor_facade->get_field_extractor();
			tag_block_wrapper<structure_marker> markers(&global_structure_bsp_get()->markers);

			for (short marker_index = 0; marker_index < markers.size(); marker_index++)
			{
				structure_marker *marker = &markers[marker_index];
				long intersected_objects[MAXIMUM_OBJECTS_AT_MARKER];
				location location;

				scenario_location_from_point(&location, &marker->position);

				long object_count = objects_in_sphere(0, 0, &location, &marker->position, 0.01f, intersected_objects, MAXIMUM_OBJECTS_AT_MARKER);
				bool empty = true;

				for (long index = 0; index < object_count && empty; index++)
				{
					real_point3d object_pos;

					object_get_origin(intersected_objects[index], &object_pos);
					empty = !point_in_sphere(&object_pos, &marker->position, 0.01f);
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
						datum->object.manual_bsp_flags = FLAG(global_structure_bsp_index_get());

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
	bool switch_bsp = true;

	if (editor_is_tag_modified(editor_get_structure_bsp_index()))
	{
		int result = MessageBox("Would you like to save the current BSP before switching to another one?", "Save?", MB_YESNOCANCEL | MB_ICONINFORMATION);

		if (result == IDYES)
		{
			if (editor_save_tag(editor_get_structure_bsp_index()))
			{
				switch_bsp = true;
			}
			else
			{
				MessageBox("The file could not be saved. This probably means it was read-only on startup. Save to a different filename", "Oops", MB_OK);
				switch_bsp = false;
			}
		}
		else
		{
			switch_bsp = result != IDCANCEL;
		}
	}
	if (switch_bsp)
	{
		short structure_bsp_index = NONE;
		word flags = 0;

		{
			BSPDialog bspDialog;

			if (bspDialog.DoModal() == IDOK)
			{
				structure_bsp_index = bspDialog.m_structure_bsp_index;
				flags = bspDialog.m_flags;
			}
		}
		if (structure_bsp_index != NONE && structure_bsp_index != global_structure_bsp_index)
		{
			editor_set_modified(editor_get_structure_bsp_index(), false);

			long palette_offsets[NUMBER_OF_COPIED_PALETTES] =
			{
				offsetof(structure_bsp, fog_palette),
				offsetof(structure_bsp, background_sound_palette),
				offsetof(structure_bsp, sound_environment_palette),
				offsetof(structure_bsp, weather_palette)
			};

			if (flags)
			{
				structure_bsp *bsp = global_structure_bsp_get();
				tag_block palettes[NUMBER_OF_COPIED_PALETTES];
				short palette_index;

				for (palette_index = 0; palette_index < NUMBER_OF_COPIED_PALETTES; palette_index++)
				{
					if (TEST_FLAG(flags, palette_index))
					{
						tag_block *source = (tag_block *)((byte *)bsp + palette_offsets[palette_index]);
						tag_block *destination = &palettes[palette_index];

						*destination = *source;
						destination->address = NULL;
						destination->count = 0;
						tag_block_resize(destination, source->count);
						for (int index = 0; index < source->count; index++)
						{
							duplicate_recursive_tag_block(source, index, destination, index);
						}
					}
				}
				scenario_switch_structure_bsp(structure_bsp_index);
				structure_bsp *new_bsp = global_structure_bsp_get();

				for (palette_index = 0; palette_index < NUMBER_OF_COPIED_PALETTES; palette_index++)
				{
					if (TEST_FLAG(flags, palette_index))
					{
						tag_block *destination = (tag_block *)((byte *)new_bsp + palette_offsets[palette_index]);
						tag_block *source = &palettes[palette_index];

						source->definition = destination->definition;
						tag_block_resize(destination, source->count);
						for (int index = 0; index < destination->count; index++)
						{
							duplicate_recursive_tag_block(source, index, destination, index);
						}
						if (source->address)
						{
							match_free("ide_frame.cpp", 1227, source->address);
						}
					}
				}
				editor_set_modified(editor_get_structure_bsp_index(), true);
			}
			else
			{
				scenario_switch_structure_bsp(structure_bsp_index);
			}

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
			if (scenario_leaf_index_from_point(&editor_render_camera.position) == NONE)
			{
				tag_block *portals = &global_structure_bsp_get()->cluster_portals;

				if (portals->count)
				{
					editor_camera_move_to_point(&TAG_BLOCK_GET_ELEMENT(portals, 0, cluster_portal)->centroid);
				}
				else
				{
					console_printf("Could not teleport camera into the new BSP");
				}
			}
			global_editor_facade->reset_views(true);
		}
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

void editor_set_option_dialog(int dialog_id, CMessageMap *message_map)
{
	main_frame->m_options_frame.m_view.SetDialog(dialog_id, message_map);
}
