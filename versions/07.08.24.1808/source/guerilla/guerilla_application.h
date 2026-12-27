#ifndef __GUERILLA_APPLICATION_H__
#define __GUERILLA_APPLICATION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "guerilla/resource.h"
#include "tag_files/tag_groups.h"

/* ---------- types */

class idle_handler;

/* The program of 2007 has many commands of 2004 no more. Four functions of this file are empty there; which ones they are is known only for OnFileExportAll and find_and_open_referrent_tags. */
class guerilla_application : public CWinApp
{
public:
	guerilla_application();

	virtual CDocument* OpenDocumentFile(LPCTSTR lpszFileName);
	virtual BOOL OnIdle(LONG count);
	virtual int Run();
	virtual BOOL OnDDECommand(LPTSTR command);

	static void display_error(const wchar_t* error_message);

	CDocTemplate* FindDocTemplate(CString const& file_type_id);
	void save_current_workspace();
	void add_idle_handler(idle_handler* handler);
	void remove_idle_handler(idle_handler* handler);
	bool should_save_silently();
	void refresh_tag(char const* path);

	afx_msg void OnFileRefresh();
	afx_msg void OnFileExportAll();

	CMultiDocTemplate* multi_tag_template;
	CMultiDocTemplate* tag_template;
	CMultiDocTemplate* bitmap_template;
	CMultiDocTemplate* hud_interface_template;
	CMultiDocTemplate* remote_command_template;
	CImageList m_tag_image_list;
	CImageList m_source_control_image_list;
	CImageList m_unknown_image_list;
	bool m_loading_workspace;

protected:
	virtual BOOL InitInstance();
	virtual int ExitInstance();

	afx_msg void OnFileOpen();
	afx_msg void OnFileXSync();
	afx_msg void OnAbout();
	afx_msg void OnEditExpertMode();
	afx_msg void OnUpdateEditExpertMode(CCmdUI* command_ui);
	afx_msg void OnUpdateEditImportTag(CCmdUI* command_ui);
	afx_msg void OnFileLoadWorkspace();
	afx_msg void OnFileSaveWorkspace();
	afx_msg void OnFileFixDependencies();
	afx_msg void OnFileNew();
	afx_msg void OnFileRunTool();
	afx_msg void OnHelpContents();

	DECLARE_MESSAGE_MAP()

private:
	void load_workspace(CString path);
	void save_workspace(CString path);

	bool m_save_silently;
	bool m_initialized;
};

/* ---------- globals */

extern guerilla_application guerilla;

/* set by "-d" on the command line with a .bitmap: the bitmap is shown at once, all other windows open minimized. The name is a guess. */
extern bool g_display_bitmap_only;

/* ---------- prototypes/GUERILLA_APPLICATION.CPP */

CString path_get_default_directory(unsigned long group_tag);
CString get_root_directory();
int path_to_name_and_group(wchar_t const* path, CString& name, tag_group const** group);
CString path_from_name_and_group(char const* name, tag_group const* group);
void path_set_relative_path(wchar_t const* path);
bool tag_get_new_name(unsigned long group_tag, char const* name, CString& new_name, CString& new_path);
void find_and_open_referrent_tags(unsigned long group_tag, char const* name);
void copy_text_to_clipboard(CString text);
CString get_text_from_clipboard();
CString extract_file_name(IDataObject* data_object, long index);
CString extract_text_from_data_object(IDataObject* data_object);
BOOL check_xbox_connection(bool choose_xbox = false);

#endif // __GUERILLA_APPLICATION_H__
