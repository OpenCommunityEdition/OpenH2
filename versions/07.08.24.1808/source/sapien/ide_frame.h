#ifndef __IDE_FRAME_H__
#define __IDE_FRAME_H__
#pragma once

/* ---------- headers */

#include "sapien/bit_vector.h"
#include "sapien/child_frame.h"
#include "sapien/editor_folder_menu.h"
#include "sapien/hierarchy_frame.h"
#include "sapien/options_frame.h"
#include "sapien/output_frame.h"
#include "sapien/preferences.h"
#include "sapien/property_frame.h"
#include "sapien/resource.h"
#include "sapien/validation.h"
#include "shell/shell.h"

#include <boost/scoped_ptr.hpp>

/* ---------- constants */

#define MAIN_FRAME_H "e:\\h2v\\main\\source\\h2sapien\\mainfrm.h"

/* ---------- types */

/* The window of the program, with the windows of the views in it. */
class CMainFrame : public CMDIFrameWindowImpl<CMainFrame>, public CUpdateUI<CMainFrame>, public CMessageFilter, public CIdleHandler, public CIDEWindowConfig
{
public:
	DECLARE_FRAME_WND_CLASS(NULL, IDR_MAINFRAME)

	CMainFrame() :
		CIDEWindowConfig(L"main_window_frame"),
		m_xbox_resync_running(false)
	{
	}

	~CMainFrame()
	{
		if (m_hWnd)
		{
			DestroyWindow();
		}
		m_hWnd = NULL;
	}

	virtual BOOL PreTranslateMessage(MSG *pMsg)
	{
		if (CMDIFrameWindowImpl<CMainFrame>::PreTranslateMessage(pMsg))
		{
			return TRUE;
		}

		HWND child = MDIGetActive();

		if (child != NULL)
		{
			return ::SendMessage(child, WM_FORWARDMSG, 0, (LPARAM)pMsg);
		}

		return FALSE;
	}

	virtual BOOL OnIdle()
	{
		UIUpdateToolBar();

		return FALSE;
	}

	BEGIN_UPDATE_UI_MAP(CMainFrame)
		UPDATE_ELEMENT(ID_VIEW_TOOLBAR, UPDUI_MENUPOPUP)
		UPDATE_ELEMENT(ID_VIEW_STATUS_BAR, UPDUI_MENUPOPUP)
		UPDATE_ELEMENT(ID_VIEW_GAME, UPDUI_MENUPOPUP)
		UPDATE_ELEMENT(ID_VIEW_PROPERTY, UPDUI_MENUPOPUP)
		UPDATE_ELEMENT(ID_VIEW_HIERARCHY, UPDUI_MENUPOPUP)
		UPDATE_ELEMENT(ID_VIEW_OPTIONS, UPDUI_MENUPOPUP)
		UPDATE_ELEMENT(ID_EDIT_EXPERT_MODE, UPDUI_MENUPOPUP)
		UPDATE_ELEMENT(ID_VIEW_HEXADECIMAL_MODE, UPDUI_MENUPOPUP)
		UPDATE_ELEMENT(ID_EDIT_UNDO, UPDUI_MENUPOPUP)
		UPDATE_ELEMENT(ID_EDIT_REDO, UPDUI_MENUPOPUP)
		UPDATE_ELEMENT(ID_SCENARIO_ADD_SCRIPT, UPDUI_MENUPOPUP)
		UPDATE_ELEMENT(ID_SCENARIO_SPLIT_AI, UPDUI_MENUPOPUP)
		UPDATE_ELEMENT(ID_SCENARIO_SET_ACTIVE_AI, UPDUI_MENUPOPUP)
	END_UPDATE_UI_MAP()

	BEGIN_MSG_MAP(CMainFrame)
		if (uMsg == WM_ACTIVATEAPP)
		{
			shell_application_pause(wParam == FALSE);
			break;
		}
		MESSAGE_HANDLER(WM_CREATE, OnCreate)
		MESSAGE_HANDLER(WM_CLOSE, OnClose)
		MESSAGE_HANDLER(WM_DESTROY, OnDestroy)
		MESSAGE_HANDLER(WM_INITMENU, OnInitMenu)
		COMMAND_ID_HANDLER(ID_FILE_OPEN, OnFileOpen)
		COMMAND_ID_HANDLER(ID_FILE_SAVE, OnFileSave)
		COMMAND_ID_HANDLER(ID_FILE_SAVE_AS, OnFileSaveAs)
		COMMAND_ID_HANDLER(ID_FILE_REVERT, OnFileRevert)
		COMMAND_ID_HANDLER(ID_FILE_EXPORT_NAMES, OnFileExportNames)
		COMMAND_ID_HANDLER(ID_FILE_COMPILE, OnFileCompile)
		COMMAND_ID_HANDLER(ID_SCENARIO_ADD_SCRIPT, OnScenarioAddScript)
		COMMAND_ID_HANDLER(ID_SCENARIO_SPLIT_AI, OnScenarioSplitAi)
		COMMAND_ID_HANDLER(ID_SCENARIO_SET_ACTIVE_AI, OnScenarioSetActiveAi)
		COMMAND_ID_HANDLER(ID_SCENARIO_GENERATE_PATHFINDING_DATA, OnScenarioGeneratePathfindingData)
		COMMAND_ID_HANDLER(ID_APP_EXIT, OnFileExit)
		COMMAND_ID_HANDLER(ID_VIEW_TOOLBAR, OnViewToolBar)
		COMMAND_ID_HANDLER(ID_VIEW_STATUS_BAR, OnViewStatusBar)
		COMMAND_ID_HANDLER(ID_VIEW_GAME, OnViewGame)
		COMMAND_ID_HANDLER(ID_VIEW_PROPERTY, OnViewProperty)
		COMMAND_ID_HANDLER(ID_VIEW_HIERARCHY, OnViewHierarchy)
		COMMAND_ID_HANDLER(ID_VIEW_OPTIONS, OnViewOptions)
		COMMAND_ID_HANDLER(ID_APP_ABOUT, OnAppAbout)
		COMMAND_ID_HANDLER(ID_WINDOW_CASCADE, OnWindowCascade)
		COMMAND_ID_HANDLER(ID_WINDOW_TILE_HORZ, OnWindowTile)
		COMMAND_ID_HANDLER(ID_WINDOW_ARRANGE, OnWindowArrangeIcons)
		COMMAND_ID_HANDLER(ID_HIERARCHY_DELETE, m_hierarchy_frame.m_view.OnDelete)
		COMMAND_ID_HANDLER(ID_CALCULATE_BAGGAGE, OnCalculateBaggage)
		COMMAND_ID_HANDLER(ID_EDIT_DROP_OBJECTS, OnDropObjects)
		COMMAND_ID_HANDLER(ID_EDIT_SWITCH_BSP, OnSwitchBsp)
		COMMAND_ID_HANDLER(ID_EDIT_UNDO, OnEditUndo)
		COMMAND_ID_HANDLER(ID_EDIT_REDO, OnEditRedo)
		COMMAND_ID_HANDLER(ID_EDIT_EXPERT_MODE, OnEditExpertMode)
		COMMAND_ID_HANDLER(ID_VIEW_HEXADECIMAL_MODE, OnViewHexadecimalMode)
		COMMAND_ID_HANDLER(ID_WINDOW_RESET_LAYOUT, OnWindowResetLayout)
		COMMAND_ID_HANDLER(ID_NAVIGATE_FORWARD, OnNavigate)
		COMMAND_ID_HANDLER(ID_NAVIGATE_BACK, OnNavigate)
		COMMAND_ID_HANDLER(ID_FILE_IMPORT_COMMENTS, OnFileImportComments)
		COMMAND_ID_HANDLER(ID_OUTPUT_CLEAR, OnOutputClear)
		COMMAND_ID_HANDLER(ID_EDIT_PREFERENCES, OnEditPreferences)
		COMMAND_ID_HANDLER(ID_HELP_CONTENTS, OnHelpContents)
		CHAIN_MSG_MAP(CUpdateUI<CMainFrame>)
		CHAIN_MSG_MAP(CMDIFrameWindowImpl<CMainFrame>)
		if (uMsg == WM_COMMAND)
		{
			if (m_child_frame.ProcessWindowMessage(hWnd, uMsg, wParam, lParam, lResult))
			{
				return TRUE;
			}
			else if (m_folder_menu.get() != NULL && m_folder_menu->on_command(LOWORD(wParam)))
			{
				return TRUE;
			}
		}
	match_end_msg_map(MAIN_FRAME_H, 136)

	LRESULT OnCreate(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);
	LRESULT OnClose(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);
	LRESULT OnDestroy(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);
	LRESULT OnInitMenu(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);

	LRESULT OnFileOpen(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnFileSave(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnFileSaveAs(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnFileXSync(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnFileExportNames(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnFileCompile(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnFileSplitResources(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnFileSplitScripts(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnFileExit(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);

	LRESULT OnXboxConnect(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnXboxResync(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);

	LRESULT OnScenarioAddScript(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnScenarioSplitAi(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnScenarioSetActiveAi(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnScenarioGeneratePathfindingData(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);

	LRESULT OnViewToolBar(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnViewStatusBar(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnViewGame(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnViewProperty(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnViewHierarchy(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnViewOptions(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);

	LRESULT OnAppAbout(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);

	LRESULT OnWindowCascade(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnWindowTile(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnWindowArrangeIcons(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);

	LRESULT OnCalculateBaggage(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnDropObjects(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnSwitchBsp(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);

	LRESULT OnEditUndo(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnEditRedo(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnEditExpertMode(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);

	LRESULT OnFileRevert(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnViewHexadecimalMode(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnWindowResetLayout(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnNavigate(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnFileImportComments(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnOutputClear(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnEditPreferences(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnHelpContents(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);

	CMDICommandBarCtrl m_CmdBar;
	bit_vector unknown_174;
	CChildFrame m_child_frame;
	CHierarchyMainFrame m_hierarchy_frame;
	CPropertyMainFrame m_property_frame;
	COptionsMainFrame m_options_frame;
	COutputMainFrame m_output_frame;
	CWarningDlg m_warning_dialog;
	CPreferencesDlg m_preferences_dialog;
	boost::scoped_ptr<c_manual_accelerator_handler> m_folder_menu;
	bool m_xbox_resync_running;
};

/* ---------- prototypes */

/* Shows a dialog in the options window, whose messages go to the message map. */
void editor_set_option_dialog(int dialog_id, CMessageMap *message_map);

/* ---------- globals */

extern CMainFrame *main_frame;

#endif // __IDE_FRAME_H__
