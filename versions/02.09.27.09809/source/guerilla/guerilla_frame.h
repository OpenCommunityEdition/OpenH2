#ifndef __GUERILLA_FRAME_H__
#define __GUERILLA_FRAME_H__
#pragma once

/* ---------- headers */

#include "guerilla/CoolDialogBar.h"
#include "guerilla/explorer_tree_bar.h"

/* ---------- types */

class structured_resource_node;

class guerilla_frame : public CMDIFrameWnd
{
	friend class guerilla_application;

	DECLARE_DYNAMIC(guerilla_frame)

public:
	guerilla_frame();
	virtual ~guerilla_frame();

	virtual BOOL Create(LPCTSTR class_name, LPCTSTR window_name, DWORD style, RECT const& rectangle, CWnd* parent, UINT id, CCreateContext* context = NULL);

	BOOL update_idle();
	void refresh_entire_tree();

protected:
	virtual BOOL PreCreateWindow(CREATESTRUCT& create_structure);

	void refresh_file_status(char const* path);
	void save_preferences(structured_resource_node& node);
	void load_preferences(structured_resource_node const& node);

	afx_msg void OnClose();
	afx_msg void OnFileExportAll();
	afx_msg int OnCreate(LPCREATESTRUCT create_structure);
	afx_msg void OnFocusExplorer();
	afx_msg void OnViewExplorerBar();
	afx_msg void OnUpdateViewExplorerBar(CCmdUI* command_ui);

	DECLARE_MESSAGE_MAP()

	CCoolDialogBar m_explorer_dialog_bar;
	CCoolDialogBar m_second_dialog_bar; // constructed, but never created
	explorer_tree_bar m_explorer;
};

#endif // __GUERILLA_FRAME_H__
