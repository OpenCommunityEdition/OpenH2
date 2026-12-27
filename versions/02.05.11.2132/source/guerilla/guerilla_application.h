#ifndef __GUERILLA_APPLICATION_H__
#define __GUERILLA_APPLICATION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "guerilla/resource.h"
#include "tag_files/tag_groups.h"

/* ---------- types */

class idle_handler;
class guerilla_frame;

class guerilla_application : public CWinApp
{
public:
	guerilla_application();

	virtual CDocument* OpenDocumentFile(LPCTSTR lpszFileName);
	virtual BOOL OnIdle(LONG count);

	static void display_error(char* error_message);

	CDocTemplate* FindDocTemplate(CString const& file_type_id);
	bool LoggedOnToSourceControl();
	void save_current_workspace();
	void add_idle_handler(idle_handler* handler);
	void remove_idle_handler(idle_handler* handler);
	bool should_save_silently();
	void refresh_tag(char const* path);

	afx_msg void OnFileRefresh();
	afx_msg void OnFileExportAll();
	afx_msg void OnFileFixDependencies();
	afx_msg void OnFileRebootXbox();
	afx_msg void OnFileRebootXboxToGame();
	afx_msg void OnEditPlacetag();

	CMultiDocTemplate* multi_tag_template;
	CMultiDocTemplate* tag_template;
	CMultiDocTemplate* bitmap_template;
	CMultiDocTemplate* hud_interface_template;
	CImageList m_tag_image_list;
	CImageList m_source_control_image_list;
	CImageList m_unknown_image_list;

protected:
	virtual BOOL InitInstance();
	virtual int ExitInstance();

	afx_msg void OnFileOpen();
	afx_msg void OnFileImport();
	afx_msg void OnFileXSync();
	afx_msg void OnFileXSyncOpenFiles();
	afx_msg void OnAbout();
	afx_msg void OnSourceControlCheckout();
	afx_msg void OnSourceControlCheckin();
	afx_msg void OnSourceControlUndocheckout();
	afx_msg void OnSourceControlGetLatest();
	afx_msg void OnUpdateSourceControlCheckin(CCmdUI* command_ui);
	afx_msg void OnUpdateSourceControlCheckout(CCmdUI* command_ui);
	afx_msg void OnUpdateSourceControlGetLatest(CCmdUI* command_ui);
	afx_msg void OnUpdateSourceControlUndoCheckout(CCmdUI* command_ui);
	afx_msg void OnConnectToXbox();
	afx_msg void OnEditExpertMode();
	afx_msg void OnUpdateEditExpertMode(CCmdUI* command_ui);
	afx_msg void OnUpdateEditImportTag(CCmdUI* command_ui);
	afx_msg void OnFileLoadWorkspace();
	afx_msg void OnFileSaveWorkspace();
	afx_msg void OnFileRunTool();
	afx_msg void OnFileNew();

	DECLARE_MESSAGE_MAP()

private:
	static UINT logon_to_source_control(void* parameter);

	void InitSourceControl();
	void load_workspace(CString path);
	void save_workspace(CString path);

	HANDLE m_source_control_logged_on_event;
	bool m_save_silently;
};

/* ---------- globals */

extern guerilla_application guerilla;

/* ---------- prototypes/GUERILLA_APPLICATION.CPP */

void print_vss_error(char* error_message);
char const* path_get_default_directory();
CString get_root_directory();
int path_to_name_and_group(char const* path, CString& name, tag_group const** group);
CString path_from_name_and_group(char const* name, tag_group const* group);
void path_set_relative_path(char const* path);
bool tag_get_new_name(unsigned long group_tag, char const* name, CString& new_name, CString& new_path);
void find_and_open_referrent_tags(unsigned long group_tag, char const* name);
void copy_text_to_clipboard(CString text);
CString get_text_from_clipboard();
CString extract_file_name(IDataObject* data_object, long index);
CString extract_text_from_data_object(IDataObject* data_object);
bool check_xbox_connection();

#endif // __GUERILLA_APPLICATION_H__
