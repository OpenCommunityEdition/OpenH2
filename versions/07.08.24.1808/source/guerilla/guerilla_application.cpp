/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"

#include <deque>
#include <algorithm>
#include <exception>
#include <afxrich.h>
#include <crtdbg.h>
#include <shlobj.h>
#include <shlwapi.h>

#include <boost/bind.hpp>

#include "architect/architect_directories.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/progress.h"
#include "game/game.h"
#include "guerilla/about_dialog.h"
#include "guerilla/ansi_string.h"
#include "guerilla/bitmap_view.h"
#include "guerilla/bitmap_view_doc.h"
#include "guerilla/edit_grid_tag_interface_factory.h"
#include "guerilla/editor_can_edit.h"
#include "guerilla/field_dialog.h"
#include "guerilla/GridCtrl.h"
#include "guerilla/guerilla_application.h"
#include "guerilla/guerilla_frame.h"
#include "guerilla/idle_handler.h"
#include "guerilla/multi_tag_document.h"
#include "guerilla/multi_tag_frame.h"
#include "guerilla/new_dialog.h"
#include "guerilla/ProgressWnd.h"
#include "guerilla/string_conversion.h"
#include "guerilla/structured_resource.h"
#include "guerilla/tag_document.h"
#include "guerilla/tag_frame.h"
#include "guerilla/tag_import_history.h"
#include "guerilla/tag_view.h"
#include "guerilla/tool_command_history.h"
#include "memory/array.h"
#include "shell/shell.h"
#include "shell/shell_xbox.h"
#include "tag_files/files.h"
#include "tag_files/tag_field_scan.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_template_list.h"
#include "tag_files/tag_groups.h"
#include "tool/tag_block_format_element.h"
#include "tool/tags_interface.h"

/* ---------- constants */

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\guerilla_application.cpp";

#define SOURCE_FILE ".\\guerilla_application.cpp"

/* ---------- prototypes */

bool rasterizer_is_initialized(void);
void tags_interface_reload_changed_tags(void);

static void guerilla_progress_new(wchar_t const* description, void* user_data);
static void guerilla_progress_update(wchar_t const* description, wchar_t const* optional_description, real percent, void* user_data);
static void guerilla_progress_done(wchar_t const* description, void* user_data);
static LPCTSTR path_get_default_directory();

/* ---------- globals */

static CProgressWnd* g_progress_window;
static progress_callbacks g_progress_callbacks =
{
	guerilla_progress_new,
	guerilla_progress_update,
	guerilla_progress_done,
	&g_progress_window
};

static CString g_default_directory;
static CString g_root_directory;

static std::deque<idle_handler*> g_idle_handlers;
static std::deque<idle_handler*> g_active_idle_handlers;

guerilla_application guerilla;

bool g_display_bitmap_only;

/* set by "-fuzz" on the command line: the program ends once the tag is open; the name is a guess */
static bool g_exit_after_open;

static long g_new_tag_number = 1;

/* ---------- message map */

BEGIN_MESSAGE_MAP(guerilla_application, CWinApp)
	ON_COMMAND(ID_FILE_OPEN, OnFileOpen)
	ON_COMMAND(ID_APP_ABOUT, OnAbout)
	ON_COMMAND(ID_EDIT_EXPERT_MODE, OnEditExpertMode)
	ON_UPDATE_COMMAND_UI(ID_EDIT_EXPERT_MODE, OnUpdateEditExpertMode)
	ON_COMMAND(ID_FILE_LOAD_WORKSPACE, OnFileLoadWorkspace)
	ON_COMMAND(ID_FILE_SAVE_WORKSPACE, OnFileSaveWorkspace)
	ON_COMMAND(ID_FILE_REFRESH, OnFileRefresh)
	ON_COMMAND(ID_FILE_NEW, OnFileNew)
	ON_COMMAND(ID_HELP_CONTENTS, OnHelpContents)
END_MESSAGE_MAP()

/* ---------- code */

guerilla_application::guerilla_application() :
	m_loading_workspace(false),
	m_initialized(false)
{
	g_default_directory = L"tags";
	tag_template = NULL;
	m_save_silently = false;
}

bool read_whole_file(char const* path, array_template<byte>* contents)
{
	bool success = false;

	if (PathGetDriveNumberA(path) != -1)
	{
		s_file_reference file;
		unsigned long size;

		file_reference_create_from_path(&file, path, false);

		if (file_get_size(&file, &size))
		{
			contents->resize(size);
			success = file_read_into_buffer(&file, contents->get_elements(), size);
		}
	}

	return success;
}

/* a hook for _CrtSetAllocHook(); nothing sets it. The name is a guess. */
int __cdecl allocation_hook(int allocation_type, void* user_data, size_t size, int block_type, long request_number, const unsigned char* file_name, int line)
{
	if (block_type == _CRT_BLOCK)
	{
		return TRUE;
	}

	if (allocation_type == _HOOK_ALLOC || allocation_type == _HOOK_REALLOC)
	{
		error(_error_silent, c_string_resource(67).c_str(), request_number, user_data, file_name, line);
	}

	return TRUE;
}

BOOL guerilla_application::InitInstance()
{
	if (shell_check_version())
	{
		AfxEnableControlContainer();
		SetRegistryKey(L"bungie\\guerilla");
		LoadStdProfileSettings();
		OleInitialize(NULL);
		AfxInitRichEdit2();
		CGridCtrl::RegisterWindowClass();

		m_tag_image_list.Create(IDB_TAG_IMAGES, 16, 0, RGB(0, 128, 128));
		m_source_control_image_list.Create(IDB_SOURCE_CONTROL_IMAGES, 16, 0, RGB(0, 128, 128));
		m_unknown_image_list.Create(IDB_UNKNOWN_IMAGES, 16, 0, RGB(0, 128, 128));

		CCommandLineInfo cmdInfo;

		ParseCommandLine(cmdInfo);

		{
			CString file_extension;

			file_extension = cmdInfo.m_strFileName.Right(csstrnlen(cmdInfo.m_strFileName, MAX_PATH) - cmdInfo.m_strFileName.ReverseFind('.'));

			if (wcsstr(m_lpCmdLine, L"-d ") && file_extension.CompareNoCase(L".bitmap") == 0)
			{
				g_display_bitmap_only = true;
			}
			else if (wcsstr(m_lpCmdLine, L"-fuzz "))
			{
				g_exit_after_open = true;
			}
		}

		// a file on the command line decides which directory "tags" is used
		if (!cmdInfo.m_strFileName.IsEmpty() && !PathIsRelative(cmdInfo.m_strFileName))
		{
			g_root_directory = cmdInfo.m_strFileName;
		}
		else
		{
			GetCurrentDirectory(MAX_PATH, g_root_directory.GetBuffer(MAX_PATH + 1));
			g_root_directory.ReleaseBuffer();

			if (PathIsRelative(cmdInfo.m_strFileName))
			{
				cmdInfo.m_strFileName = g_root_directory + L"\\" + cmdInfo.m_strFileName;
			}
		}

		int tags_position = g_root_directory.Find(L"\\tags");

		if (tags_position != -1 && (g_root_directory.GetLength() == tags_position + 5 || g_root_directory.GetAt(tags_position + 5) == '\\'))
		{
			g_root_directory = g_root_directory.Left(tags_position);
			SetCurrentDirectory(g_root_directory);
		}

		if (true)
		{
			multi_tag_template = match_debug_new(632) CMultiDocTemplate(IDR_MULTI_TAG, RUNTIME_CLASS(multi_tag_document), RUNTIME_CLASS(multi_tag_frame), RUNTIME_CLASS(CIHATEMFCGridView));
			tag_template = match_debug_new(638) CMultiDocTemplate(IDR_FIELD_DIALOG, RUNTIME_CLASS(tag_document), RUNTIME_CLASS(tag_frame), RUNTIME_CLASS(tag_view));
			bitmap_template = match_debug_new(644) CMultiDocTemplate(IDR_BITMAP, RUNTIME_CLASS(bitmap_view_doc), RUNTIME_CLASS(CMDIChildWnd), RUNTIME_CLASS(bitmap_view));

			if (tag_template && multi_tag_template)
			{
				AddDocTemplate(tag_template);
				AddDocTemplate(multi_tag_template);

				guerilla_frame* frame = match_debug_new(688) guerilla_frame;

				if (frame)
				{
					if (frame->LoadFrame(IDR_GUERILLA))
					{
						frame->ShowWindow(SW_SHOWMAXIMIZED);
						frame->UpdateWindow();
						m_pMainWnd = frame;
						window_globals.hWnd = *frame;
						window_globals.hInstance = AfxGetInstanceHandle();

						progress_set_custom_callbacks(&g_progress_callbacks);

						c_ansi_string cmd_line_downmixed(m_lpCmdLine, csstrnlen(m_lpCmdLine, MAX_PATH));

						if (!cmd_line_downmixed.failed())
						{
							shell_initialize(cmd_line_downmixed.c_str());
						}
						else
						{
							shell_initialize("");
						}

						tags_interface::initialize();

						if (!rasterizer_is_initialized())
						{
							game_initialize();
							load_workspace(L"prefs\\guerilla.cfg");

							if (cmdInfo.m_nShellCommand != CCommandLineInfo::FileNew)
							{
								CString file_extension;

								file_extension = cmdInfo.m_strFileName.Right(csstrnlen(cmdInfo.m_strFileName, MAX_PATH) - cmdInfo.m_strFileName.ReverseFind('.'));

								if (editor_can_open_tag_extension(c_string_converter(file_extension.GetBuffer()).get_utf8()))
								{
									// the choice of registers behind it shows a logical operator whose value nobody uses; what stood there is not known
									(void)(ProcessShellCommand(cmdInfo) || false);
								}
								else
								{
									MessageBox(NULL, c_string_resource(68).c_str(), c_string_resource(69).c_str(), MB_OK);
								}
							}
						}

						return TRUE;
					}
					else
					{
						AfxMessageBox(c_string_resource(70).c_str(), MB_ICONSTOP);
					}
					m_loading_workspace = false;
				}
				else
				{
					AfxMessageBox(c_string_resource(71).c_str(), MB_ICONSTOP);
				}
			}
			else
			{
				AfxMessageBox(c_string_resource(72).c_str(), MB_ICONSTOP);
			}
		}
		else
		{
			AfxMessageBox(c_string_resource(73).c_str(), MB_ICONSTOP);
		}
	}

	return FALSE;
}

int guerilla_application::ExitInstance()
{
	if (m_initialized)
	{
		tags_interface::dispose();

		delete bitmap_template;
		delete hud_interface_template;

		OleUninitialize();

		if (!rasterizer_is_initialized())
		{
			game_dispose();
		}
		shell_dispose();
		m_initialized = false;
	}

	return CWinApp::ExitInstance();
}

void guerilla_application::display_error(const wchar_t* error_message)
{
	if (error_message || wcslen(error_get_wide()))
	{
		MessageBox(window_globals.hWnd, c_string_resource(5198).c_str(), c_string_resource(5197).c_str(), MB_ICONHAND);
	}
}

void guerilla_application::OnFileNew()
{
	new_dialog new_box(NULL);

	if (new_box.DoModal() == IDOK)
	{
		architect_set_override_directory(c_string_converter(path_get_default_directory()).get_wide());
		architect_set_root_directory(c_string_converter(path_get_default_directory()).get_wide());

		CString end_title;

		end_title.Format(L"%d", g_new_tag_number);

		CString title(path_get_default_directory());

		PathAddBackslash(title.GetBuffer(title.GetLength() + 2));
		title.ReleaseBuffer();
		title += CString(L"tag") + end_title;
		title = title.Right(title.GetLength() - title.Find('\\') - 1);
		title.MakeLower();

		long tag_index = tags_interface::tag_new(new_box.m_group_tag, c_string_converter(title).get_wide());

		if (tag_index != NONE)
		{
			g_new_tag_number++;
			OpenDocumentFile(path_from_name_and_group(c_string_converter(title).get_utf8(), tag_group_get(new_box.m_group_tag)));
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
	c_string_resource filter(74);
	CFileDialog file_box(TRUE, NULL, NULL, OFN_ALLOWMULTISELECT | OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_ENABLESIZING, filter.c_str());
	wchar_t filenames[2600] = L"";

	file_box.GetOFN().lpstrFile = filenames;
	file_box.GetOFN().nMaxFile = NUMBEROF(filenames);
	file_box.GetOFN().lpstrInitialDir = path_get_default_directory();

	if (file_box.DoModal() == IDOK)
	{
		POSITION position = file_box.GetStartPosition();

		while (position)
		{
			CString file_to_load;
			CString file_to_load_extension;

			tag_document::import_hack = FALSE;
			file_to_load = file_box.GetNextPathName(position);
			file_to_load_extension = file_to_load.Right(file_to_load.GetLength() - file_to_load.ReverseFind('.'));

			if (editor_can_open_tag_extension(c_string_converter(file_to_load_extension.GetBuffer()).get_utf8()))
			{
				OpenDocumentFile(file_to_load);
			}
			else
			{
				MessageBox(NULL, c_string_resource(75).c_str(), c_string_resource(69).c_str(), MB_OK);
			}
		}
	}
}

/* Empty; it is one of the commands between OnFileOpen and should_save_silently in 2004. */
void guerilla_application::OnFileXSync()
{
}

bool guerilla_application::should_save_silently()
{
	return m_save_silently;
}

void guerilla_application::OnAbout()
{
	about_dialog about_box(NULL);

	about_box.DoModal();
}

int path_to_name_and_group(wchar_t const* path, CString& name, tag_group const** group)
{
	name = path;

	if (name.Find(L"\\tags\\") != -1)
	{
		name = name.Right(name.GetLength() - name.Find(L"\\tags\\") - 6);
	}
	else
	{
		return FALSE;
	}

	*group = NULL;

	wchar_t* extension = PathFindExtension(name.GetBuffer());

	if (*extension)
	{
		*group = tags_interface::find_tag_group(c_string_converter(extension + 1).get_utf8());
	}

	PathRemoveExtension(name.GetBuffer());

	return *group != NULL;
}

/* an ATL string as one of MFC; the name is a guess */
static CString string_to_afx_string(CAtlStringW string)
{
	CString afx_string(static_cast<LPCWSTR>(string));

	return afx_string;
}

CString path_from_name_and_group(char const* name, tag_group const* group)
{
	CAtlStringA path;
	CAtlStringA tag_name("tags\\");

	tag_name += name;

	if (group)
	{
		tag_name += '.';
		tag_name += group->name;
	}

	char* path_temp = path.GetBuffer(MAX_PATH);
	wchar_t tag_name_wide[MAX_PATH];
	wchar_t path_temp_wide[MAX_PATH];

	if (!MultiByteToWideChar(CP_UTF8, 0, tag_name, -1, tag_name_wide, NUMBEROF(tag_name_wide)))
	{
		match_assert(SOURCE_FILE, 1212, false);
	}

	if (!MultiByteToWideChar(CP_UTF8, 0, path_temp, -1, path_temp_wide, NUMBEROF(path_temp_wide)))
	{
		match_assert(SOURCE_FILE, 1216, false);
	}

	if (!architect_find_file(tag_name_wide, path_temp_wide))
	{
		architect_get_personal_directory(path_temp_wide, NUMBEROF(path_temp_wide));

		if (!WideCharToMultiByte(CP_UTF8, 0, path_temp_wide, -1, path_temp, MAX_PATH, NULL, NULL))
		{
			match_assert(SOURCE_FILE, 1226, false);
		}

		path.ReleaseBuffer();
		path.MakeLower();
		path += "\\tags\\";
		path += name;

		if (group)
		{
			path += '.';
			path += group->name;
		}
	}
	else
	{
		if (!WideCharToMultiByte(CP_UTF8, 0, path_temp_wide, -1, path_temp, MAX_PATH, NULL, NULL))
		{
			match_assert(SOURCE_FILE, 1249, false);
		}

		path.ReleaseBuffer();
	}

	return string_to_afx_string(c_converted_string(path));
}

void path_set_relative_path(wchar_t const* path)
{
	CString name;
	tag_group const* group;

	if (path_to_name_and_group(path, name, &group))
	{
		name.Insert(0, L"tags\\");
		name = name.Left(name.ReverseFind('\\'));
	}
	else
	{
		name = L"tags\\";
	}

	g_default_directory = name;
}

static LPCTSTR path_get_default_directory()
{
	return g_default_directory;
}

CString path_get_default_directory(unsigned long group_tag)
{
	CString default_tag_path;
	tag_group const* group = tag_group_get(group_tag);

	if (group && group->default_directory)
	{
		// default_directory is a string of char, as in the original
		default_tag_path.Format(L"tags\\%s", group->default_directory);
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

void guerilla_application::refresh_tag(char const* path)
{
}

void guerilla_application::OnFileRefresh()
{
	POSITION pos = tag_template->GetFirstDocPosition();

	while (pos)
	{
		CDocument* document = tag_template->GetNextDoc(pos);

		if (document->IsKindOf(RUNTIME_CLASS(tag_document)))
		{
			tag_document* refreshed_document = static_cast<tag_document*>(document);

			refreshed_document->synchronize_block_states(FALSE);
		}
	}
}

void guerilla_application::OnFileExportAll()
{
}

CDocument* guerilla_application::OpenDocumentFile(LPCTSTR lpszFileName)
{
	tag_group const* group = NULL;
	CString tag_name;
	CDocument* document = NULL;
	c_string_converter lpszFileName_resolved(lpszFileName);

	architect_set_override_directory(c_string_converter(lpszFileName).get_wide());

	explorer_tree_bar* explorer = &static_cast<guerilla_frame*>(m_pMainWnd)->m_explorer;

	if (path_to_name_and_group(lpszFileName_resolved.get_wide(), tag_name, &group))
	{
		errors_clear();

		long tag_index = tags_interface::tag_open_weak(group->group_tag, c_string_converter(tag_name).get_wide());

		if (g_exit_after_open)
		{
			exit(0);
		}

		if (tag_index != NONE)
		{
			const s_tag_template_definition* template_definition = tag_template_definition_get(group->group_tag);

			if (((GetKeyState(VK_MENU) & 0x8000) != 0) != (template_definition && TEST_FLAG(template_definition->flags, 0)))
			{
				multi_tag_document* multi_document = NULL;
				CString multi_tag_name = tag_path_to_edit_grid_path(lpszFileName_resolved.get_wide());

				multi_tag_name += L".multi_tag";
				multi_document = static_cast<multi_tag_document*>(CWinApp::OpenDocumentFile(multi_tag_name));

				if (multi_document)
				{
					explorer->add_custom_root(lpszFileName);
					multi_document->open_tag(lpszFileName_resolved.get_wide());
					document = multi_document;
				}
			}
			else
			{
				document = CWinApp::OpenDocumentFile(lpszFileName_resolved.get_wide());
				explorer->add_custom_root(lpszFileName);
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
		document = CWinApp::OpenDocumentFile(lpszFileName_resolved.get_wide());
		explorer->add_custom_root(lpszFileName);
	}

	return document;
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

BOOL guerilla_application::OnIdle(LONG count)
{
	BOOL done = !CWinApp::OnIdle(count);

	if (done && count && m_pMainWnd)
	{
		done = static_cast<guerilla_frame*>(m_pMainWnd)->update_idle();
		tags_interface_reload_changed_tags();
		g_active_idle_handlers.erase(
			std::remove_if(g_active_idle_handlers.begin(), g_active_idle_handlers.end(), boost::bind(&idle_handler::update_idle, _1)),
			g_active_idle_handlers.end());
		done = done && g_active_idle_handlers.empty();
	}

	if (done)
	{
		g_active_idle_handlers = g_idle_handlers;
	}

	return !done;
}

BOOL guerilla_application::OnDDECommand(LPTSTR command)
{
	return CWinApp::OnDDECommand(command);
}

CString extract_file_name(IDataObject* data_object, long index)
{
	CString drop_data;
	CComPtr<IMalloc> shell_malloc;

	if (SHGetMalloc(&shell_malloc) != NOERROR)
	{
		return L"";
	}

	CComPtr<IShellFolder> desktop;

	if (SHGetDesktopFolder(&desktop) != NOERROR)
	{
		return L"";
	}

	CComQIPtr<IDataObject> srpDataObj(data_object);
	FORMATETC format;
	ULONG count;
	CLIPFORMAT shell_format = RegisterClipboardFormat(CFSTR_SHELLIDLIST);
	CComPtr<IEnumFORMATETC> srpFormatEnum;

	srpDataObj->EnumFormatEtc(DATADIR_GET, &srpFormatEnum);
	srpFormatEnum->Reset();

	while (SUCCEEDED(srpFormatEnum->Next(1, &format, &count)) && count)
	{
		CString clip_format;

		clip_format.ReleaseBuffer(GetClipboardFormatName(format.cfFormat, clip_format.GetBuffer(MAX_PATH), MAX_PATH));

		if (format.cfFormat == shell_format)
		{
			STGMEDIUM stg;

			srpDataObj->GetData(&format, &stg);
			match_assert(SOURCE_FILE, 1831, stg.tymed==TYMED_HGLOBAL);

			CIDA* id_lists = static_cast<CIDA*>(GlobalLock(stg.hGlobal));
			STRRET ret;

			{
				LPCITEMIDLIST folder_id_list = (LPCITEMIDLIST)((char*)id_lists + id_lists->aoffset[0]);
				CComPtr<IShellFolder> parent_folder;

				HRESULT result = desktop->BindToObject(folder_id_list, NULL, IID_IShellFolder, (void**)&parent_folder);

				if (FAILED(result))
				{
					parent_folder = desktop;
				}

				LPCITEMIDLIST id_list = (LPCITEMIDLIST)((char*)id_lists + id_lists->aoffset[index + 1]);

				result = parent_folder->GetDisplayNameOf(id_list, SHGDN_FORPARSING, &ret);
			}

			switch (ret.uType)
			{
			case STRRET_CSTR:
				// the arguments are the wrong way round in the original, too
				lstrcpynA(ret.cStr, c_string_converter(drop_data.GetBuffer(MAX_PATH)).get_utf8(), MAX_PATH);
				drop_data.ReleaseBuffer();
				break;
			case STRRET_OFFSET:
				match_assert(SOURCE_FILE, 1858, FALSE);
				break;
			case STRRET_WSTR:
				drop_data = ret.pOleStr;
				shell_malloc->Free(ret.pOleStr);
				break;
			default:
				match_unreachable(SOURCE_FILE, 1867);
				break;
			}

			GlobalUnlock(stg.hGlobal);
			ReleaseStgMedium(&stg);
			break;
		}
	}

	return drop_data;
}

BOOL check_xbox_connection(bool choose_xbox)
{
	return TRUE;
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

void guerilla_application::OnFileLoadWorkspace()
{
	CFileDialog file_box(TRUE, NULL, NULL, OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_ENABLESIZING, c_string_resource(76).c_str());

	file_box.GetOFN().lpstrInitialDir = L".";
	file_box.GetOFN().lpstrFile = match_debug_new(1912) wchar_t[256];
	match_vassert(SOURCE_FILE, 1913, file_box.GetOFN().lpstrFile!=NULL, "file_box.m_ofn.lpstrFile!=NULL");
	file_box.GetOFN().lpstrFile[0] = L'\0';
	file_box.GetOFN().nMaxFile = 255;
	file_box.GetOFN().lpstrDefExt = L"cfg";

	if (file_box.DoModal() == IDOK)
	{
		load_workspace(file_box.GetFileName());
	}

	delete[] file_box.GetOFN().lpstrFile;
}

void guerilla_application::OnFileSaveWorkspace()
{
	CFileDialog file_box(FALSE, NULL, NULL, OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_ENABLESIZING, c_string_resource(76).c_str());

	file_box.GetOFN().lpstrInitialDir = L".";
	file_box.GetOFN().lpstrFile = match_debug_new(1931) wchar_t[256];
	match_vassert(SOURCE_FILE, 1932, file_box.GetOFN().lpstrFile!=NULL, "file_box.m_ofn.lpstrFile!=NULL");
	file_box.GetOFN().lpstrFile[0] = L'\0';
	file_box.GetOFN().nMaxFile = 255;
	file_box.GetOFN().lpstrDefExt = L"cfg";

	if (file_box.DoModal() == IDOK)
	{
		save_workspace(file_box.GetFileName());
	}

	delete[] file_box.GetOFN().lpstrFile;
}

void guerilla_application::load_workspace(CString path)
{
	m_loading_workspace = true;

	try
	{
		structured_resource_document preferences(c_string_converter(path).get_wide());
		structured_resource_node const* node = preferences.load_data();

		if (node)
		{
			try
			{
				structured_resource_node const& guerilla_node = (*node)[L"GUERILLA"];

				// 2004 reads the settings of the source control here
				try
				{
				}
				catch (std::exception const&)
				{
				}
			}
			catch (std::exception const&)
			{
			}

			static_cast<guerilla_frame*>(m_pMainWnd)->load_preferences(*node);
			import_command_history_load(*node);
			tool_command_history_load(*node);
		}
	}
	catch (std::exception const&)
	{
		DeleteFile(path);
	}

	m_loading_workspace = false;
}

void guerilla_application::save_workspace(CString path)
{
	s_file_reference prefs_file;

	file_reference_create_from_path(&prefs_file, c_string_converter(path).get_utf8(), false);

	if (!file_exists(&prefs_file))
	{
		file_create_parent_directories_if_not_present(&prefs_file);
	}

	try
	{
		structured_resource_document preferences(c_string_converter(path).get_wide());
		structured_resource_node& node = preferences.edit_data();

		static_cast<guerilla_frame*>(m_pMainWnd)->save_preferences(node);
		import_command_history_save(node);
		tool_command_history_save(node);
		preferences.save_data();
	}
	catch (std::exception const&)
	{
	}
}

void guerilla_application::save_current_workspace()
{
	save_workspace(L"prefs\\guerilla.cfg");
}

/* Empty; which command of 2004 it was is a guess. */
void guerilla_application::OnFileFixDependencies()
{
}

void find_and_open_referrent_tags(unsigned long group_tag, char const* name)
{
}

static void guerilla_progress_new(wchar_t const* description, void* user_data)
{
	match_assert(SOURCE_FILE, 2142, user_data);

	CProgressWnd** window = static_cast<CProgressWnd**>(user_data);

	*window = match_debug_new(2145) CProgressWnd(AfxGetMainWnd(), description, TRUE);
	(*window)->EnableCancelButton(FALSE);
	(*window)->SetRange(0, 100);
}

static void guerilla_progress_update(wchar_t const* description, wchar_t const* optional_description, real percent, void* user_data)
{
	match_assert(SOURCE_FILE, 2156, user_data);

	CProgressWnd** window = static_cast<CProgressWnd**>(user_data);

	(*window)->SetText(optional_description ? optional_description : L"");
	(*window)->SetPos(percent);
}

static void guerilla_progress_done(wchar_t const* description, void* user_data)
{
	match_assert(SOURCE_FILE, 2171, user_data);

	CProgressWnd** window = static_cast<CProgressWnd**>(user_data);

	delete *window;
	*window = NULL;
}

CString extract_text_from_data_object(IDataObject* data_object)
{
	CString text;
	CComPtr<IDataObject> srpDataObj(data_object);

	if (srpDataObj)
	{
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
			char const* clipboard_text = static_cast<char const*>(GlobalLock(stg.hGlobal));

			text = clipboard_text;
			GlobalUnlock(stg.hGlobal);
			ReleaseStgMedium(&stg);
		}
		else
		{
			text = extract_file_name(srpDataObj, 0);

			tag_field field = { _field_tag_reference, "", NULL };
			CString true_name;
			tag_group const* group;

			if (path_to_name_and_group(c_string_converter(text).get_wide(), true_name, &group))
			{
				CStringA true_nameA(c_string_converter(true_name).get_utf8());
				wchar_t local_temporary[256];
				tag_reference temp_reference = { 0 };

				temp_reference.group_tag = group->group_tag;
				temp_reference.name = true_nameA.GetBuffer(MAX_PATH);
				temp_reference.index = NONE;
				temp_reference.name_length = 0;
				text = format_field_name(NONE, &field, &temp_reference, NULL, local_temporary, 255, true, ',');
				true_nameA.ReleaseBuffer();
			}
		}
	}

	return text;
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
			csstrnzcpy(static_cast<wchar_t*>(GlobalLock(memory)), text, text_size);
			GlobalUnlock(memory);
			SetClipboardData(CF_UNICODETEXT, memory);
		}
		CloseClipboard();
	}
}

CString get_text_from_clipboard()
{
	CComPtr<IDataObject> srpDataObj;

	OleGetClipboard(&srpDataObj);

	return extract_text_from_data_object(srpDataObj);
}

/* the most bytes that a block with all the blocks and data in its elements can have; the name is a guess, and nothing calls it */
__int64 tag_block_get_maximum_size(tag_block_definition const* definition)
{
	__int64 size = definition->maximum_element_count * definition->current_field_set->element_size;
	tag_field_scan_state state;

	tag_field_scan_state_new(&state, definition->current_field_set->field_ptr, NULL);
	tag_field_scan_state_add_field_type(&state, _field_block);
	tag_field_scan_state_add_field_type(&state, _field_data);

	while (tag_field_scan(&state))
	{
		switch (state.field->type)
		{
		case _field_block:
			size += tag_block_get_maximum_size(static_cast<tag_block_definition const*>(state.field->definition));
			break;
		case _field_data:
			size += static_cast<tag_data_definition const*>(state.field->definition)->maximum_size;
			break;
		}
	}

	return size;
}

bool tag_get_new_name(unsigned long group_tag, char const* name, CString& out_name, CString& out_path)
{
	bool success = false;
	tag_group const* group = tag_group_get(group_tag);

	match_assert(SOURCE_FILE, 2369, group);

	CString filter = CString(group->name) + L" " + c_string_resource(77).c_str() + CString("|*.") + CString(group->name) + CString(L"||");
	CFileDialog file_box(FALSE, c_string_converter(group->name).get_wide(), path_from_name_and_group(name, group), OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_ENABLESIZING | OFN_OVERWRITEPROMPT, filter);

	if (file_box.DoModal() == IDOK)
	{
		tag_group const* test_group;
		CString new_name;

		if (path_to_name_and_group(c_string_converter(file_box.GetPathName()).get_wide(), new_name, &test_group))
		{
			if (test_group == group)
			{
				out_name = new_name;
				out_path = file_box.GetPathName();
				success = true;
			}
			else
			{
				AfxMessageBox(c_string_resource(78).c_str(), MB_ICONSTOP);
			}
		}
		else
		{
			AfxMessageBox(c_string_resource(79).c_str(), MB_ICONSTOP);
		}
	}

	return success;
}

/* Empty; which command of 2004 it was is a guess. */
void guerilla_application::OnFileRunTool()
{
}

void guerilla_application::OnHelpContents()
{
	wchar_t toolsDir[MAX_PATH];

	if (!architect_get_tools_directory(toolsDir, NUMBEROF(toolsDir)))
	{
		return;
	}

	ShellExecute(GetActiveWindow(), L"open", L"halo 2 map editor.chm", NULL, toolsDir, SW_SHOW);
}
