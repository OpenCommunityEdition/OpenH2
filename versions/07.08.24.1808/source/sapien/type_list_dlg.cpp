/* ---------- headers */

#include "stdafx.h"

#include "architect/h2alang/h2alang.h"
#include "sapien/editor_can_edit.h"
#include "sapien/editor.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/editor_save.h"
#include "sapien/editor_scenario_palette.h"
#include "sapien/type_list_dlg.h"
#include "sapien/tag_block_interface.h"

#include "math/real_math.h"
#include "memory/array.h"
#include "sapien/bit_vector.h"
#include "objects/object_placement.h"
#include "objects/object_types.h"
#include "scenario/scenario.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "toolbox/tag_helpers.h"

#include <shlwapi.h>

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\type_list_dlg.cpp"

/* ---------- code */

static inline char const *tag_name_get_file_name(char const *name)
{
	char const *file_name = strrchr(name, '\\');

	if (!file_name)
	{
		file_name = name;
	}
	else
	{
		file_name++;
	}

	return file_name;
}

CTypeListDlg::CTypeListDlg(tag_block &new_palette, char const *new_extension, unsigned long new_tag_group, int new_dialog_id) :
	IDD(new_dialog_id),
	extension(new_extension),
	tag_group(new_tag_group)
{
	match_line_base(19);

	match_assert(THIS_FILE, __LINE__Var + 3, new_tag_group!=NONE);
	palette.set_block(&new_palette);
	match_assert(THIS_FILE, __LINE__Var + 5, extension);
}

CTypeListDlg::CTypeListDlg()
{
}

void CTypeListDlg::initialize(tag_block &new_palette, char const *new_extension, unsigned long new_tag_group, int new_dialog_id)
{
	match_line_base(32);
	match_assert(THIS_FILE, __LINE__Var + 1, new_tag_group!=NONE);

	void const *base_address = (void const *)1;
	c_tag_field_scanner reference_scanner(new_palette.definition->current_field_set->field_ptr, base_address);

	reference_scanner.add_scan_type(_field_tag_reference);

	if (reference_scanner.next())
	{
		match_vassert(THIS_FILE, __LINE__Var + 10, pointer_difference(base_address, reference_scanner.address()) == 0, "tag block does not have a tag reference as its first field");
	}
	else
	{
		match_vassert(THIS_FILE, __LINE__Var + 14, false, "tag block does not have a tag reference as its first field");
	}

	palette.set_block(&new_palette);
	extension = new_extension;
	IDD = new_dialog_id;
	tag_group = new_tag_group;
	match_assert(THIS_FILE, __LINE__Var + 22, extension);
}

/* The next three are those of CDialogImpl, for a dialog whose IDD is a member. */
INT_PTR CTypeListDlg::DoModal(HWND hWndParent, LPARAM dwInitParam)
{
	match_line_base(58);
	match_atlassert(THIS_FILE, __LINE__Var + 1, m_hWnd == 0);

	_Module.AddCreateWndData(&m_thunk.cd, (CDialogImplBaseT<CWindow> *)this);
	m_bModal = true;

	return ::DialogBoxParam(_Module.GetResourceInstance(), MAKEINTRESOURCE(IDD), hWndParent, StartDialogProc, dwInitParam);
}

BOOL CTypeListDlg::EndDialog(int nRetCode)
{
	match_line_base(69);
	match_atlassert(THIS_FILE, __LINE__Var + 1, ::IsWindow(m_hWnd));
	match_atlassert(THIS_FILE, __LINE__Var + 2, m_bModal);

	return ::EndDialog(m_hWnd, nRetCode);
}

HWND CTypeListDlg::Create(HWND hWndParent, LPARAM dwInitParam)
{
	match_line_base(77);
	match_atlassert(THIS_FILE, __LINE__Var + 1, m_hWnd == 0);

	_Module.AddCreateWndData(&m_thunk.cd, (CDialogImplBaseT<CWindow> *)this);
	m_bModal = false;

	HWND hWnd = ::CreateDialogParam(_Module.GetResourceInstance(), MAKEINTRESOURCE(IDD), hWndParent, StartDialogProc, dwInitParam);

	match_atlassert(THIS_FILE, __LINE__Var + 8, m_hWnd == hWnd);

	return hWnd;
}

BOOL CTypeListDlg::PreTranslateMessage(MSG *pMsg)
{
	return ::IsDialogMessage(m_hWnd, pMsg);
}

LRESULT CTypeListDlg::OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	if (IDD == IDD_TYPE_LIST)
	{
		CRect rect;

		if (!editor_get_registry_data(_T("type_list_rect"), &rect))
		{
			CenterWindow(GetParent());
		}
		else
		{
			MoveWindow(&rect);
		}
	}

	GetDlgItem(IDC_ADD_TYPE).SetWindowText(c_string_resource(31).c_str());
	GetDlgItem(IDC_DELETE_TYPE).SetWindowText(c_string_resource(34).c_str());
	GetDlgItem(IDC_EDIT_TYPE).SetWindowText(c_string_resource(4700).c_str());

	struct tag_group const *group = tag_group_get(tag_group);

	if (group && group->default_directory)
	{
		csnzprintf(directory, sizeof(directory), "tags\\%s", group->default_directory);
	}
	else
	{
		CString key(extension);
		int length = MAX_PATH;

		key += " directory";

		CString directoryT;

		if (!editor_get_registry_string(key, directoryT.GetBuffer(length), &length))
		{
			directory[0] = '\0';
			directoryT = "";
		}
		directoryT.ReleaseBuffer();
		csstrnzcpy(directory, c_string_converter(directoryT).get_utf8(), length);
	}

	CMessageLoop *message_loop = _Module.GetMessageLoop();

	message_loop->AddMessageFilter(this);
	refresh_list(true);
	SetWindowText(c_string_converter(extension).get_wide());
	unknown_138 = NONE;

	return 1;
}

LRESULT CTypeListDlg::OnShowWindow(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	bool can_edit = editor_can_edit_block(global_scenario_index, global_editor_facade->get_root_block_interface()->resolve_block_reference(palette.get_block()->definition));

	::EnableWindow(GetDlgItem(IDC_ADD_TYPE), can_edit);
	::EnableWindow(GetDlgItem(IDC_DELETE_TYPE), can_edit);

	return 0;
}

LRESULT CTypeListDlg::OnDeleteType(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	CListViewCtrl type_list = GetDlgItem(IDC_TYPE_LIST);

	long palette_count = palette.size();
	bit_vector selected_items(palette_count);

	for (long deleted_index = 0; deleted_index < palette_count; deleted_index++)
	{
		long index = palette_count - deleted_index - 1;

		bool selected = type_list.GetItemState(index, LVIS_SELECTED) != 0;

		if (selected)
		{
			type_list.DeleteItem(index);
			selected_items.set_flag(index, true);
		}
	}

	editor_delete_block_elements(global_scenario_index, palette.get_block(), selected_items);
	editor_set_modified(global_scenario_index, true);
	global_editor_facade->reset_views(false);

	return 1;
}

void CTypeListDlg::add_selected_tags_to_palette(OPENFILENAME const &ofn)
{
	match_line_base(197);

	TCHAR *file_names = ofn.lpstrFile;
	TCHAR path[MAX_PATH];
	TCHAR path_to[MAX_PATH];
	TCHAR temp_dir[MAX_PATH];

	match_assert(THIS_FILE, __LINE__Var + 7, file_names[ofn.nFileOffset-1]=='\0'||file_names[ofn.nFileOffset-1]=='\\');
	file_names[ofn.nFileOffset - 1] = '\0';

	GetCurrentDirectory(MAX_PATH, temp_dir);
	csstrnzcpy(path, c_string_converter(editor_current_directory()).get_wide(), MAX_PATH);
	SetCurrentDirectory(path);
	PathRelativePathTo(path_to, path, FILE_ATTRIBUTE_DIRECTORY, file_names, 0);
	_wcslwr_s(path_to, MAX_PATH);

	if (wcsstr(path_to, L".\\tags") == path_to)
	{
		csstrnzcpy(directory, c_string_converter(path_to).get_utf8(), MAX_PATH);

		CListViewCtrl type_list = GetDlgItem(IDC_TYPE_LIST);
		CString dir(c_string_converter(directory).get_wide() + wcslen(L".\\tags\\"));
		TCHAR *file_name = file_names + wcslen(file_names) + 1;
		bool wrong_type = false;
		bool load_failed = false;

		if (*file_name == '\\')
		{
			file_name++;
		}

		while (*file_name)
		{
			char name[MAX_PATH];

			csstrnzcpy(name, "", sizeof(name));
			if (dir.GetLength())
			{
				csstrnzcpy(name, c_string_converter(dir).get_utf8(), sizeof(name));
				csstrnzcat(name, "\\", sizeof(name));
			}
			csstrnzcat(name, c_string_converter(file_name).get_utf8(), sizeof(name));

			char *tag_extension = strrchr(name, '.');

			if (tag_extension && csstricmp(tag_extension + 1, extension) == 0
				|| ::MessageBox(NULL, c_string_resource(2115).c_str(), c_string_resource(585).c_str(), MB_YESNO) == IDYES)
			{
				*tag_extension = '\0';

				long index = palette.append();

				if (index != NONE)
				{
					tag_reference_set(&palette[index].reference, tag_group, name);
					if (resolve_tag_reference(&palette[index].reference))
					{
						type_list.InsertItem(index, c_string_converter(tag_name_get_file_name(palette[index].reference.name)).get_wide());
						editor_set_modified(global_scenario_index, true);
					}
					else
					{
						load_failed = true;
						palette.remove(index);
					}
				}
				else
				{
					MessageBox(c_string_resource(2116).c_str(), c_string_resource(585).c_str(), MB_OK);
					break;
				}

				*tag_extension = '.';
			}
			else
			{
				wrong_type = true;
			}

			file_name += wcslen(file_name) + 1;
		}

		c_string_resource e_cant_add_all_tags(2117);
		c_string_resource e_some_tags_no_load(2118);
		c_string_resource e_conflict_with_palette_type(2119);
		c_string_resource e_contact_programmer(2120);
		CString buffer(e_cant_add_all_tags.c_str());
		bool show_message = false;

		if (load_failed)
		{
			show_message = true;
			buffer += e_some_tags_no_load.c_str();
		}
		if (wrong_type)
		{
			show_message = true;
			buffer += e_conflict_with_palette_type.c_str();
		}
		if (show_message)
		{
			buffer += e_contact_programmer.c_str();
			MessageBox(buffer, c_string_resource(585).c_str(), MB_OK);
		}
	}

	SetCurrentDirectory(temp_dir);
}

UINT CALLBACK CTypeListDlg::OFNHookProc(HWND hdlg, UINT uiMsg, WPARAM wParam, LPARAM lParam)
{
	match_line_base(321);

	switch (uiMsg)
	{
		case WM_INITDIALOG:
		{
			HWND parent = ::GetParent(hdlg);

			CommDlg_OpenSave_SetControlText(parent, IDOK, c_string_resource(5152).c_str());
			CommDlg_OpenSave_SetControlText(parent, IDCANCEL, c_string_resource(5153).c_str());
			::DestroyWindow(::GetDlgItem(hdlg, IDC_ADD_TYPE));
			break;
		}

		case WM_NOTIFY:
		{
			OFNOTIFY *notification = (OFNOTIFY *)lParam;

			switch (notification->hdr.code)
			{
				case CDN_FILEOK:
				{
					CTypeListDlg *dlg = (CTypeListDlg *)notification->lpOFN->lCustData;
					HWND old_window = dlg->Detach();

					dlg->Attach(hdlg);
					dlg->add_selected_tags_to_palette(*notification->lpOFN);
					dlg->refresh_list(false);
					dlg->Detach();
					dlg->Attach(old_window);
					::SetWindowLong(hdlg, DWL_MSGRESULT, 1);

					return 1;
					break;
				}

				case CDN_INITDONE:
				{
					CTypeListDlg *dlg = (CTypeListDlg *)notification->lpOFN->lCustData;
					HWND old_window = dlg->Detach();

					dlg->Attach(hdlg);
					dlg->refresh_list(true);
					dlg->Detach();
					dlg->Attach(old_window);
					::SetWindowLong(hdlg, GWL_USERDATA, notification->lpOFN->lCustData);
					break;
				}
			}
		}

		case WM_COMMAND:
		{
			switch (LOWORD(wParam))
			{
				case IDC_DELETE_TYPE:
				{
					CTypeListDlg *dlg = (CTypeListDlg *)::GetWindowLong(hdlg, GWL_USERDATA);
					BOOL retval = 1;

					match_assert(THIS_FILE, __LINE__Var + 54, dlg);

					HWND old_window = dlg->Detach();

					dlg->Attach(hdlg);
					dlg->OnDeleteType(HIWORD(wParam), LOWORD(wParam), (HWND)lParam, retval);
					dlg->Detach();
					dlg->Attach(old_window);

					return retval;
				}
			}
			break;

		}
	}

	return 0;
}

LRESULT CTypeListDlg::OnAddType(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	TCHAR tag_filter[MAX_PATH] = _T("");
	long filter_length = _snwprintf_s(tag_filter, NUMBEROF(tag_filter), NUMBEROF(tag_filter), c_string_resource(5154).c_str(), c_string_converter(extension).get_wide());

	filter_length++;

	if (filter_length < NUMBEROF(tag_filter))
	{
		filter_length += _snwprintf_s(&tag_filter[filter_length], NUMBEROF(tag_filter) - filter_length, NUMBEROF(tag_filter) - filter_length, L"*.%s", c_string_converter(extension).get_wide());
		filter_length++;
	}

	tag_filter[MIN(filter_length, MAX_PATH - 1)] = '\0';

	TCHAR file_names[2600] = _T("");
	TCHAR directoryT[MAX_PATH];

	csstrnzcpy(directoryT, c_string_converter(directory).get_wide(), NUMBEROF(directoryT));

	CFileDialog file_box(TRUE, c_string_converter(extension).get_wide(), NULL, OFN_FILEMUSTEXIST | OFN_ALLOWMULTISELECT | OFN_ENABLETEMPLATE | OFN_ENABLEHOOK | OFN_NOCHANGEDIR | OFN_HIDEREADONLY, tag_filter);

	file_box.m_ofn.lpstrInitialDir = directoryT;
	file_box.m_ofn.lpstrFile = file_names;
	file_box.m_ofn.nMaxFile = sizeof(file_names);
	file_box.m_ofn.lpTemplateName = MAKEINTRESOURCE(IDD_TYPE_LIST_EMBEDDED);
	file_box.m_ofn.lpfnHook = OFNHookProc;
	file_box.m_ofn.lCustData = (LPARAM)this;
	file_box.DoModal();
	refresh_list(false);

	return 0;
}

void CTypeListDlg::refresh_list(bool create_columns)
{
	match_line_base(435);

	CListViewCtrl type_list = GetDlgItem(IDC_TYPE_LIST);
	long index = 0;

	match_assert(THIS_FILE, __LINE__Var + 4, type_list);
	type_list.DeleteAllItems();

	long object_type = object_type_from_group_tag(tag_group);

	if (create_columns)
	{
		CRect rect;

		type_list.GetClientRect(&rect);
		type_list.InsertColumn(0, c_string_resource(2113).c_str(), LVCFMT_LEFT, rect.Width() - (object_type != NONE ? 100 : 0), -1);
		if (object_type != NONE)
		{
			type_list.InsertColumn(1, c_string_resource(2114).c_str(), LVCFMT_LEFT, 80, 0);
		}
	}

	long palette_count = palette.size();

	for (index = 0; index < palette_count; index++)
	{
		c_string_converter str(tag_name_get_file_name(palette[index].reference.name));

		type_list.InsertItem(index, str.get_wide());
	}

	if (object_type != NONE)
	{
		tag_block const *scenario_datums = scenario_get_object_type_scenario_datums(global_scenario_get(), (e_object_type)object_type, NULL);
		array_template<long> palette_counts;

		palette_counts.resize(palette.size());
		for (index = 0; index < scenario_datums->count; index++)
		{
			short const *palette_index = (short const *)tag_block_get_element(scenario_datums, index);

			if (*palette_index != NONE)
			{
				palette_counts.element(*palette_index)++;
			}
		}

		for (index = 0; index < palette_count; index++)
		{
			CString count_string;

			count_string.Format(_T("%d"), palette_counts.element(index));
			type_list.SetItem(index, 1, LVIF_TEXT, count_string, 0, 0, 0, 0);
		}
	}
}

LRESULT CTypeListDlg::OnCloseCmd(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	if (IDD == IDD_TYPE_LIST)
	{
		CRect rect;

		GetWindowRect(&rect);
		editor_set_registry_data(_T("type_list_rect"), rect);
		global_editor_facade->reset_views(false);
	}

	{
		CString key(extension);

		key += _T(" directory");
		editor_set_registry_string(key, c_string_converter(directory).get_wide());
	}

	if (IDD == IDD_TYPE_LIST)
	{
		EndDialog(wID);
	}

	_Module.GetMessageLoop()->RemoveMessageFilter(this);

	return 0;
}
