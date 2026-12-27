/* ---------- headers */

#include "stdafx.h"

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

#define THIS_FILE ".\\type_list_dlg.cpp"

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

BOOL CTypeListDlg::PreTranslateMessage(MSG *pMsg)
{
	return IsDialogMessage(pMsg);
}

void CTypeListDlg::initialize(tag_block &new_palette, char const *new_extension, unsigned long new_tag_group, int new_dialog_id)
{
	match_assert(THIS_FILE, 30, new_tag_group!=NONE);

	c_tag_field_scanner reference_scanner(new_palette.definition->current_field_set->field_ptr, (void const *)1);

	reference_scanner.add_scan_type(_field_tag_reference);

	if (reference_scanner.next())
	{
		match_vassert(THIS_FILE, 39, (char const *)reference_scanner.address() - (char const *)1 == 0, "tag block does not have a tag reference as its first field");
	}
	else
	{
		match_vassert(THIS_FILE, 43, false, "tag block does not have a tag reference as its first field");
	}

	palette = &new_palette;
	extension = new_extension;
	IDD = new_dialog_id;
	tag_group = new_tag_group;
	match_assert(THIS_FILE, 51, extension);
}

LRESULT CTypeListDlg::OnShowWindow(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	tag_block_interface const *block_interface = global_editor_facade->get_root_block_interface()->resolve_block_reference(palette.block->definition);
	bool can_edit = editor_can_edit_block(global_scenario_index, block_interface);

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

	tag_block *block = palette.block;

	editor_delete_block_elements(global_scenario_index, block, selected_items);
	editor_set_modified(global_scenario_index, true);
	global_editor_facade->reset_views(false);

	return 1;
}

CTypeListDlg::CTypeListDlg() :
	palette(NULL)
{
}

void CTypeListDlg::add_selected_tags_to_palette(OPENFILENAME const &ofn)
{
	char *file_names = ofn.lpstrFile;
	char temp_dir[MAX_PATH];
	char path[MAX_PATH];
	char path_to[MAX_PATH];

	match_assert(THIS_FILE, 195, file_names[ofn.nFileOffset-1]=='\0'||file_names[ofn.nFileOffset-1]=='\\');
	file_names[ofn.nFileOffset - 1] = '\0';

	GetCurrentDirectory(MAX_PATH, temp_dir);
	csstrnzcpy(path, editor_current_directory(), MAX_PATH);
	SetCurrentDirectory(path);
	PathRelativePathTo(path_to, path, FILE_ATTRIBUTE_DIRECTORY, ofn.lpstrFile, 0);
	csstrnlwr(path_to, sizeof(path_to));

	if (strstr(path_to, ".\\tags") == path_to)
	{
		csstrnzcpy(directory, path_to, MAX_PATH);

		CListViewCtrl type_list = GetDlgItem(IDC_TYPE_LIST);
		CString dir(directory + strlen(".\\tags\\"));
		char *file_name = file_names + strlen(file_names) + 1;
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
			if (!dir.IsEmpty())
			{
				csstrnzcpy(name, dir, sizeof(name));
				csstrnzcat(name, "\\", sizeof(name));
			}
			csstrnzcat(name, file_name, sizeof(name));

			char *tag_extension = strrchr(name, '.');

			if (tag_extension && csstricmp(tag_extension + 1, extension) == 0
				|| ::MessageBox(NULL, "You are trying to import a tag that doesn't match the current object type. Do you know what you're doing?", "Hmm....", MB_YESNO) == IDYES)
			{
				*tag_extension = '\0';

				long index = palette.append();

				if (index == NONE)
				{
					MessageBox("Not all the selected tags could be added to the palette. You selected more than the palette can hold.", "Whoops...", MB_OK);
					break;
				}

				tag_reference_set(&palette[index].reference, tag_group, name);
				if (resolve_tag_reference(&palette[index].reference))
				{
					type_list.InsertItem(index, tag_name_get_file_name(palette[index].reference.name));
					editor_set_modified(global_scenario_index, true);
				}
				else
				{
					load_failed = true;
					palette.remove(index);
				}

				*tag_extension = '.';
			}
			else
			{
				wrong_type = true;
			}

			file_name += strlen(file_name) + 1;
		}

		{
			CString buffer("Not all the selected tags could be added to the palette:");
			bool show_message = false;

			if (load_failed)
			{
				show_message = true;
				buffer += "\n\tYou selected one or more files that couldn't be loaded correctly.";
			}
			if (wrong_type)
			{
				show_message = true;
				buffer += "\n\tYou selected one or more files that conflict with the palette tag type.";
			}
			if (show_message)
			{
				buffer += "\n\nContact your nearest Bungie programmer for assistance.";
				MessageBox(buffer, "Whoops", MB_OK);
			}
		}
	}

	SetCurrentDirectory(temp_dir);
}

HWND CTypeListDlg::Create(HWND parent, long parameter)
{
	return CDialogImpl<CTypeListDlg>::Create(parent, parameter);
}

void CTypeListDlg::refresh_list(bool create_columns)
{
	CListViewCtrl type_list = GetDlgItem(IDC_TYPE_LIST);

	match_assert(THIS_FILE, 422, type_list);
	type_list.DeleteAllItems();

	long object_type = object_type_from_group_tag(tag_group);

	if (create_columns)
	{
		CRect rect;

		type_list.GetClientRect(&rect);
		type_list.InsertColumn(0, "Tag", LVCFMT_LEFT, rect.right - (object_type != NONE ? 100 : 0) - rect.left, -1);
		if (object_type != NONE)
		{
			type_list.InsertColumn(1, "Count", LVCFMT_LEFT, 80, 0);
		}
	}

	long palette_count = palette.size();

	for (long index = 0; index < palette_count; index++)
	{
		type_list.InsertItem(index, tag_name_get_file_name(palette[index].reference.name));
	}

	if (object_type != NONE)
	{
		tag_block const *scenario_datums = scenario_get_object_type_scenario_datums(global_scenario_get(), (e_object_type)object_type, NULL);
		array_template<long> palette_counts;

		palette_counts.resize(palette.size());
		for (long datum_index = 0; datum_index < scenario_datums->count; datum_index++)
		{
			short const *palette_index = (short const *)tag_block_get_element(scenario_datums, datum_index);

			if (*palette_index != NONE)
			{
				palette_counts.element(*palette_index)++;
			}
		}

		for (long index = 0; index < palette_count; index++)
		{
			CString count_string;

			count_string.Format("%d", palette_counts.element(index));
			type_list.SetItem(index, 1, LVIF_TEXT, count_string, 0, 0, 0, 0);
		}
	}
}

LRESULT CTypeListDlg::OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	if (IDD == IDD_TYPE_LIST)
	{
		CRect rect;

		if (!editor_get_registry_data("type_list_rect", &rect))
		{
			CenterWindow(GetParent());
		}
		else
		{
			MoveWindow(&rect);
		}
	}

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
		if (!editor_get_registry_string(key, directory, &length))
		{
			directory[0] = '\0';
		}
	}

	CMessageLoop *message_loop = _Module.GetMessageLoop();

	message_loop->AddMessageFilter(this);
	refresh_list(true);
	SetWindowText(extension);
	unknown_138 = NONE;

	return 1;
}

UINT CALLBACK CTypeListDlg::OFNHookProc(HWND hdlg, UINT uiMsg, WPARAM wParam, LPARAM lParam)
{
	switch (uiMsg)
	{
		case WM_INITDIALOG:
		{
			HWND parent = ::GetParent(hdlg);

			CommDlg_OpenSave_SetControlText(parent, IDOK, "Add tag(s)");
			CommDlg_OpenSave_SetControlText(parent, IDCANCEL, "Done");
			::DestroyWindow(::GetDlgItem(hdlg, IDC_ADD_TYPE));
			break;
		}

		case WM_NOTIFY:
		{
			OFNOTIFY *notification = (OFNOTIFY *)lParam;

			switch (notification->hdr.code)
			{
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

					match_assert(THIS_FILE, 361, dlg);

					HWND old_window = dlg->Detach();
					BOOL handled;

					dlg->Attach(hdlg);
					dlg->OnDeleteType(HIWORD(wParam), LOWORD(wParam), (HWND)lParam, handled);
					dlg->Detach();
					dlg->Attach(old_window);

					return 1;
				}
			}
			break;
		}
	}

	return 0;
}

LRESULT CTypeListDlg::OnCloseCmd(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	if (IDD == IDD_TYPE_LIST)
	{
		CRect rect;

		GetWindowRect(&rect);
		editor_set_registry_binary("type_list_rect", &rect, sizeof(rect));
		global_editor_facade->reset_views(false);
	}

	{
		CString key(extension);

		key += " directory";
		editor_set_registry_string(key, directory);
	}

	if (IDD == IDD_TYPE_LIST)
	{
		EndDialog(wID);
	}

	_Module.GetMessageLoop()->RemoveMessageFilter(this);

	return 0;
}

LRESULT CTypeListDlg::OnAddType(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	char tag_filter[MAX_PATH];
	unsigned long filter_length = _snprintf(tag_filter, sizeof(tag_filter), "%s tags", extension) + 1;

	if (filter_length < sizeof(tag_filter))
	{
		filter_length += _snprintf(&tag_filter[filter_length], sizeof(tag_filter) - filter_length, "*.%s", extension) + 1;
	}

	tag_filter[MIN(filter_length, sizeof(tag_filter) - 1)] = '\0';

	char file_names[2600] = "";
	CFileDialog file_box(TRUE, extension, NULL, OFN_FILEMUSTEXIST | OFN_ALLOWMULTISELECT | OFN_ENABLETEMPLATE | OFN_ENABLEHOOK | OFN_NOCHANGEDIR | OFN_HIDEREADONLY, tag_filter);

	file_box.m_ofn.lpstrInitialDir = directory;
	file_box.m_ofn.lpstrFile = file_names;
	file_box.m_ofn.nMaxFile = sizeof(file_names);
	file_box.m_ofn.lpTemplateName = MAKEINTRESOURCE(IDD_TYPE_LIST_EMBEDDED);
	file_box.m_ofn.lpfnHook = OFNHookProc;
	file_box.m_ofn.lCustData = (LPARAM)this;
	file_box.DoModal();
	refresh_list(false);

	return 0;
}
