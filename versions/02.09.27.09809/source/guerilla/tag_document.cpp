/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/block_dialog.h"
#include "guerilla/field_dialog.h"
#include "guerilla/guerilla_application.h"
#include "guerilla/tag_document.h"
#include "networking/tools/remote_command.h"
#include "tag_files/tag_groups.h"
#include "tool/tags_interface.h"

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE ".\\tag_document.cpp"

/* ---------- prototypes */

static void update_tag_document(void* data, long tag_index, long unused);

/* ---------- message map */

IMPLEMENT_DYNCREATE(tag_document, CDocument)

BEGIN_MESSAGE_MAP(tag_document, CDocument)
	ON_COMMAND(ID_FILE_SAVE, OnFileSave)
	ON_COMMAND(ID_FILE_SAVE_AS, OnFileSaveAs)
	ON_COMMAND(ID_FILE_EXPORT, OnFileExport)
	ON_COMMAND(ID_FILE_REFRESH, OnFileRefresh)
	ON_UPDATE_COMMAND_UI(ID_FILE_SAVE, OnUpdateFileSave)
	ON_COMMAND(ID_FILE_DROP_OBJECT, OnFileDropObject)
	ON_COMMAND(ID_FIND_REFERRING_TAGS, OnFileFindReferrentTags)
END_MESSAGE_MAP()

/* ---------- globals */

int tag_document::import_hack = FALSE;
int tag_document::multi_import_hack = FALSE;

/* ---------- code */

tag_document::tag_document() :
	m_imported(FALSE)
{
	m_updating = false;
}

tag_document::~tag_document()
{
}

BOOL tag_document::OnNewDocument()
{
	return FALSE;
}

BOOL tag_document::OnOpenDocument(LPCTSTR lpszPathName)
{
	BOOL result = FALSE;
	CString name;
	tag_group const* group;

	if (import_hack)
	{
		if (multi_import_hack)
		{
			CString multi_import_hack_name;
			tag_group const* multi_import_hack_group = NULL;

			if (path_to_name_and_group(lpszPathName, multi_import_hack_name, &multi_import_hack_group))
			{
				m_tag_information.tag_new(multi_import_hack_group->group_tag, multi_import_hack_name);
				result = TRUE;
			}
		}
		else if (m_tag_information.tag_import(lpszPathName))
		{
			m_tag_information.document = this;
			SetPathName(path_from_name_and_group(m_tag_information.get_name(), m_tag_information.get_group()), FALSE);
			m_imported = TRUE;
			SetModifiedFlag(TRUE);
			result = TRUE;
		}
		else
		{
			guerilla_application::display_error("couldn't import tag");
		}
	}
	else
	{
		if (path_to_name_and_group(CString(lpszPathName), name, &group))
		{
			if (m_tag_information.tag_open(group->group_tag, name))
			{
				m_tag_information.document = this;
				SetModifiedFlag(FALSE);
				result = TRUE;
			}
			else
			{
				guerilla_application::display_error("couldn't open tag");
			}
		}
		else
		{
			guerilla_application::display_error("you need to set your working directory.");
		}
	}

	if (m_tag_information.tag_index != NONE)
	{
		tags_interface::tag_add_notify_callback(m_tag_information.tag_index, update_tag_document, this);
	}

	return result;
}

BOOL tag_document::OnSaveDocument(LPCTSTR lpszPathName)
{
	if (synchronize_block_states(TRUE))
	{
		BOOL result = TRUE;
		CString path;
		CString name;

		if (lpszPathName == NULL && !m_strPathName.IsEmpty() && tag_exists(m_tag_information.get_group_tag(), m_tag_information.get_name()))
		{
			path = m_strPathName;
		}
		else
		{
			result = tag_get_new_name(m_tag_information.get_group_tag(), m_tag_information.get_name(), name, path);
		}

		if (result)
		{
			result = FALSE;

			if (m_tag_information.tag_save(name.IsEmpty() ? NULL : (LPCTSTR)name))
			{
				SetPathName(path, FALSE);
				SetModifiedFlag(FALSE);
				result = TRUE;
			}
			else
			{
				guerilla_application::display_error("couldn't save tag");
			}
		}

		return result;
	}

	return FALSE;
}

void tag_document::DeleteContents()
{
	tags_interface::tag_remove_notify_callback(m_tag_information.tag_index, update_tag_document, this);
	m_tag_information.document = NULL;
	m_tag_information.tag_close();
	SetModifiedFlag(FALSE);
}

void tag_document::set_modified()
{
	SetModifiedFlag(TRUE);

	if (!m_updating)
	{
		m_updating = true;
		tags_interface::tag_set_modified(m_tag_information.tag_index, true);
		m_updating = false;
	}
}

void tag_document::OnFileSave()
{
	if (!OnSaveDocument(NULL))
	{
		OnSaveDocument("");
	}
}

void tag_document::OnFileSaveAs()
{
	OnSaveDocument("");
}

int tag_document::synchronize_block_states(int save)
{
	field_information* field = m_tag_information.get_first_field();

	if (!save)
	{
		m_tag_information.tag_resync();
	}

	while (field)
	{
		field_dialog* dialog = field->dialog;

		if (dialog)
		{
			if ((!save || dialog->update(save)) && dialog->reset_field_info(field))
			{
				if (save)
				{
					dialog->postprocess();
				}
			}
			else if (save)
			{
				return FALSE;
			}
		}

		field = field->get_next_field();
	}

	return TRUE;
}

void tag_document::OnFileExport()
{
	CFileDialog file_box(FALSE, "txt", CString("tags\\") + CString(m_tag_information.get_name()) + CString(".txt"), OFN_ENABLESIZING | OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_OVERWRITEPROMPT);

	if (file_box.DoModal() == IDOK && synchronize_block_states(TRUE))
	{
		bool success = m_tag_information.tag_export(file_box.GetPathName());

		if (!success)
		{
			guerilla_application::display_error("couldn't export tag");
		}
	}
}

void tag_document::SetPathName(LPCTSTR path, BOOL add_to_mru)
{
	if (m_imported)
	{
		m_imported = FALSE;
	}
	else
	{
		CDocument::SetPathName(path, FALSE);
	}

	reset_title();
}

void tag_document::OnFileRefresh()
{
	guerilla.OnFileRefresh();
}

void tag_document::OnFileDropObject()
{
	if (check_xbox_connection())
	{
		remote_tag_placement(m_tag_information.get_group_tag(), m_tag_information.get_name());
	}
}

void tag_document::OnUpdateFileSave(CCmdUI* command_ui)
{
	command_ui->Enable(IsModified());
}

BOOL tag_document::SaveModified()
{
	BOOL result = TRUE;

	if (IsModified())
	{
		if (guerilla.should_save_silently())
		{
			result = OnSaveDocument(NULL) || OnSaveDocument("");
		}
		else
		{
			CString prompt;
			tag_group const* group = m_tag_information.get_group();

			AfxFormatString2(prompt, IDS_SAVE_TAG_CHANGES, group->name, m_tag_information.get_name());

			switch (AfxMessageBox(prompt, MB_YESNOCANCEL | MB_ICONQUESTION))
			{
				case IDCANCEL:
					result = FALSE;
					break;

				case IDYES:
					if (!OnSaveDocument(NULL))
					{
						result = FALSE;
					}
					break;
			}
		}
	}

	return result;
}

void tag_document::reset_title()
{
	CString name(m_tag_information.get_name());

	name += ".";
	name += m_tag_information.get_group()->name;

	if (IsModified())
	{
		name += "*";
	}

	if (block_dialog::g_show_block_sizes && m_tag_information.tag_index != NONE)
	{
		CString header;

		header.Format("%.1f: ", tag_block_size(tag_get_root_block(m_tag_information.tag_index)) / 1024.0f);
		name = header + name;
	}

	SetTitle(name);
}

void tag_document::SetModifiedFlag(BOOL modified)
{
	BOOL was_modified = IsModified();

	m_bModified = modified;

	if (was_modified != modified || block_dialog::g_show_block_sizes)
	{
		reset_title();
	}
}

void tag_document::OnFileFindReferrentTags()
{
	find_and_open_referrent_tags(m_tag_information.get_group_tag(), m_tag_information.get_name());
}

void tag_document::revert_state(tag_document_undo_stack* source_stack, tag_document_undo_stack* dest_stack)
{
	match_assert(THIS_FILE, 278, source_stack);
	match_assert(THIS_FILE, 279, dest_stack);

	tag_document_undo_state_ptr last_undo;

	do
	{
		last_undo = source_stack->back();
		dest_stack->push_back(tag_document_undo_state_ptr(last_undo->revert(this)));
		source_stack->pop_back();
	}
	while (!source_stack->empty() && !last_undo->is_complete());
}

bool tag_document::can_undo()
{
	return !m_undo_stack.empty();
}

bool tag_document::can_redo()
{
	return !m_redo_stack.empty();
}

void tag_document::undo()
{
	revert_state(&m_undo_stack, &m_redo_stack);
}

void tag_document::redo()
{
	revert_state(&m_redo_stack, &m_undo_stack);
}

static void update_tag_document(void* data, long tag_index, long unused)
{
	tag_document* document = (tag_document*)data;

	if (!document->m_updating && document->m_tag_information.tag_index == tag_index)
	{
		document->m_updating = true;
		document->synchronize_block_states(FALSE);
		document->SetModifiedFlag(tags_interface::tag_get_modified(tag_index));
		document->m_updating = false;
	}
}
