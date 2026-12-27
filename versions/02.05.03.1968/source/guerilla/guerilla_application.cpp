/* ---------- headers */

#include "stdafx.h"

#include <deque>
#include <functional>
#include <algorithm>
#include <malloc.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <xboxdbg.h>
#include <boost/bind.hpp>

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/progress.h"
#include "game/game.h"
#include "guerilla/about_dialog.h"
#include "guerilla/bitmap_view.h"
#include "guerilla/bitmap_view_doc.h"
#include "guerilla/edit_grid_tag_interface_factory.h"
#include "guerilla/error_dialog.h"
#include "guerilla/field_dialog.h"
#include "guerilla/guerilla_application.h"
#include "guerilla/guerilla_frame.h"
#include "guerilla/hud_interface_view.h"
#include "guerilla/hud_interface_view_doc.h"
#include "guerilla/idle_handler.h"
#include "guerilla/multi_tag_document.h"
#include "guerilla/multi_tag_frame.h"
#include "guerilla/multi_tag_interface.h"
#include "guerilla/new_dialog.h"
#include "guerilla/ProgressWnd.h"
#include "guerilla/structured_resource.h"
#include "guerilla/tag_database.h"
#include "guerilla/tag_document.h"
#include "guerilla/tag_frame.h"
#include "guerilla/tag_import_history.h"
#include "guerilla/tag_reference_fixup_dialog.h"
#include "guerilla/tag_select_dialog.h"
#include "guerilla/tag_view.h"
#include "guerilla/tags_source_safe.h"
#include "guerilla/tool_command_history.h"
#include "guerilla/tool_interface_dialog.h"
#include "guerilla/xbox_connect_dialog.h"
#include "memory/array.h"
#include "networking/tools/remote_command.h"
#include "shell/shell.h"
#include "source_safe/cVSS.h"
#include "tag_files/files.h"
#include "tag_files/tag_file_index.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_files_xbox.h"
#include "tag_files/tag_group_template_list.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tool_files_windows.h"
#include "tool/tag_block_format_element.h"
#include "tool/tags_interface.h"

/* ---------- constants */

#define THIS_FILE "guerilla_application.cpp"

/* ---------- structures */

struct s_guerilla_open_tag_index_context
{
	unsigned long index;
	array_template<long> tags;
};

class c_guerilla_source_safe_tags_interface : public c_tag_source_safe_tags_interface
{
public:
	virtual void tag_reload(unsigned long group_tag, const char* name)
	{
		long tag_index = tag_loaded_exact(group_tag, name);

		if (tag_index != NONE)
		{
			tags_interface::tag_reload(tag_index);
		}
	}

	virtual void tag_save(unsigned long group_tag, const char* name)
	{
		long tag_index = tag_loaded_exact(group_tag, name);

		if (tag_index != NONE)
		{
			tags_interface::tag_save(tag_index);
		}
	}
};

/* ---------- prototypes */

static LONG WINAPI unhandled_exception_filter(EXCEPTION_POINTERS* exception_pointers);
static void guerilla_progress_new(char const* description, void* user_data);
static void guerilla_progress_update(char const* description, char const* optional_description, long percent, void* user_data);
static void guerilla_progress_done(char const* description, void* user_data);
static bool guerilla_open_tag_file_index_next(void* user_data, file_reference* file, file_last_modification_date* date);
static void update_vss_item(tag_document* document);

/* ---------- globals */

static CProgressWnd* g_progress_window;
static progress_callbacks g_progress_callbacks =
{
	guerilla_progress_new,
	guerilla_progress_update,
	guerilla_progress_done,
	&g_progress_window
};

static c_tag_source_safe_tags_interface* g_previous_source_safe_tags_interface;

static CString g_default_directory;
static CString g_root_directory;

static std::deque<idle_handler*> g_idle_handlers;
static std::deque<idle_handler*> g_active_idle_handlers;

static tag_database g_tag_database;

static c_guerilla_source_safe_tags_interface g_source_safe_tags_interface;

guerilla_application guerilla;

static long g_new_tag_number = 1;

/* ---------- message map */

BEGIN_MESSAGE_MAP(guerilla_application, CWinApp)
	ON_COMMAND(ID_FILE_OPEN, OnFileOpen)
	ON_COMMAND(ID_FILE_IMPORT, OnFileImport)
	ON_COMMAND(ID_FILE_XSYNC, OnFileXSync)
	ON_COMMAND(ID_FILE_XSYNC_OPEN_FILES, OnFileXSyncOpenFiles)
	ON_COMMAND(ID_APP_ABOUT, OnAbout)
	ON_COMMAND(ID_SOURCECONTROL_CHECKOUT, OnSourceControlCheckout)
	ON_COMMAND(ID_SOURCECONTROL_CHECKIN, OnSourceControlCheckin)
	ON_COMMAND(ID_SOURCECONTROL_UNDOCHECKOUT, OnSourceControlUndocheckout)
	ON_COMMAND(ID_SOURCECONTROL_GETLATEST, OnSourceControlGetLatest)
	ON_UPDATE_COMMAND_UI(ID_SOURCECONTROL_CHECKIN, OnUpdateSourceControlCheckin)
	ON_UPDATE_COMMAND_UI(ID_SOURCECONTROL_CHECKOUT, OnUpdateSourceControlCheckout)
	ON_UPDATE_COMMAND_UI(ID_SOURCECONTROL_GETLATEST, OnUpdateSourceControlGetLatest)
	ON_UPDATE_COMMAND_UI(ID_SOURCECONTROL_UNDOCHECKOUT, OnUpdateSourceControlUndoCheckout)
	ON_COMMAND(ID_FILE_CONNECT_TO_XBOX, OnConnectToXbox)
	ON_COMMAND(ID_EDIT_EXPERT_MODE, OnEditExpertMode)
	ON_UPDATE_COMMAND_UI(ID_EDIT_EXPERT_MODE, OnUpdateEditExpertMode)
	ON_UPDATE_COMMAND_UI(ID_EDIT_IMPORT_TAG, OnUpdateEditImportTag)
	ON_COMMAND(ID_FILE_LOAD_WORKSPACE, OnFileLoadWorkspace)
	ON_COMMAND(ID_FILE_SAVE_WORKSPACE, OnFileSaveWorkspace)
	ON_COMMAND(ID_FILE_REFRESH, OnFileRefresh)
	ON_COMMAND(ID_FILE_EXPORT_ALL, OnFileExportAll)
	ON_COMMAND(ID_FILE_RUN_TOOL, OnFileRunTool)
	ON_COMMAND(ID_FILE_NEW, OnFileNew)
	ON_COMMAND(ID_FILE_FIX_DEPENDENCIES, OnFileFixDependencies)
	ON_COMMAND(ID_FILE_REBOOT_XBOX, OnFileRebootXbox)
	ON_COMMAND(ID_FILE_REBOOT_XBOX_TO_GAME, OnFileRebootXboxToGame)
	ON_COMMAND(ID_EDIT_PLACE_TAG, OnEditPlacetag)
END_MESSAGE_MAP()

/* ---------- code */

guerilla_application::guerilla_application()
{
	g_default_directory = "tags";
	tag_template = NULL;
	m_save_silently = false;
}

BOOL guerilla_application::InitInstance()
{
	AfxEnableControlContainer();
	SetRegistryKey("bungie\\guerilla");
	LoadStdProfileSettings();
	OleInitialize(NULL);

	m_tag_image_list.Create(IDB_TAG_IMAGES, 16, 0, RGB(0, 128, 128));
	m_source_control_image_list.Create(IDB_SOURCE_CONTROL_IMAGES, 16, 0, RGB(0, 128, 128));
	m_unknown_image_list.Create(IDB_UNKNOWN_IMAGES, 16, 0, RGB(0, 128, 128));

	if (shell_initialize())
	{
		SetUnhandledExceptionFilter(unhandled_exception_filter);
		game_initialize();

		CCommandLineInfo command_line_info;

		ParseCommandLine(command_line_info);
		command_line_info.m_nShellCommand = CCommandLineInfo::FileNothing;

		GetCurrentDirectory(MAX_PATH, g_root_directory.GetBuffer(MAX_PATH + 1));
		g_root_directory.ReleaseBuffer();

		if (ProcessShellCommand(command_line_info))
		{
			multi_tag_template = new CMultiDocTemplate(IDR_MULTI_TAG, RUNTIME_CLASS(multi_tag_document), RUNTIME_CLASS(multi_tag_frame), RUNTIME_CLASS(CIHATEMFCGridView));
			tag_template = new CMultiDocTemplate(IDR_FIELD_DIALOG, RUNTIME_CLASS(tag_document), RUNTIME_CLASS(tag_frame), RUNTIME_CLASS(tag_view));
			bitmap_template = new CMultiDocTemplate(IDR_BITMAP, RUNTIME_CLASS(bitmap_view_doc), RUNTIME_CLASS(tag_frame), RUNTIME_CLASS(bitmap_view));
			hud_interface_template = new CMultiDocTemplate(IDR_HUD_INTERFACE, RUNTIME_CLASS(hud_interface_view_doc), RUNTIME_CLASS(tag_frame), RUNTIME_CLASS(hud_interface_view));

			if (multi_tag_template)
			{
				AddDocTemplate(tag_template);
				AddDocTemplate(multi_tag_template);

				guerilla_frame* frame = new guerilla_frame;

				if (frame)
				{
					if (frame->LoadFrame(IDR_GUERILLA))
					{
						frame->ShowWindow(SW_SHOWMAXIMIZED);
						frame->UpdateWindow();
						m_pMainWnd = frame;

						InitSourceControl();
						tag_source_safe_set_error_handler(print_vss_error);
						load_workspace(CString("prefs\\guerilla.cfg"));
						progress_set_custom_callbacks(&g_progress_callbacks);
						g_previous_source_safe_tags_interface = tag_source_safe_set_tags_interface(&g_source_safe_tags_interface);

						return TRUE;
					}
					else
					{
						AfxMessageBox("error: couldn't load frame IDR_GUERILLA", MB_ICONSTOP);
					}
				}
				else
				{
					AfxMessageBox("error: couldn't allocate guerilla window", MB_ICONSTOP);
				}
			}
			else
			{
				AfxMessageBox("error: couldn't allocate standard template", MB_ICONSTOP);
			}
		}
		else
		{
			AfxMessageBox("note: processed command line only", MB_ICONINFORMATION);
		}
	}
	else
	{
		AfxMessageBox("error: couldn't initialize tags interface", MB_ICONSTOP);
	}

	return FALSE;
}

int guerilla_application::ExitInstance()
{
	tag_source_safe_set_tags_interface(g_previous_source_safe_tags_interface);

	delete bitmap_template;
	delete hud_interface_template;

	cVSS::Logoff();
	OleUninitialize();
	game_dispose();
	shell_dispose();

	return CWinApp::ExitInstance();
}

BOOL guerilla_application::OnIdle(LONG count)
{
	BOOL done = !CWinApp::OnIdle(count);

	if (done)
	{
		if (count)
		{
			BOOL frame_done = static_cast<guerilla_frame*>(m_pMainWnd)->update_idle();

			tag_source_safe_update();
			g_active_idle_handlers.erase(
				std::remove_if(g_active_idle_handlers.begin(), g_active_idle_handlers.end(), boost::bind<bool>(std::logical_not<bool>(), boost::bind(&idle_handler::update_idle, _1))),
				g_active_idle_handlers.end());

			done = frame_done && g_active_idle_handlers.empty();
		}

		if (done)
		{
			g_active_idle_handlers = g_idle_handlers;
		}
	}

	return !done;
}

void guerilla_application::add_idle_handler(idle_handler* handler)
{
	g_idle_handlers.push_back(handler);
	g_active_idle_handlers.push_back(handler);
}

void guerilla_application::remove_idle_handler(idle_handler* handler)
{
	g_idle_handlers.erase(std::remove(g_idle_handlers.begin(), g_idle_handlers.end(), handler), g_idle_handlers.end());
	g_active_idle_handlers.erase(std::remove(g_active_idle_handlers.begin(), g_active_idle_handlers.end(), handler), g_active_idle_handlers.end());
}

CDocTemplate* guerilla_application::FindDocTemplate(CString const& file_type_id)
{
	POSITION pos = GetFirstDocTemplatePosition();

	while (pos)
	{
		CDocTemplate* document_template = GetNextDocTemplate(pos);
		CString doc_type_id;

		if (document_template->GetDocString(doc_type_id, CDocTemplate::regFileTypeId) && file_type_id == doc_type_id)
		{
			return document_template;
		}
	}

	return NULL;
}

CDocument* guerilla_application::OpenDocumentFile(LPCTSTR lpszFileName)
{
	CDocument* document = NULL;
	tag_group const* group = NULL;
	CString tag_name;

	if (path_to_name_and_group(lpszFileName, tag_name, &group))
	{
		errors_clear();

		long tag_index = tags_interface::tag_open_weak(group->group_tag, tag_name);

		if (tag_index != NONE)
		{
			if (((GetKeyState(VK_MENU) & 0x8000) != 0) != (tag_template_definition_get(group->group_tag) != NULL))
			{
				CString multi_tag_name = tag_path_to_edit_grid_path(lpszFileName);

				multi_tag_name += ".multi_tag";

				multi_tag_document* multi_document = static_cast<multi_tag_document*>(CWinApp::OpenDocumentFile(multi_tag_name));

				if (multi_document)
				{
					multi_document->open_tag(lpszFileName);
				}

				return multi_document;
			}

			document = CWinApp::OpenDocumentFile(lpszFileName);
			tags_interface::tag_close_weak(tag_index);
		}
		else
		{
			display_error(NULL);
		}
	}
	else
	{
		document = CWinApp::OpenDocumentFile(lpszFileName);
	}

	return document;
}

void guerilla_application::OnFileNew()
{
	new_dialog new_box;

	if (new_box.DoModal() == IDOK)
	{
		CString end_title;

		end_title.Format("%d", g_new_tag_number);

		CString title(path_get_default_directory());

		PathAddBackslash(title.GetBuffer(title.GetLength() + 2));
		title.ReleaseBuffer();
		title += CString("tag") + end_title;
		title = title.Right(title.GetLength() - title.Find('\\') - 1);
		title.MakeLower();

		long tag_index = tags_interface::tag_new(new_box.m_group_tag, title);

		if (tag_index != NONE)
		{
			g_new_tag_number++;
			OpenDocumentFile(path_from_name_and_group(title, tag_group_get(new_box.m_group_tag)));
			tags_interface::tag_set_modified(tag_index, true);
			tags_interface::tag_close(tag_index);
		}
		else
		{
			display_error(NULL);
		}
	}
}

void guerilla_application::OnFileOpen()
{
	CString filter;

	filter += "all tags|*.*";

	for (tag_group const* group = tag_group_get_next(NULL); group; group = tag_group_get_next(group))
	{
		filter += '|';
		filter += group->name;
		filter += " tags|*.";
		filter += group->name;
	}

	filter += "||";

	CFileDialog file_box(TRUE, NULL, NULL, OFN_ALLOWMULTISELECT | OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR, filter);
	char filenames[2600] = "";

	file_box.GetOFN().lpstrFile = filenames;
	file_box.GetOFN().nMaxFile = sizeof(filenames);
	file_box.GetOFN().lpstrInitialDir = g_default_directory;

	if (file_box.DoModal() == IDOK)
	{
		POSITION position = file_box.GetStartPosition();

		while (position)
		{
			tag_document::import_hack = FALSE;
			OpenDocumentFile(file_box.GetNextPathName(position));
		}
	}
}

void guerilla_application::OnFileImport()
{
	char filter[] = "text files|*.txt|all files|*.*||";
	CFileDialog dialog(TRUE, NULL, NULL, OFN_ALLOWMULTISELECT | OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR, filter);
	char file_names[MAX_PATH] = "";

	dialog.GetOFN().lpstrFile = file_names;
	dialog.GetOFN().nMaxFile = sizeof(file_names);

	if (dialog.DoModal() == IDOK)
	{
		POSITION position = dialog.GetStartPosition();

		while (position)
		{
			tag_document::import_hack = TRUE;
			OpenDocumentFile(dialog.GetNextPathName(position));
		}
	}

	OnFileRefresh();
}

void guerilla_application::OnFileXSync()
{
	m_save_silently = true;

	if (SaveAllModified())
	{
		tag_files_xbox_synchronize_xbox_with_pc(0);
	}

	m_save_silently = false;
}

static bool guerilla_open_tag_file_index_next(void* user_data, file_reference* file, file_last_modification_date* date)
{
	s_guerilla_open_tag_index_context* context = static_cast<s_guerilla_open_tag_index_context*>(user_data);

	bool found = false;

	while (context->index < context->tags.size())
	{
		file_reference reference;
		long tag_index = context->tags.element(context->index);

		context->index++;

		if (tag_file_get_file_reference(&reference, tag_get_group_tag(tag_index), tag_get_name(tag_index)) && file_exists(&reference))
		{
			file_reference_copy(file, &reference);
			get_current_file_time(date);
			found = true;
			break;
		}
	}

	return found;
}

void guerilla_application::OnFileXSyncOpenFiles()
{
	m_save_silently = true;

	if (SaveAllModified())
	{
		s_guerilla_open_tag_index_context context;
		s_tag_file_index_builder index_builder;

		context.index = 0;

		long tag_count = tags_interface::tag_open_count();

		context.tags.resize_fill(tag_count, 0);
		tags_interface::tag_get_open_tags(context.tags.get_elements(), context.tags.size());

		index_builder.user_data = &context;
		index_builder.next_proc = guerilla_open_tag_file_index_next;
		index_builder.update_existing_files = true;
		tag_files_xbox_synchronize_xbox_with_pc_custom(0, &index_builder);
	}

	m_save_silently = false;
}

bool guerilla_application::should_save_silently()
{
	return m_save_silently;
}

void guerilla_application::OnFileRebootXbox()
{
	DmReboot(DMBOOT_WARM);
}

void guerilla_application::OnFileRebootXboxToGame()
{
	char directory[MAX_PATH];

	xsync_get_directory(directory);
	progress_new("rebooting xbox to prophets (TAG BUILD)");
	DmReboot(DMBOOT_WAIT);
	progress_update_with_description(1, 3, "rebooting xbox");

	CString title_directory = CString("xe:\\") + directory;
	CString title = CString(directory) + "tagdebug.xbe";

	BOOL failed;

	while (failed = (DmSetTitle(title_directory, title, "") != XBDM_NOERR))
	{
		progress_update_with_description(2, 3, "starting prophets");
	}

	DmGo();
	progress_update_with_description(3, 3, "starting game");
	progress_done();
}

void guerilla_application::OnFileRefresh()
{
	POSITION pos = tag_template->GetFirstDocPosition();

	while (pos)
	{
		CDocument* document = tag_template->GetNextDoc(pos);

		if (document->IsKindOf(RUNTIME_CLASS(tag_document)))
		{
			static_cast<tag_document*>(document)->synchronize_block_states(FALSE);
			refresh_tag(document->GetPathName());
		}
	}
}

void guerilla_application::refresh_tag(char const* path)
{
	static_cast<guerilla_frame*>(m_pMainWnd)->refresh_file_status(path);
}

void guerilla_application::OnFileExportAll()
{
	tag_select_dialog select_dialog;

	if (select_dialog.DoModal() == IDOK)
	{
		CFileDialog dialog(FALSE, "txt", NULL, OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_OVERWRITEPROMPT, "Text File (*.txt)|*.*||");

		if (dialog.DoModal() == IDOK)
		{
			multi_tag_interface tags;

			OnFileRefresh();
			tags.export(dialog.GetPathName());
		}
	}
}

void guerilla_application::OnFileRunTool()
{
	tool_interface_dialog dialog(AfxGetMainWnd());

	dialog.DoModal();
}

void guerilla_application::OnFileFixDependencies()
{
	CloseAllDocuments(FALSE);
	g_tag_database.update();

	tag_reference_fixup_dialog dialog(&g_tag_database, AfxGetMainWnd());

	dialog.DoModal();
}

void guerilla_application::OnAbout()
{
	about_dialog about_box;

	about_box.DoModal();
}

void guerilla_application::display_error(char* error_message)
{
	error_dialog dialog(IDD_ERROR);

	if (error_message)
	{
		error(_error_silent, error_message);
	}

	dialog.message = error_get();

	if (strlen_debug(dialog.message))
	{
		dialog.DoModal();
	}

	errors_clear();
}

void guerilla_application::OnConnectToXbox()
{
	{
		bool connected = false;
		c_xbox_connect_dialog dialog;

		while (!connected && dialog.DoModal() == IDOK)
		{
			connected = remote_command_connect(dialog.m_xbox_name);

			if (connected && xbox_initialize_connection(NULL))
			{
				char directory[256];

				xsync_get_directory(directory);
				xbox_set_root_directory(directory);
			}
		}
	}

	OnFileRefresh();
}

bool check_xbox_connection()
{
	bool connected = remote_command_connected();
	c_xbox_connect_dialog dialog;

	while (!connected && dialog.DoModal() == IDOK)
	{
		connected = remote_command_connect(dialog.m_xbox_name);

		if (connected && xbox_initialize_connection(NULL))
		{
			char directory[256];

			xsync_get_directory(directory);
			xbox_set_root_directory(directory);
		}
	}

	return connected;
}

void guerilla_application::OnEditExpertMode()
{
	field_dialog::expert_mode = !field_dialog::expert_mode;
	OnFileRefresh();
}

void guerilla_application::OnUpdateEditExpertMode(CCmdUI* command_ui)
{
	command_ui->SetCheck(field_dialog::expert_mode);
}

void guerilla_application::OnUpdateEditImportTag(CCmdUI* command_ui)
{
	command_ui->Enable(FALSE);
}

void guerilla_application::OnEditPlacetag()
{
	if (!remote_command_connected())
	{
		OnConnectToXbox();
	}

	if (remote_command_connected())
	{
		CFrameWnd* frame = static_cast<guerilla_frame*>(m_pMainWnd)->GetActiveFrame();

		if (frame)
		{
			tag_document* document = dynamic_cast<tag_document*>(frame->GetActiveDocument());

			if (document)
			{
				remote_tag_placement(document->m_tag_information.get_group_tag(), document->m_tag_information.get_name());
			}
		}
	}
}

void print_vss_error(char* error_message)
{
	if (error_message)
	{
		AfxMessageBox(error_message);
	}
}

UINT guerilla_application::logon_to_source_control(void* parameter)
{
	char user_name[256];
	DWORD user_name_size = sizeof(user_name) - 1;

	GetUserName(user_name, &user_name_size);

	if (!cVSS::LoggedOn() && !cVSS::LoadLogin(true))
	{
		char* error_message = cVSS::Login("\\\\gameshare\\share\\bungie\\prophets\\content\\srcsafe.ini", user_name, "");

		if (error_message)
		{
			AfxMessageBox(error_message);
			return 0;
		}
	}

	errors_clear();
	SetEvent(static_cast<HANDLE>(parameter));

	if (AfxGetMainWnd())
	{
		AfxGetMainWnd()->PostMessage(WM_NULL);
	}

	return 0;
}

void guerilla_application::InitSourceControl()
{
	m_source_control_logged_on_event = CreateEvent(NULL, TRUE, FALSE, NULL);

	if (m_source_control_logged_on_event != INVALID_HANDLE_VALUE)
	{
		AfxBeginThread(logon_to_source_control, m_source_control_logged_on_event);
	}
}

bool guerilla_application::LoggedOnToSourceControl()
{
	return m_source_control_logged_on_event != INVALID_HANDLE_VALUE && WaitForSingleObject(m_source_control_logged_on_event, 0) == WAIT_OBJECT_0;
}

static void update_vss_item(tag_document* document)
{
	if (!document->m_source_safe_object.get())
	{
		document->m_source_safe_object = tag_source_safe_object_get(document->m_tag_information.tag_index);
	}

	if (document->m_source_safe_object.get())
	{
		document->m_source_safe_object->sync();
	}
}

void guerilla_application::OnSourceControlCheckout()
{
	if (LoggedOnToSourceControl())
	{
		CFrameWnd* frame = static_cast<guerilla_frame*>(m_pMainWnd)->GetActiveFrame();

		if (frame)
		{
			tag_document* document = dynamic_cast<tag_document*>(frame->GetActiveDocument());

			if (document)
			{
				update_vss_item(document);
				document->m_source_safe_object->check_out();
			}
		}
	}

	OnFileRefresh();
}

void guerilla_application::OnSourceControlCheckin()
{
	if (LoggedOnToSourceControl())
	{
		CFrameWnd* frame = static_cast<guerilla_frame*>(m_pMainWnd)->GetActiveFrame();

		if (frame)
		{
			tag_document* document = dynamic_cast<tag_document*>(frame->GetActiveDocument());

			if (document)
			{
				update_vss_item(document);
				document->m_source_safe_object->check_in();
			}
		}
	}

	OnFileRefresh();
}

void guerilla_application::OnSourceControlUndocheckout()
{
	if (LoggedOnToSourceControl())
	{
		CFrameWnd* frame = static_cast<guerilla_frame*>(m_pMainWnd)->GetActiveFrame();

		if (frame)
		{
			tag_document* document = dynamic_cast<tag_document*>(frame->GetActiveDocument());

			if (document)
			{
				update_vss_item(document);
				document->m_source_safe_object->undo_check_out();
			}
		}
	}

	OnFileRefresh();
}

void guerilla_application::OnSourceControlGetLatest()
{
	if (LoggedOnToSourceControl())
	{
		CFrameWnd* frame = static_cast<guerilla_frame*>(m_pMainWnd)->GetActiveFrame();

		if (frame)
		{
			tag_document* document = dynamic_cast<tag_document*>(frame->GetActiveDocument());

			if (document)
			{
				update_vss_item(document);
				document->m_source_safe_object->get_latest();
			}
		}
	}

	OnFileRefresh();
}

void guerilla_application::OnUpdateSourceControlCheckin(CCmdUI* command_ui)
{
	CFrameWnd* frame;
	tag_document* document;

	command_ui->Enable(LoggedOnToSourceControl() &&
		(frame = static_cast<guerilla_frame*>(m_pMainWnd)->GetActiveFrame()) != NULL &&
		(document = dynamic_cast<tag_document*>(frame->GetActiveDocument())) != NULL &&
		(update_vss_item(document), document->m_source_safe_object->is_checked_out_to_me()));
}

void guerilla_application::OnUpdateSourceControlCheckout(CCmdUI* command_ui)
{
	CFrameWnd* frame;
	tag_document* document;

	command_ui->Enable(LoggedOnToSourceControl() &&
		(frame = static_cast<guerilla_frame*>(m_pMainWnd)->GetActiveFrame()) != NULL &&
		(document = dynamic_cast<tag_document*>(frame->GetActiveDocument())) != NULL &&
		(update_vss_item(document), document->m_source_safe_object->can_check_out()));
}

void guerilla_application::OnUpdateSourceControlGetLatest(CCmdUI* command_ui)
{
	CFrameWnd* frame;
	tag_document* document;

	command_ui->Enable(LoggedOnToSourceControl() &&
		(frame = static_cast<guerilla_frame*>(m_pMainWnd)->GetActiveFrame()) != NULL &&
		(document = dynamic_cast<tag_document*>(frame->GetActiveDocument())) != NULL &&
		(update_vss_item(document), document->m_source_safe_object->is_different()));
}

void guerilla_application::OnUpdateSourceControlUndoCheckout(CCmdUI* command_ui)
{
	CFrameWnd* frame;
	tag_document* document;

	command_ui->Enable(LoggedOnToSourceControl() &&
		(frame = static_cast<guerilla_frame*>(m_pMainWnd)->GetActiveFrame()) != NULL &&
		(document = dynamic_cast<tag_document*>(frame->GetActiveDocument())) != NULL &&
		(update_vss_item(document), document->m_source_safe_object->is_checked_out_to_me()));
}

void guerilla_application::load_workspace(CString path)
{
	try
	{
		structured_resource_document preferences(path);
		structured_resource_node const* node = preferences.load_data();

		if (node)
		{
			static_cast<guerilla_frame*>(m_pMainWnd)->load_preferences(*node);
			import_command_history_load(*node);
			tool_command_history_load(*node);
		}
	}
	catch (...)
	{
		DeleteFile(path);
	}
}

void guerilla_application::save_workspace(CString path)
{
	file_reference prefs_file;

	file_reference_create_from_path(&prefs_file, path, false);

	if (!file_exists(&prefs_file))
	{
		file_create_parent_directories_if_not_present(&prefs_file);
	}

	try
	{
		structured_resource_document preferences(path);
		structured_resource_node& node = preferences.edit_data();

		static_cast<guerilla_frame*>(m_pMainWnd)->save_preferences(node);
		import_command_history_save(node);
		tool_command_history_save(node);
		preferences.save_data();
	}
	catch (...)
	{
	}
}

void guerilla_application::save_current_workspace()
{
	save_workspace(CString("prefs\\guerilla.cfg"));
}

void guerilla_application::OnFileLoadWorkspace()
{
	CFileDialog file_box(TRUE, NULL, NULL, OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR, "workspace|*.cfg||");

	file_box.GetOFN().lpstrInitialDir = ".";
	file_box.GetOFN().lpstrFile = static_cast<char*>(_alloca(256));
	file_box.GetOFN().lpstrFile[0] = '\0';
	file_box.GetOFN().nMaxFile = 255;
	file_box.GetOFN().lpstrDefExt = "cfg";

	if (file_box.DoModal() == IDOK)
	{
		load_workspace(file_box.GetFileName());
	}
}

void guerilla_application::OnFileSaveWorkspace()
{
	CFileDialog file_box(FALSE, NULL, NULL, OFN_HIDEREADONLY | OFN_NOCHANGEDIR, "workspace|*.cfg||");

	file_box.GetOFN().lpstrInitialDir = ".";
	file_box.GetOFN().lpstrFile = static_cast<char*>(_alloca(256));
	file_box.GetOFN().lpstrFile[0] = '\0';
	file_box.GetOFN().nMaxFile = 255;
	file_box.GetOFN().lpstrDefExt = "cfg";

	if (file_box.DoModal() == IDOK)
	{
		save_workspace(file_box.GetFileName());
	}
}

static LONG WINAPI unhandled_exception_filter(EXCEPTION_POINTERS* exception_pointers)
{
	generic_exception_filter(exception_pointers->ExceptionRecord->ExceptionCode, exception_pointers);

	return EXCEPTION_EXECUTE_HANDLER;
}

static void guerilla_progress_new(char const* description, void* user_data)
{
	match_assert(THIS_FILE, 1327, user_data);

	CProgressWnd** window = static_cast<CProgressWnd**>(user_data);

	*window = new CProgressWnd(AfxGetMainWnd(), description, TRUE);
	(*window)->EnableCancelButton(FALSE);
	(*window)->SetRange(0, 100);
}

static void guerilla_progress_update(char const* description, char const* optional_description, long percent, void* user_data)
{
	match_assert(THIS_FILE, 1341, user_data);

	CProgressWnd** window = static_cast<CProgressWnd**>(user_data);

	(*window)->SetText(optional_description ? optional_description : "");
	(*window)->SetPos(percent);
	(*window)->PeekAndPump();
}

static void guerilla_progress_done(char const* description, void* user_data)
{
	match_assert(THIS_FILE, 1355, user_data);

	CProgressWnd** window = static_cast<CProgressWnd**>(user_data);

	delete *window;
	*window = NULL;
}

char const* path_get_default_directory()
{
	return g_default_directory;
}

CString get_root_directory()
{
	return g_root_directory;
}

int path_to_name_and_group(char const* path, CString& name, tag_group const** group)
{
	char full_path[MAX_PATH + 1];
	char* file_part = NULL;

	GetFullPathName(path, MAX_PATH, full_path, &file_part);
	full_path[MAX_PATH] = '\0';

	CString tags_directory;

	name = full_path;
	name.MakeLower();
	*group = NULL;

	GetCurrentDirectory(MAX_PATH, tags_directory.GetBuffer(MAX_PATH));
	tags_directory.ReleaseBuffer();
	tags_directory.MakeLower();
	tags_directory += "\\tags\\";

	if (name.Find(tags_directory) == 0)
	{
		name.Delete(0, tags_directory.GetLength());

		int extension = name.ReverseFind('.');

		if (extension != -1)
		{
			*group = tags_interface::find_tag_group(name.Right(name.GetLength() - extension - 1));
			name = name.Left(extension);

			return *group != NULL;
		}
	}

	return FALSE;
}

CString path_from_name_and_group(char const* name, tag_group const* group)
{
	CString path;

	GetCurrentDirectory(MAX_PATH, path.GetBuffer(MAX_PATH));
	path.ReleaseBuffer();
	path.MakeLower();
	path += "\\tags\\";
	path += name;

	if (group)
	{
		path += '.';
		path += group->name;
	}

	return path;
}

void path_set_relative_path(char const* path)
{
	CString name;
	tag_group const* group;

	if (path_to_name_and_group(path, name, &group))
	{
		name.Insert(0, "tags\\");
		name = name.Left(name.ReverseFind('\\'));
	}
	else
	{
		name = "tags\\";
	}

	g_default_directory = name;
}

CString extract_file_name(IDataObject* data_object, long index)
{
	CString drop_data;
	CComPtr<IMalloc> shell_malloc;

	SHGetMalloc(&shell_malloc);

	CComPtr<IShellFolder> desktop;

	SHGetDesktopFolder(&desktop);

	CComQIPtr<IDataObject> srpDataObj(data_object);
	CLIPFORMAT shell_format = RegisterClipboardFormat(CFSTR_SHELLIDLIST);
	CComPtr<IEnumFORMATETC> srpFormatEnum;
	FORMATETC format;
	ULONG count;

	data_object->EnumFormatEtc(DATADIR_GET, &srpFormatEnum);
	srpFormatEnum->Reset();

	while (SUCCEEDED(srpFormatEnum->Next(1, &format, &count)) && count)
	{
		CString clip_format;

		clip_format.ReleaseBuffer(GetClipboardFormatName(format.cfFormat, clip_format.GetBuffer(MAX_PATH), MAX_PATH));

		if (format.cfFormat == shell_format)
		{
			STGMEDIUM stg;
			STRRET ret;

			data_object->GetData(&format, &stg);
			match_assert(THIS_FILE, 1101, stg.tymed==TYMED_HGLOBAL);

			CIDA* id_lists = static_cast<CIDA*>(GlobalLock(stg.hGlobal));

			{
				LPCITEMIDLIST folder_id_list = (LPCITEMIDLIST)((char*)id_lists + id_lists->aoffset[0]);
				CComPtr<IShellFolder> parent_folder;

				if (FAILED(desktop->BindToObject(folder_id_list, NULL, IID_IShellFolder, (void**)&parent_folder)))
				{
					parent_folder = desktop;
				}

				LPCITEMIDLIST id_list = (LPCITEMIDLIST)((char*)id_lists + id_lists->aoffset[index + 1]);

				parent_folder->GetDisplayNameOf(id_list, SHGDN_FORPARSING, &ret);
			}

			switch (ret.uType)
			{
			case STRRET_WSTR:
				drop_data = ret.pOleStr;
				shell_malloc->Free(ret.pOleStr);
				break;
			case STRRET_OFFSET:
				match_assert(THIS_FILE, 1128, FALSE);
				break;
			case STRRET_CSTR:
				// the arguments are the wrong way round in the original, too
				lstrcpyn(ret.cStr, drop_data.GetBuffer(MAX_PATH + 1), MAX_PATH + 1);
				drop_data.ReleaseBuffer();
				break;
			default:
				match_unreachable(THIS_FILE, 1137);
				break;
			}

			GlobalUnlock(stg.hGlobal);
			ReleaseStgMedium(&stg);
			break;
		}
	}

	return drop_data;
}

/* Reconstructed: extract_text_from_data_object had a call here that does nothing. The numbers of its exception states show three objects with destructors,
	one inside the other, in code that the compiler removed. What that code was is a guess, after the loop in extract_file_name. */
static inline void dump_data_object_formats(IDataObject* data_object)
{
	if (false)
	{
		CComPtr<IEnumFORMATETC> enumerator;
		FORMATETC format;
		ULONG fetched;

		data_object->EnumFormatEtc(DATADIR_GET, &enumerator);
		enumerator->Reset();

		while (SUCCEEDED(enumerator->Next(1, &format, &fetched)) && fetched)
		{
			CString format_name;

			format_name.ReleaseBuffer(GetClipboardFormatName(format.cfFormat, format_name.GetBuffer(MAX_PATH), MAX_PATH));

			CString message;

			message.Format("format %d: %s\n", format.cfFormat, static_cast<char const*>(format_name));
			OutputDebugString(message);
		}
	}
}

CString extract_text_from_data_object(IDataObject* data_object)
{
	tag_group const* group;
	CString text;
	CComPtr<IDataObject> srpDataObj(data_object);

	if (srpDataObj)
	{
		FORMATETC format;
		STGMEDIUM stg;

		format.cfFormat = CF_TEXT;
		format.ptd = NULL;
		format.tymed = TYMED_HGLOBAL;
		format.dwAspect = 0;
		format.lindex = -1;

		HRESULT result = srpDataObj->GetData(&format, &stg);

		if (SUCCEEDED(result))
		{
			text = static_cast<char const*>(GlobalLock(stg.hGlobal));
			GlobalUnlock(stg.hGlobal);
			ReleaseStgMedium(&stg);
		}
		else
		{
			dump_data_object_formats(srpDataObj);
			text = extract_file_name(srpDataObj, 0);

			tag_field field = { 36, "", NULL, 0 };
			CString true_name;

			if (path_to_name_and_group(text, true_name, &group))
			{
				tag_reference temp_reference = { 0 };

				temp_reference.group_tag = group->group_tag;
				temp_reference.name = true_name.GetBuffer(MAX_PATH);
				temp_reference.index = NONE;
				temp_reference.name_length = 0;
				text = format_field_name(NONE, &field, &temp_reference, NULL, temporary, 255, true, ',');
				true_name.ReleaseBuffer();
			}
		}
	}

	return text;
}

CString get_text_from_clipboard()
{
	CComPtr<IDataObject> srpDataObj;

	OleGetClipboard(&srpDataObj);

	return extract_text_from_data_object(srpDataObj);
}

void copy_text_to_clipboard(CString text)
{
	if (OpenClipboard(NULL))
	{
		EmptyClipboard();

		HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, text.GetLength() + 1);

		strcpy_debug(static_cast<char*>(GlobalLock(memory)), text);
		GlobalUnlock(memory);
		SetClipboardData(CF_TEXT, memory);
		CloseClipboard();
	}
}

void find_and_open_referrent_tags(unsigned long group_tag, char const* name)
{
	guerilla.CloseAllDocuments(FALSE);
	g_tag_database.update();

	c_tag_description description(group_tag, CString(name));
	std::deque<c_tag_description> referrent_tags;

	g_tag_database.get_referrent_tags(description, &referrent_tags);

	if (referrent_tags.size())
	{
		CString message;

		message.Format("The following tags refer to '%s.%s'\n", tag_name_strip_path(name), tag_group_get(group_tag)->name);

		for (unsigned long index = 0; index < referrent_tags.size(); index++)
		{
			c_tag_description const& referrent_tag = referrent_tags.at(index);

			message += "    " + referrent_tag.name + "." + tag_group_get(referrent_tag.group_tag)->name + "\n";
		}

		message += "Would you like to open them?";

		if (AfxMessageBox(message, MB_YESNO) == IDYES)
		{
			for (unsigned long tag_index = 0; tag_index < referrent_tags.size(); tag_index++)
			{
				c_tag_description const& referrent_tag = referrent_tags.at(tag_index);

				AfxGetApp()->OpenDocumentFile(path_from_name_and_group(referrent_tag.name, tag_group_get(referrent_tag.group_tag)));
			}
		}
	}
	else
	{
		CString message;

		message.Format("No tags refer to '%s.%s'.", tag_name_strip_path(name), tag_group_get(group_tag)->name);
		AfxMessageBox(message);
	}
}

bool tag_get_new_name(unsigned long group_tag, char const* name, CString& new_name, CString& new_path)
{
	bool success = false;
	tag_group const* group = tag_group_get(group_tag);

	match_assert(THIS_FILE, 1557, group);

	CString filter = CString(group->name) + CString(" tags|*.") + CString(group->name) + CString("||");
	CFileDialog file_box(FALSE, group->name, path_from_name_and_group(name, group), OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_OVERWRITEPROMPT, filter);

	if (file_box.DoModal() == IDOK)
	{
		CString path_name;
		tag_group const* test_group;

		if (path_to_name_and_group(file_box.GetPathName(), path_name, &test_group))
		{
			if (test_group == group)
			{
				new_name = path_name;
				new_path = file_box.GetPathName();
				success = true;
			}
			else
			{
				AfxMessageBox("error: extension doesn't match group", MB_ICONSTOP);
			}
		}
		else
		{
			AfxMessageBox("error: invalid tag path", MB_ICONSTOP);
		}
	}

	return success;
}
