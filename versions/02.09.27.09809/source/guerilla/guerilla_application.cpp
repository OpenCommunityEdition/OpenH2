/* ---------- headers */

#include "stdafx.h"

#include <deque>
#include <functional>
#include <memory>
#include <algorithm>
#include <afxrich.h>
#include <malloc.h>
#include <process.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <xboxdbg.h>

#include <boost/bind.hpp>
#include <boost/scoped_ptr.hpp>

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/cseries_windows_debug.h"
#include "cseries/progress.h"
#include "game/game.h"
#include "guerilla/about_dialog.h"
#include "guerilla/ai_dialogue_document.h"
#include "guerilla/ai_dialogue_frame.h"
#include "guerilla/bitmap_view.h"
#include "guerilla/bitmap_view_doc.h"
#include "guerilla/edit_grid_tag_interface_factory.h"
#include "guerilla/error_dialog.h"
#include "guerilla/field_dialog.h"
#include "guerilla/GridCtrl.h"
#include "guerilla/guerilla_application.h"
#include "guerilla/guerilla_frame.h"
#include "guerilla/hs_remote_command_document.h"
#include "guerilla/hud_interface_view.h"
#include "guerilla/hud_interface_view_doc.h"
#include "guerilla/idle_handler.h"
#include "guerilla/multi_tag_document.h"
#include "guerilla/multi_tag_frame.h"
#include "guerilla/new_dialog.h"
#include "guerilla/packet_pipe.h"
#include "guerilla/ProgressWnd.h"
#include "guerilla/remote_console_dialog.h"
#include "guerilla/structured_resource.h"
#include "guerilla/tag_database.h"
#include "guerilla/tag_document.h"
#include "guerilla/tag_frame.h"
#include "guerilla/tag_import_history.h"
#include "guerilla/tag_import_windows.h"
#include "guerilla/tag_reference_fixup_dialog.h"
#include "guerilla/tag_remote_command_view.h"
#include "guerilla/tag_view.h"
#include "guerilla/tags_source_safe.h"
#include "guerilla/tool_command_history.h"
#include "guerilla/tool_interface_dialog.h"
#include "guerilla/xbox_connect_dialog.h"
#include "memory/array.h"
#include "networking/tools/remote_command.h"
#include "rasterizer/rasterizer.h"
#include "shell/shell.h"
#include "shell/shell_xbox.h"
#include "source_control/source_control.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_files_sync.h"
#include "tag_files/tag_group_template_list.h"
#include "tag_files/tag_groups.h"
#include "tool/tag_block_format_element.h"
#include "tool/tags_interface.h"
#include "toolbox/file_helpers.h"
#include "toolbox/misc_helpers.h"

/* ---------- constants */

#define THIS_FILE ".\\guerilla_application.cpp"

/* ---------- structures */

class c_guerilla_source_safe_tags_interface : public c_tag_source_safe_tags_interface
{
public:
	virtual void tag_reload(unsigned long group_tag, const char* name)
	{
		long tag_index = tags_interface::tag_loaded(group_tag, name);

		if (tag_index != NONE)
		{
			tags_interface::tag_reload(tag_index);
		}
	}

	virtual void tag_save(unsigned long group_tag, const char* name)
	{
		long tag_index = tags_interface::tag_loaded(group_tag, name);

		if (tag_index != NONE)
		{
			tags_interface::tag_save(tag_index);
		}
	}
};

enum
{
	_guerilla_command_compare_tags = 0
};

enum
{
	k_guerilla_command_signature = 'grc!',
	k_guerilla_command_version = 1,
	k_maximum_encoded_guerilla_command_length = 1024,
	k_maximum_decoded_guerilla_command_length = 1024
};

struct s_guerilla_compare_tags_command
{
	char old_path[256];
	char new_path[256];
};

class guerilla_application::c_mixing_board_dialog : public CDialog
{
public:
	c_mixing_board_dialog(CWnd* parent = NULL) :
		CDialog(IDD, parent)
	{
	}

	enum { IDD = IDD_OPEN_MIXING_BOARD };

	CString m_board_name;

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);

private:
	CComboBox m_board_list;
	CStatic m_board_label;
};

/* ---------- prototypes */

bool rasterizer_is_initialized(void);
void tags_interface_reload_changed_tags(void);
void xbox_connection_update(void);
bool file_create_temporary(s_file_reference* file);

static LONG WINAPI unhandled_exception_filter(EXCEPTION_POINTERS* exception_pointers);
static void guerilla_progress_new(char const* description, void* user_data);
static void guerilla_progress_update(char const* description, char const* optional_description, long percent, void* user_data);
static void guerilla_progress_done(char const* description, void* user_data);
static char const* path_get_default_directory();

/* ---------- globals */

/* ai_dialogue_view.cpp */
extern CRuntimeClass* g_ai_dialogue_view_class;

static CProgressWnd* g_progress_window;
static progress_callbacks g_progress_callbacks =
{
	guerilla_progress_new,
	guerilla_progress_update,
	guerilla_progress_done,
	&g_progress_window
};

static data_packet_field guerilla_command_diff_fields[] =
{
	{ __pack_string, 255 },
	{ __pack_string, 255 },
	{ __pack_end }
};

static data_packet_definition guerilla_command_diff =
{
	"guerilla_command_diff",
	0,
	sizeof(s_guerilla_compare_tags_command),
	k_guerilla_command_version,
	guerilla_command_diff_fields
};

static data_packet_group_packet g_guerilla_command_packets[] =
{
	{ 0, &guerilla_command_diff }
};

static data_packet_group_definition g_guerilla_command_packet_group =
{
	"g_guerilla_command_packet_group",
	NUMBEROF(g_guerilla_command_packets),
	1,
	k_maximum_decoded_guerilla_command_length,
	k_maximum_encoded_guerilla_command_length,
	g_guerilla_command_packets
};

/* A second guerilla that is started with "-diff" sends its command to the first one through this pipe. */
static boost::scoped_ptr<c_packet_pipe_server> g_command_server;

static c_tag_source_safe_tags_interface* g_previous_source_safe_tags_interface;

static bool g_source_control_connect = true;

static CString g_default_directory;
static CString g_root_directory;

static std::deque<idle_handler*> g_idle_handlers;
static std::deque<idle_handler*> g_active_idle_handlers;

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
	ON_COMMAND(ID_SOURCECONTROL_CONNECT, OnSourceControlConnect)
	ON_COMMAND(ID_SOURCECONTROL_CHECKOUT, OnSourceControlCheckout)
	ON_COMMAND(ID_SOURCECONTROL_CHECKIN, OnSourceControlCheckin)
	ON_COMMAND(ID_SOURCECONTROL_UNDOCHECKOUT, OnSourceControlUndocheckout)
	ON_COMMAND(ID_SOURCECONTROL_GETLATEST, OnSourceControlGetLatest)
	ON_COMMAND(ID_SOURCECONTROL_SHOW_HISTORY, OnSourceControlHistory)
	ON_UPDATE_COMMAND_UI(ID_SOURCECONTROL_CONNECT, OnUpdateSourceControlConnect)
	ON_UPDATE_COMMAND_UI(ID_SOURCECONTROL_CHECKIN, OnUpdateSourceControlCheckin)
	ON_UPDATE_COMMAND_UI(ID_SOURCECONTROL_CHECKOUT, OnUpdateSourceControlCheckout)
	ON_UPDATE_COMMAND_UI(ID_SOURCECONTROL_GETLATEST, OnUpdateSourceControlGetLatest)
	ON_UPDATE_COMMAND_UI(ID_SOURCECONTROL_UNDOCHECKOUT, OnUpdateSourceControlUndoCheckout)
	ON_UPDATE_COMMAND_UI(ID_SOURCECONTROL_SHOW_HISTORY, OnUpdateSourceControlHistory)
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
	ON_COMMAND(ID_SOURCECONTROL_SUPPRESS_DIALOGS, OnSourceControlSuppressDialogs)
	ON_UPDATE_COMMAND_UI(ID_SOURCECONTROL_SUPPRESS_DIALOGS, OnUpdateSourceControlSuppressDialogs)
	ON_COMMAND(ID_FILE_OPEN_MIXING_BOARD, OnFileOpenMixingBoard)
	ON_COMMAND(ID_VIEW_REMOTE_CONSOLE, OnViewRemoteConsole)
END_MESSAGE_MAP()

/* ---------- code */

guerilla_application::guerilla_application() :
	m_loading_workspace(false),
	m_initialized(false),
	m_xsync_running(false),
	m_remote_console(NULL)
{
	g_default_directory = "tags";
	tag_template = NULL;
	m_save_silently = false;
}

bool read_whole_file(char const* path, array_template<byte>* contents)
{
	bool success = false;

	if (PathGetDriveNumber(path) != -1)
	{
		s_file_reference file;
		unsigned long file_size;

		file_reference_create_from_path(&file, path, false);

		if (file_get_size(&file, &file_size))
		{
			contents->resize_fill(file_size, 0);
			success = file_read_into_buffer(&file, contents->get_elements(), file_size);
		}
	}
	else
	{
		success = source_control_read_file(path, contents);
	}

	return success;
}

template<typename t_function>
void open_versions_of_tag(unsigned long group_tag, array_template<byte> const* old_contents, array_template<byte> const* new_contents, t_function add_tag)
{
	char tag_name[MAX_PATH + 1];
	s_file_reference file;
	unsigned long open_error;

	if (GetTempFileName(".", "blam", 0, tag_name))
	{
		DeleteFile(tag_name);
		tag_file_get_file_reference(&file, group_tag, tag_name);

		if (file_create(&file) && file_open(&file, FLAG(_permission_write_bit), &open_error))
		{
			file_write(&file, old_contents->size(), old_contents->get_elements());

			if (file_close(&file))
			{
				add_tag(group_tag, tag_name);
				file_delete(&file);
			}
		}
	}

	if (GetTempFileName(".", "blam", 0, tag_name))
	{
		DeleteFile(tag_name);
		tag_file_get_file_reference(&file, group_tag, tag_name);

		if (file_create(&file) && file_open(&file, FLAG(_permission_write_bit), &open_error))
		{
			file_write(&file, new_contents->size(), new_contents->get_elements());

			if (file_close(&file))
			{
				add_tag(group_tag, tag_name);
				file_delete(&file);
			}
		}
	}
}

/* the text files that show two versions of a tag */
class c_tag_text_comparison
{
public:
	c_tag_text_comparison() :
		m_file_count(0)
	{
	}

	void add_tag(unsigned long group_tag, char const* name)
	{
		tag_information tag;

		if (tag.tag_open(group_tag, name))
		{
			if (tag.tag_export(tag_name_strip_path(name)))
			{
				m_file_names[m_file_count] = tag_name_strip_path(name);
				m_file_count++;
			}
			tag.tag_close();
		}
	}

	void show() const
	{
		if (m_file_count == NUMBEROF(m_file_names))
		{
			_spawnl(_P_NOWAIT, "vssmerge", "vssmerge", "-d", (char const*)m_file_names[0], (char const*)m_file_names[1], NULL);
		}
	}

private:
	CString m_file_names[2];
	long m_file_count;
};

/* Shows two versions of a tag beside each other. The names may go on with "#", as those of a source control system do. */
static bool compare_tags(long packet_type, void const* packet, long payload_size, void const* payload)
{
	if (packet_type != _guerilla_command_compare_tags)
	{
		return false;
	}

	s_guerilla_compare_tags_command const* command = static_cast<s_guerilla_compare_tags_command const*>(packet);
	char const* old_extension = PathFindExtension(command->old_path);
	char const* new_extension = PathFindExtension(command->new_path);

	if (*old_extension && *new_extension)
	{
		char group_name[MAX_PATH + 1];
		old_extension++;
		new_extension++;

		char const* revision = strchr(old_extension, '#');

		if (revision)
		{
			csstrnzcpy(group_name, old_extension, MIN((unsigned long)(revision - old_extension + 1), sizeof(group_name)));
		}
		else
		{
			csstrnzcpy(group_name, old_extension, sizeof(group_name));
		}

		long group_name_length = strlen_debug(group_name);

		if (strstr(new_extension, group_name) == new_extension && (new_extension[group_name_length] == '#' || !new_extension[group_name_length]))
		{
			tag_group const* group = tags_interface::find_tag_group(group_name);

			if (group)
			{
				array_template<byte> old_contents;
				array_template<byte> new_contents;

				if (read_whole_file(command->old_path, &old_contents) && read_whole_file(command->new_path, &new_contents))
				{
					switch (group->group_tag)
					{
					case 'bitm':
					{
						bitmap_view_doc* document = static_cast<bitmap_view_doc*>(guerilla.bitmap_template->OpenDocumentFile(NULL, TRUE));

						open_versions_of_tag('bitm', &old_contents, &new_contents, boost::bind(&bitmap_view_doc::add_tag, document, _1, _2));
						document->SetTitle(CString(PathFindFileName(command->old_path)) + " vs. " + CString(PathFindFileName(command->new_path)));
						document->UpdateAllViews(NULL);
						break;
					}
					case 'vehi':
					{
						c_tag_text_comparison comparison;

						open_versions_of_tag('vehi', &old_contents, &new_contents, boost::bind(&c_tag_text_comparison::add_tag, &comparison, _1, _2));
						comparison.show();
						break;
					}
					}
				}
			}
		}
	}

	AfxGetMainWnd()->SetForegroundWindow();

	return true;
}

/* Carries out "-diff OLD NEW" here or lets the guerilla that runs already do it. */
static bool compare_tags_of_command_line(bool in_this_process)
{
	bool success = false;

	if (__argc >= 4 && !strcmp(__argv[1], "-diff"))
	{
		s_guerilla_compare_tags_command command;

		csstrnzcpy(command.old_path, __argv[2], sizeof(command.old_path));
		csstrnzcpy(command.new_path, __argv[3], sizeof(command.new_path));

		if (in_this_process)
		{
			compare_tags(_guerilla_command_compare_tags, &command, 0, NULL);
		}
		else
		{
			c_packet_pipe_client client("guerilla", "guerilla commands", &g_guerilla_command_packet_group, k_guerilla_command_signature, k_guerilla_command_version);

			if (client.valid())
			{
				client.send(_guerilla_command_compare_tags, &command, 0, NULL);
				success = true;
			}
		}
	}

	return success;
}

/* The idle loop of the application reads the packets: a message without a window wakes it. */
static UINT command_server_thread(void* parameter)
{
	guerilla_application* application = static_cast<guerilla_application*>(parameter);

	while (g_command_server.get() && g_command_server->wait())
	{
		PostThreadMessage(application->m_nThreadID, WM_NULL, 0, 0);
	}

	return 0;
}

void guerilla_application::start_command_server_thread()
{
	if (g_command_server.get())
	{
		CWinThread* thread = AfxBeginThread(command_server_thread, this);

		thread->m_bAutoDelete = TRUE;
	}
}

void guerilla_application::OnViewRemoteConsole()
{
	m_remote_console->ShowWindow(SW_SHOW);
	m_remote_console->SetFocus();
}

BOOL guerilla_application::InitInstance()
{
	if (!shell_platform_initialize())
	{
		return FALSE;
	}

	AfxEnableControlContainer();
	SetRegistryKey("bungie\\guerilla");
	LoadStdProfileSettings();
	OleInitialize(NULL);
	AfxInitRichEdit2();
	AfxSocketInit();
	CGridCtrl::RegisterWindowClass();

	g_command_server.reset(new c_packet_pipe_server("guerilla", "guerilla command", &g_guerilla_command_packet_group, k_guerilla_command_signature, k_guerilla_command_version, compare_tags));

	if (!g_command_server->valid())
	{
		g_command_server.reset();

		if (compare_tags_of_command_line(false))
		{
			return FALSE;
		}
	}

	m_tag_image_list.Create(IDB_TAG_IMAGES, 16, 0, RGB(0, 128, 128));
	m_source_control_image_list.Create(IDB_SOURCE_CONTROL_IMAGES, 16, 0, RGB(0, 128, 128));
	m_unknown_image_list.Create(IDB_UNKNOWN_IMAGES, 16, 0, RGB(0, 128, 128));

	CCommandLineInfo command_line_info;

	ParseCommandLine(command_line_info);

	// a file on the command line decides which directory "tags" is used
	if (command_line_info.m_strFileName.IsEmpty() || PathIsRelative(command_line_info.m_strFileName))
	{
		GetCurrentDirectory(MAX_PATH, g_root_directory.GetBuffer(MAX_PATH + 1));
		g_root_directory.ReleaseBuffer();

		if (PathIsRelative(command_line_info.m_strFileName))
		{
			command_line_info.m_strFileName = g_root_directory + "\\" + command_line_info.m_strFileName;
		}
	}
	else
	{
		g_root_directory = command_line_info.m_strFileName;
	}

	int tags_position = g_root_directory.Find("\\tags");

	if (tags_position != -1)
	{
		if (g_root_directory.GetLength() == tags_position + 5 || g_root_directory[tags_position + 5] == '\\')
		{
			g_root_directory = g_root_directory.Left(tags_position);
			SetCurrentDirectory(g_root_directory);
		}
	}

	SetUnhandledExceptionFilter(unhandled_exception_filter);

	multi_tag_template = new CMultiDocTemplate(IDR_MULTI_TAG, RUNTIME_CLASS(multi_tag_document), RUNTIME_CLASS(multi_tag_frame), RUNTIME_CLASS(CIHATEMFCGridView));
	tag_template = new CMultiDocTemplate(IDR_FIELD_DIALOG, RUNTIME_CLASS(tag_document), RUNTIME_CLASS(tag_frame), RUNTIME_CLASS(tag_view));
	bitmap_template = new CMultiDocTemplate(IDR_BITMAP, RUNTIME_CLASS(bitmap_view_doc), RUNTIME_CLASS(CMDIChildWnd), RUNTIME_CLASS(bitmap_view));
	hud_interface_template = new CMultiDocTemplate(IDR_HUD_INTERFACE, RUNTIME_CLASS(hud_interface_view_doc), RUNTIME_CLASS(CMDIChildWnd), RUNTIME_CLASS(hud_interface_view));
	remote_command_template = new CMultiDocTemplate(IDR_FIELD_DIALOG, RUNTIME_CLASS(c_hs_remote_command_document), RUNTIME_CLASS(CMDIChildWnd), RUNTIME_CLASS(tag_remote_command_view));
	ai_dialogue_template = new CMultiDocTemplate(IDR_AI_DIALOGUE, RUNTIME_CLASS(c_ai_dialogue_document), RUNTIME_CLASS(c_ai_dialogue_frame), g_ai_dialogue_view_class);
	m_initialized = true;

	if (tag_template && multi_tag_template)
	{
		AddDocTemplate(tag_template);
		AddDocTemplate(multi_tag_template);
		AddDocTemplate(ai_dialogue_template);
		source_control_initialize();

		guerilla_frame* frame = new guerilla_frame;

		if (frame)
		{
			if (frame->LoadFrame(IDR_GUERILLA))
			{
				frame->ShowWindow(SW_SHOWMAXIMIZED);
				frame->UpdateWindow();
				m_pMainWnd = frame;
				window_globals.hWnd = frame->m_hWnd;
				window_globals.hInstance = AfxGetInstanceHandle();

				progress_set_custom_callbacks(&g_progress_callbacks);
				g_previous_source_safe_tags_interface = tag_source_safe_set_tags_interface(&g_source_safe_tags_interface);
				start_command_server_thread();
				tag_source_safe_set_error_handler(print_vss_error);
				shell_initialize();
				shell_platform_verify();
				m_remote_console = new c_remote_console_dialog(CWnd::FromHandle(frame->m_hWndMDIClient));

				if (!rasterizer_is_initialized())
				{
					game_initialize();
					load_workspace(CString("prefs\\guerilla.cfg"));

					if (command_line_info.m_nShellCommand != CCommandLineInfo::FileNew)
					{
						ProcessShellCommand(command_line_info);
					}
					if (g_command_server.get())
					{
						compare_tags_of_command_line(true);
					}
				}

				return TRUE;
			}
			else
			{
				AfxMessageBox("error: couldn't load frame IDR_GUERILLA", MB_ICONSTOP);
				m_loading_workspace = false;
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

	return FALSE;
}

int guerilla_application::ExitInstance()
{
	if (m_initialized)
	{
		tags_interface::dispose();
		source_control_dispose();
		tag_source_safe_set_tags_interface(g_previous_source_safe_tags_interface);

		delete bitmap_template;
		delete hud_interface_template;
		delete remote_command_template;

		OleUninitialize();

		if (!rasterizer_is_initialized())
		{
			game_dispose();
		}
		shell_dispose();
		m_initialized = false;
		g_command_server.reset();
	}

	delete m_remote_console;
	m_remote_console = NULL;

	return CWinApp::ExitInstance();
}

BOOL guerilla_application::OnDDECommand(LPTSTR command)
{
	return CWinApp::OnDDECommand(command);
}

BOOL guerilla_application::OnIdle(LONG count)
{
	BOOL done = !CWinApp::OnIdle(count);

	if (done)
	{
		if (count && m_pMainWnd)
		{
			BOOL frame_done = static_cast<guerilla_frame*>(m_pMainWnd)->update_idle();

			tag_source_safe_update();
			tags_interface_reload_changed_tags();
			xbox_connection_update();
			g_active_idle_handlers.erase(
				std::remove_if(g_active_idle_handlers.begin(), g_active_idle_handlers.end(), boost::bind(&idle_handler::update_idle, _1)),
				g_active_idle_handlers.end());

			done = frame_done && g_active_idle_handlers.empty();
		}

		if (done)
		{
			g_active_idle_handlers = g_idle_handlers;

			if (g_command_server.get())
			{
				g_command_server->update();
			}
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

static BOOL tag_group_opens_in_edit_grid(tag_group const* group)
{
	const s_tag_template_definition* template_definition = tag_template_definition_get(group->group_tag);

	return template_definition && TEST_FLAG(template_definition->flags, 0);
}

CDocument* guerilla_application::OpenDocumentFile(LPCTSTR lpszFileName)
{
	tag_group const* group = NULL;
	CString tag_name;
	CDocument* document = NULL;

	if (path_to_name_and_group(lpszFileName, tag_name, &group))
	{
		errors_clear();

		long tag_index = tags_interface::tag_open_weak(group->group_tag, tag_name);

		if (tag_index != NONE)
		{
			if (((GetKeyState(VK_MENU) & 0x8000) != 0) != tag_group_opens_in_edit_grid(group))
			{
				CString multi_tag_name = tag_path_to_edit_grid_path(lpszFileName);

				multi_tag_name += ".multi_tag";

				multi_tag_document* multi_document = static_cast<multi_tag_document*>(CWinApp::OpenDocumentFile(multi_tag_name));

				if (multi_document)
				{
					multi_document->open_tag(lpszFileName);
					document = multi_document;
				}
			}
			else
			{
				document = CWinApp::OpenDocumentFile(lpszFileName);
			}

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

	CFileDialog file_box(TRUE, NULL, NULL, OFN_ALLOWMULTISELECT | OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_ENABLESIZING, filter);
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
	CFileDialog dialog(TRUE, NULL, NULL, OFN_ALLOWMULTISELECT | OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_ENABLESIZING, filter);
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

	tag_document::import_hack = FALSE;
	OnFileRefresh();
}

void guerilla_application::OnFileXSync()
{
	c_reentrancy_guard guard(&m_xsync_running);

	if (!guard.already_entered())
	{
		m_save_silently = true;

		if (SaveAllModified())
		{
			import_command_begin();
			import_command_exec("xsync", false, NULL);
			import_command_end();
		}

		m_save_silently = false;
	}
}

void guerilla_application::OnFileXSyncOpenFiles()
{
	c_reentrancy_guard guard(&m_xsync_running);

	if (!guard.already_entered())
	{
		s_file_reference file;
		unsigned long open_error;

		m_save_silently = true;

		if (SaveAllModified() && file_create_temporary(&file) && file_open(&file, FLAG(_permission_write_bit), &open_error))
		{
			{
				c_file_formatted_output output(&file);
				array_template<long> tags;
				long tag_count = tags_interface::tag_open_count();

				tags.resize_fill(tag_count, 0);
				tags_interface::tag_get_open_tags(tags.get_elements(), tags.size());

				for (long index = 0; index < tags.size(); index++)
				{
					long tag_index = tags.element(index);

					output.printf("%s.%s\r\n", tag_get_name(tag_index), tag_group_get(tag_get_group_tag(tag_index))->name);
				}
			}
			file_close(&file);

			char path[256];

			file_reference_get_fullpath(&file, path);

			CString command;

			command.Format("xsync-list \"%s\"", path);
			import_command_begin();
			import_command_exec(command, false, NULL);
			import_command_end();
			file_delete(&file);
		}

		m_save_silently = false;
	}
}

bool guerilla_application::should_save_silently()
{
	return m_save_silently;
}

void guerilla_application::OnFileRebootXbox()
{
	xbox_reboot_cold();
}

void guerilla_application::OnFileRebootXboxToGame()
{
	xbox_reboot_to_tag_build();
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
			update_vss_item(static_cast<tag_document*>(document), true);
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
}

void guerilla_application::OnFileRunTool()
{
	tool_interface_dialog dialog(AfxGetMainWnd());

	dialog.DoModal();
}

void guerilla_application::OnFileFixDependencies()
{
	CloseAllDocuments(FALSE);

	tag_database database;

	database.update();

	tag_reference_fixup_dialog dialog(&database, AfxGetMainWnd());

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
		c_xbox_connect_dialog dialog;

		while (dialog.DoModal() == IDOK)
		{
			if (!remote_command_connect(dialog.m_xbox_name))
			{
				continue;
			}

			if (xbox_initialize_connection(NULL))
			{
				char directory[256];
	
				tag_files_sync_get_xbox_directory(directory, sizeof(directory));
				xbox_set_root_directory(directory);
			}

			break;
		}
	}

	OnFileRefresh();
}

bool check_xbox_connection(bool choose_xbox)
{
	bool connected = choose_xbox ? false : remote_command_connected();
	c_xbox_connect_dialog dialog;

	while (!connected && dialog.DoModal() == IDOK)
	{
		connected = remote_command_connect(dialog.m_xbox_name);
	}

	return connected;
}

void guerilla_application::c_mixing_board_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	DDX_Control(data_exchange, IDC_MIXING_BOARD_LIST, m_board_list);
	DDX_Control(data_exchange, IDC_MIXING_BOARD_LABEL, m_board_label);

	if (!data_exchange->m_bSaveAndValidate)
	{
		SetWindowText("Open mixing board");
		m_board_label.SetWindowText("Board: ");
		m_board_list.AddString("sound");
		m_board_list.AddString("cinematic");
		m_board_list.SetCurSel(0);
	}
	else
	{
		int selection = m_board_list.GetCurSel();

		if (selection != CB_ERR)
		{
			m_board_list.GetLBText(selection, m_board_name);
		}
	}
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

void print_vss_error(char* error_message)
{
	if (error_message)
	{
		AfxMessageBox(error_message);
	}
}

void guerilla_application::OnSourceControlConnect()
{
	if (!source_control_connect(!source_control_logged_on()))
	{
		MessageBox(AfxGetMainWnd()->GetSafeHwnd(), source_control_get_error(), "Source control logon error!", MB_OK);
	}
	else
	{
		g_source_control_connect = source_control_logged_on();
	}
	static_cast<guerilla_frame*>(m_pMainWnd)->refresh_entire_tree();
}

void guerilla_application::OnUpdateSourceControlConnect(CCmdUI* command_ui)
{
	command_ui->SetCheck(source_control_logged_on());
}

void guerilla_application::OnSourceControlSuppressDialogs()
{
	source_control_set_silent(!source_control_silent());
}

void guerilla_application::OnUpdateSourceControlSuppressDialogs(CCmdUI* command_ui)
{
	command_ui->Enable(source_control_logged_on());
	command_ui->SetCheck(source_control_silent());
}

void guerilla_application::OnFileOpenMixingBoard()
{
	c_mixing_board_dialog dialog;

	if (dialog.DoModal() && dialog.m_board_name.GetLength())
	{
		remote_command_template->OpenDocumentFile(dialog.m_board_name + "_mixing_board", TRUE);
	}
}

void guerilla_application::update_vss_item(tag_document* document, bool synchronize)
{
	if (!document->m_source_safe_object)
	{
		document->m_source_safe_object = tag_source_safe_object_get(document->m_tag_information.tag_index);
		refresh_tag(document->GetPathName());
	}

	if (synchronize && document->m_source_safe_object.get())
	{
		document->m_source_safe_object->sync();
	}
}

void guerilla_application::OnSourceControlCheckout()
{
	if (source_control_logged_on())
	{
		CFrameWnd* frame = static_cast<guerilla_frame*>(m_pMainWnd)->GetActiveFrame();

		if (frame)
		{
			tag_document* document = dynamic_cast<tag_document*>(frame->GetActiveDocument());

			if (document)
			{
				update_vss_item(document, false);
				document->m_source_safe_object->check_out();
			}
		}
	}

	OnFileRefresh();
}

void guerilla_application::OnSourceControlCheckin()
{
	if (source_control_logged_on())
	{
		CFrameWnd* frame = static_cast<guerilla_frame*>(m_pMainWnd)->GetActiveFrame();

		if (frame)
		{
			tag_document* document = dynamic_cast<tag_document*>(frame->GetActiveDocument());

			if (document)
			{
				update_vss_item(document, false);
				document->m_source_safe_object->check_in();
			}
		}
	}

	OnFileRefresh();
}

void guerilla_application::OnSourceControlUndocheckout()
{
	if (source_control_logged_on())
	{
		CFrameWnd* frame = static_cast<guerilla_frame*>(m_pMainWnd)->GetActiveFrame();

		if (frame)
		{
			tag_document* document = dynamic_cast<tag_document*>(frame->GetActiveDocument());

			if (document)
			{
				update_vss_item(document, false);
				document->m_source_safe_object->undo_check_out();
			}
		}
	}

	OnFileRefresh();
}

void guerilla_application::OnSourceControlGetLatest()
{
	if (source_control_logged_on())
	{
		CFrameWnd* frame = static_cast<guerilla_frame*>(m_pMainWnd)->GetActiveFrame();

		if (frame)
		{
			tag_document* document = dynamic_cast<tag_document*>(frame->GetActiveDocument());

			if (document)
			{
				update_vss_item(document, false);
				document->m_source_safe_object->get_latest();
			}
		}
	}

	OnFileRefresh();
}

void guerilla_application::OnSourceControlHistory()
{
	if (source_control_logged_on())
	{
		CFrameWnd* frame = static_cast<guerilla_frame*>(m_pMainWnd)->GetActiveFrame();

		if (frame)
		{
			tag_document* document = dynamic_cast<tag_document*>(frame->GetActiveDocument());

			if (document)
			{
				update_vss_item(document, false);
				document->m_source_safe_object->show_history();
			}
		}
	}

	OnFileRefresh();
}

void guerilla_application::OnUpdateSourceControlCheckin(CCmdUI* command_ui)
{
	CFrameWnd* frame;
	tag_document* document;

	command_ui->Enable(source_control_logged_on() &&
		(frame = static_cast<guerilla_frame*>(m_pMainWnd)->GetActiveFrame()) != NULL &&
		(document = dynamic_cast<tag_document*>(frame->GetActiveDocument())) != NULL &&
		(update_vss_item(document, false), document->m_source_safe_object->can_write()));
}

void guerilla_application::OnUpdateSourceControlCheckout(CCmdUI* command_ui)
{
	CFrameWnd* frame;
	tag_document* document;

	command_ui->Enable(source_control_logged_on() &&
		(frame = static_cast<guerilla_frame*>(m_pMainWnd)->GetActiveFrame()) != NULL &&
		(document = dynamic_cast<tag_document*>(frame->GetActiveDocument())) != NULL &&
		(update_vss_item(document, false), document->m_source_safe_object->can_check_out()));
}

void guerilla_application::OnUpdateSourceControlGetLatest(CCmdUI* command_ui)
{
	CFrameWnd* frame;
	tag_document* document;

	command_ui->Enable(source_control_logged_on() &&
		(frame = static_cast<guerilla_frame*>(m_pMainWnd)->GetActiveFrame()) != NULL &&
		(document = dynamic_cast<tag_document*>(frame->GetActiveDocument())) != NULL &&
		(update_vss_item(document, false), document->m_source_safe_object->is_different()));
}

void guerilla_application::OnUpdateSourceControlHistory(CCmdUI* command_ui)
{
	CFrameWnd* frame;
	tag_document* document;

	command_ui->Enable(source_control_logged_on() &&
		(frame = static_cast<guerilla_frame*>(m_pMainWnd)->GetActiveFrame()) != NULL &&
		(document = dynamic_cast<tag_document*>(frame->GetActiveDocument())) != NULL &&
		(update_vss_item(document, false), document->m_source_safe_object->exists()));
}

void guerilla_application::OnUpdateSourceControlUndoCheckout(CCmdUI* command_ui)
{
	CFrameWnd* frame;
	tag_document* document;

	command_ui->Enable(source_control_logged_on() &&
		(frame = static_cast<guerilla_frame*>(m_pMainWnd)->GetActiveFrame()) != NULL &&
		(document = dynamic_cast<tag_document*>(frame->GetActiveDocument())) != NULL &&
		(update_vss_item(document, false), document->m_source_safe_object->is_checked_out_to_me()));
}

static char const* path_get_default_directory()
{
	return g_default_directory;
}

CString path_get_default_directory(unsigned long group_tag)
{
	CString default_tag_path;
	tag_group const* group = tag_group_get(group_tag);

	if (group && group->default_directory)
	{
		default_tag_path.Format("tags\\%s", group->default_directory);
	}
	else
	{
		default_tag_path = path_get_default_directory();
	}

	return default_tag_path;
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

	CString relative_name;

	name = full_path;
	name.MakeLower();
	*group = NULL;

	char relative_path[MAX_PATH + 1];

	PathRelativePathTo(relative_path, get_root_directory() + "\\tags", FILE_ATTRIBUTE_DIRECTORY, name, 0);

	if (strstr(relative_path, "..") != relative_path)
	{
		char tag_path[MAX_PATH + 1];

		PathCanonicalize(tag_path, relative_path);

		char* extension = PathFindExtension(tag_path);

		if (*extension)
		{
			*group = tags_interface::find_tag_group(extension + 1);
			PathRemoveExtension(tag_path);
			name = tag_path;
		}
	}

	return *group != NULL;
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
			match_assert(THIS_FILE, 1548, stg.tymed==TYMED_HGLOBAL);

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
				match_assert(THIS_FILE, 1575, FALSE);
				break;
			case STRRET_CSTR:
				// the arguments are the wrong way round in the original, too
				lstrcpyn(ret.cStr, drop_data.GetBuffer(MAX_PATH + 1), MAX_PATH + 1);
				drop_data.ReleaseBuffer();
				break;
			default:
				match_unreachable(THIS_FILE, 1584);
				break;
			}

			GlobalUnlock(stg.hGlobal);
			ReleaseStgMedium(&stg);
			break;
		}
	}

	return drop_data;
}

void guerilla_application::load_workspace(CString path)
{
	m_loading_workspace = true;

	try
	{
		structured_resource_document preferences(path);
		structured_resource_node const* node = preferences.load_data();

		if (node)
		{
			try
			{
				structured_resource_node const& guerilla_node = (*node)["GUERILLA"];

				try
				{
					guerilla_node["SOURCE_CONTROL_CONNECT"] >> g_source_control_connect;
					source_control_connect(g_source_control_connect);
				}
				catch (...)
				{
					g_source_control_connect = true;
				}

				try
				{
					bool suppress_dialogs;

					guerilla_node["SOURCE_CONTROL_DIALOGS_SUPPRESS"] >> suppress_dialogs;
					source_control_set_silent(suppress_dialogs);
				}
				catch (...)
				{
				}
			}
			catch (...)
			{
			}

			static_cast<guerilla_frame*>(m_pMainWnd)->load_preferences(*node);
			import_command_history_load(*node);
			tool_command_history_load(*node);
			m_remote_console->load_preferences(*node);
		}
	}
	catch (...)
	{
		DeleteFile(path);
	}

	m_loading_workspace = false;
}

void guerilla_application::save_workspace(CString path)
{
	s_file_reference prefs_file;

	file_reference_create_from_path(&prefs_file, path, false);

	if (!file_exists(&prefs_file))
	{
		file_create_parent_directories_if_not_present(&prefs_file);
	}

	try
	{
		structured_resource_document preferences(path);
		structured_resource_node& node = preferences.edit_data();

		try
		{
			structured_resource_node& guerilla_node = node["GUERILLA"];

			guerilla_node["SOURCE_CONTROL_CONNECT"] << g_source_control_connect;
			guerilla_node["SOURCE_CONTROL_DIALOGS_SUPPRESS"] << source_control_silent();
		}
		catch (...)
		{
		}

		static_cast<guerilla_frame*>(m_pMainWnd)->save_preferences(node);
		import_command_history_save(node);
		tool_command_history_save(node);
		m_remote_console->save_preferences(node);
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
	CFileDialog file_box(TRUE, NULL, NULL, OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_ENABLESIZING, "workspace|*.cfg||");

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
	CFileDialog file_box(FALSE, NULL, NULL, OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_ENABLESIZING, "workspace|*.cfg||");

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

CString extract_text_from_data_object(IDataObject* data_object)
{
	tag_group const* group;
	CString text;
	CComPtr<IDataObject> srpDataObj(data_object);

	if (srpDataObj)
	{
		/* The numbers of the exception states show three objects with destructors, one inside the other, in code that the compiler removed. The code itself
			is inferred from the Vista build of August 2007, where it is still there and still never runs. */
		if (false)
		{
			CComPtr<IEnumFORMATETC> srpFormatEnum;
			CString drop_data;

			srpDataObj->EnumFormatEtc(DATADIR_GET, &srpFormatEnum);
			srpFormatEnum->Reset();

			FORMATETC format;
			ULONG count;

			while (SUCCEEDED(srpFormatEnum->Next(1, &format, &count)) && count)
			{
				CString format_name;

				GetClipboardFormatName(format.cfFormat, format_name.GetBuffer(MAX_PATH), MAX_PATH);
				format_name.ReleaseBuffer();
				drop_data += format_name;
				drop_data += '\n';
			}
		}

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
			text = extract_file_name(srpDataObj, 0);

			tag_field field = { _field_tag_reference, "", NULL, 0 };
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

		unsigned long text_size = text.GetLength() + 1;
		HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, text_size);

		if (memory)
		{
			csstrnzcpy(static_cast<char*>(GlobalLock(memory)), text, text_size);
			GlobalUnlock(memory);
			SetClipboardData(CF_TEXT, memory);
		}
		CloseClipboard();
	}
}

static LONG WINAPI unhandled_exception_filter(EXCEPTION_POINTERS* exception_pointers)
{
	generic_exception_filter(exception_pointers->ExceptionRecord->ExceptionCode, exception_pointers);

	return EXCEPTION_EXECUTE_HANDLER;
}

static void guerilla_progress_new(char const* description, void* user_data)
{
	match_assert(THIS_FILE, 1831, user_data);

	CProgressWnd** window = static_cast<CProgressWnd**>(user_data);

	*window = new CProgressWnd(AfxGetMainWnd(), description, TRUE);
	(*window)->EnableCancelButton(FALSE);
	(*window)->SetRange(0, 100);
}

static void guerilla_progress_update(char const* description, char const* optional_description, long percent, void* user_data)
{
	match_assert(THIS_FILE, 1845, user_data);

	CProgressWnd** window = static_cast<CProgressWnd**>(user_data);

	(*window)->SetText(optional_description ? optional_description : "");
	(*window)->SetPos(percent);
}

static void guerilla_progress_done(char const* description, void* user_data)
{
	match_assert(THIS_FILE, 1860, user_data);

	CProgressWnd** window = static_cast<CProgressWnd**>(user_data);

	delete *window;
	*window = NULL;
}

void find_and_open_referrent_tags(unsigned long group_tag, char const* name)
{
	guerilla.CloseAllDocuments(FALSE);

	tag_database database;

	database.update();

	c_tag_description description(group_tag, name);
	std::deque<c_tag_description> referrent_tags;

	database.get_referrent_tags(description, &referrent_tags);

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

	match_assert(THIS_FILE, 2049, group);

	CString filter = CString(group->name) + CString(" tags|*.") + CString(group->name) + CString("||");
	CFileDialog file_box(FALSE, group->name, path_from_name_and_group(name, group), OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_ENABLESIZING | OFN_OVERWRITEPROMPT, filter);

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
