/* ---------- headers */

#include "stdafx.h"
#include "sapien/guerilla_view.h"

#include "math/real_math.h"
#include "sapien/editor_save.h"
#include "sapien/property_view.h"
#include "sapien/tag_block_interface.h"
#include "tag_files/tag_field_scan.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "guerilla_view.cpp"

#define DIALOG_WINDOW_POSITION_FLAGS (SWP_NOSIZE | SWP_NOZORDER | SWP_SHOWWINDOW | SWP_NOOWNERZORDER)

/* ---------- code */

long CGuerillaView::get_tag_index()
{
	return tag_index;
}

void CGuerillaView::set_modified()
{
	editor_set_modified(get_tag_index(), true);
}

const tag_field *CGuerillaView::get_property_fields()
{
	return property_fields;
}

const tag_field *CGuerillaView::get_master_tag_field(const tag_field *field)
{
	const tag_field *master_field = field;

	if (master_fields != property_fields)
	{
		long field_index = field - property_fields;

		match_assert(THIS_FILE, 69, field_index>=0 && field_index<custom_field_count);

		master_field = &master_fields[field_index];
	}

	return master_field;
}

/* Fields of one's own may only change how the fields of the tag look, not where they are. */
void CGuerillaView::validate_custom_fields(const tag_field *fields)
{
	tag_field_scan_state master_state;
	tag_field_scan_state new_state;

	tag_field_scan_state_new(&master_state, master_fields, NULL);
	tag_field_scan_state_add_all_field_types(&master_state);
	tag_field_scan_state_new(&new_state, fields, NULL);
	tag_field_scan_state_add_all_field_types(&new_state);

	while (tag_field_scan(&master_state))
	{
		bool new_state_scan_result = tag_field_scan(&new_state);

		match_assert(THIS_FILE, 91, new_state_scan_result);
		match_assert(THIS_FILE, 92, master_state.field_index==new_state.field_index);
		match_assert(THIS_FILE, 93, master_state.offset==new_state.offset);
		match_assert(THIS_FILE, 94, master_state.size==new_state.size);
	}

	tag_field_scan(&new_state);

	match_assert(THIS_FILE, 98, master_state.done && new_state.done);
	match_assert(THIS_FILE, 99, master_state.field_index==new_state.field_index);
	match_assert(THIS_FILE, 100, master_state.offset==new_state.offset);
	match_assert(THIS_FILE, 101, master_state.size==new_state.size);

	custom_field_count = master_state.field_index;
}

bool dialog_field_filter(field_information *field_info)
{
	return !field_info->is_invisible() && field_info->field->type != _field_pad;
}

void CGuerillaView::reset_tag_field_data(long tag_index, const tag_field *fields, void *data, bool include_blocks)
{
	this->tag_index = NONE;
	property_fields = NULL;
	field_data = NULL;
	this->include_blocks = include_blocks;
	master_fields = fields;
	custom_field_count = NONE;

	ResetPropertyDialogs(tag_index, fields, data, include_blocks);
}

void CEmbeddedGuerillaView::update_field(const tag_field *field, const void *address, void *data)
{
	if (address != data)
	{
		tag_field_copy(field, const_cast<void *>(address), data);
	}
}

bool CEmbeddedGuerillaView::can_display_field_data(const tag_field *field, const void *address)
{
	return true;
}

bool CEmbeddedGuerillaView::can_edit_field_data(const tag_field *field, const void *address)
{
	return true;
}

tag_block_interface *CEmbeddedGuerillaView::resolve_block_reference(const tag_block_definition *definition)
{
	return m_block_interface->resolve_block_reference(definition);
}

tag_block_interface *CEmbeddedGuerillaView::get_block_interface() const
{
	return m_block_interface;
}

long CEmbeddedGuerillaView::get_selected_count()
{
	return m_block_interface && m_block_interface->count() ? 1 : 0;
}

const bit_vector &CEmbeddedGuerillaView::get_selected_items()
{
	return m_selected_items;
}

long CEmbeddedGuerillaView::get_single_selected_index()
{
	return m_selected_index;
}

BOOL CGuerillaView::PreTranslateMessage(MSG *pMsg)
{
	return PIN(pMsg->message, WM_KEYFIRST, WM_KEYLAST) == pMsg->message && IsDialogMessage(pMsg);
}

void CGuerillaView::force_property_fields(const tag_field *fields)
{
	validate_custom_fields(fields);
	ResetPropertyDialogs(get_tag_index(), fields, field_data, include_blocks);
}

LRESULT CGuerillaView::OnCreate(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	m_size = CSize(1, 1);

	return 0;
}

void CGuerillaView::activate()
{
	long dialog_count = tag_info.filtered_field_count(dialog_field_filter);
	long i;

	for (i = 0; i < dialog_count; i++)
	{
		if (m_dlg[i].handle_activate())
		{
			break;
		}
	}
}

void CGuerillaView::UpdateLayout()
{
	if (tag_info.filtered_field_count(dialog_field_filter) > 0)
	{
		CRect rect;
		long dialog_count;
		HDWP dwp;
		long i;

		m_dlg[0].GetWindowRect(&rect);
		m_size = rect.Size();

		m_dlg[0].GetWindowRect(&rect);
		ScreenToClient(&rect);

		dialog_count = tag_info.filtered_field_count(dialog_field_filter);
		dwp = BeginDeferWindowPos(dialog_count);
		match_assert(THIS_FILE, 183, dwp);
		dwp = m_dlg[0].DeferWindowPos(dwp, NULL, rect.left, 0, 0, 0, DIALOG_WINDOW_POSITION_FLAGS);

		for (i = 1; i < dialog_count; i++)
		{
			m_dlg[i].GetWindowRect(&rect);
			ScreenToClient(&rect);
			dwp = m_dlg[i].DeferWindowPos(dwp, NULL, rect.left, m_size.cy, 0, 0, DIALOG_WINDOW_POSITION_FLAGS);
			m_size.cy += rect.Height();
			m_size.cx = MAX(m_size.cx, rect.Width());
		}

		EndDeferWindowPos(dwp);
	}
	else
	{
		m_size = CSize(1, 1);
	}
}

void CGuerillaView::reset_addresses()
{
	if (tag_info.get_document())
	{
		field_information *field_info;
		long i;

		tag_info.reset_address(field_data);
		i = 0;

		for (field_info = tag_info.get_first_field_filtered(dialog_field_filter); field_info; field_info = field_info->get_next_field_filtered(dialog_field_filter))
		{
			match_assert(THIS_FILE, 323, field_info);
			match_assert(THIS_FILE, 324, m_dlg[i].field_info==field_info);

			m_dlg[i].reset_address(field_info->address);
			m_dlg[i].reset_field_name();
			i++;
		}

		match_assert(THIS_FILE, 341, i==tag_info.filtered_field_count(dialog_field_filter));
	}
}

void CEmbeddedGuerillaView::ResetView(long tag_index, const tag_field *fields, tag_block_interface *block_interface, long element_index, void *data, bool include_blocks)
{
	m_block_interface = block_interface;
	m_selected_items.resize(1);
	m_selected_items.set_flag(0, m_block_interface && m_block_interface->count());
	m_selected_index = element_index;
	reset_tag_field_data(tag_index, fields, data, include_blocks);
	SetWindowPos(NULL, 0, 0, m_size.cx, m_size.cy, SWP_NOMOVE | SWP_NOZORDER | SWP_NOOWNERZORDER);
}

void CGuerillaView::DoPaint(CDCHandle dc)
{
	CRect rect;

	GetClientRect(&rect);
	dc.FillRect(&rect, (HBRUSH)(COLOR_ACTIVEBORDER + 1));
}

LRESULT CGuerillaView::OnEraseBackground(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	CRect client_rect;

	GetClientRect(&client_rect);
	FillRect((HDC)wParam, &client_rect, (HBRUSH)(COLOR_ACTIVEBORDER + 1));

	return 0;
}

LRESULT CGuerillaView::OnDestroy(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	CMessageLoop *message_loop = _Module.GetMessageLoop();

	message_loop->RemoveMessageFilter(this);

	return 0;
}

CGuerillaView::CGuerillaView() :
	property_fields(NULL),
	master_fields(NULL)
{
}

void CGuerillaView::ResetPropertyDialogs(long tag_index, const tag_field *fields, void *data, bool include_blocks)
{
	bool changed = fields && (include_blocks || data) &&
		(tag_index != this->tag_index || fields != property_fields || data != field_data);

	tag_info.set_tag_index(tag_index);
	SetWindowLong(GWL_USERDATA, tag_index);
	this->tag_index = tag_index;
	property_fields = fields;
	field_data = data;

	/* sapien's views have no document: the pointer only shows which fields the dialogs were made for */
	if (tag_info.get_document() != (tag_doc_interface *)fields)
	{
		long i;

		for (i = 0; i < m_dlg.GetSize(); i++)
		{
			m_dlg[i].Dispose();
		}

		tag_info.set_document((tag_doc_interface *)fields);

		if (fields && tag_info.set_field_info(fields, data, include_blocks))
		{
			long dialog_count = tag_info.filtered_field_count(dialog_field_filter);

			if (dialog_count > 0)
			{
				field_information *field_info;
				CFieldDialog *dialog;

				for (i = m_dlg.GetSize(); i < dialog_count; i++)
				{
					m_dlg.Add(CFieldDialog());
				}

				field_info = tag_info.get_first_field_filtered(dialog_field_filter);
				dialog = m_dlg.GetData();

				for (; field_info; field_info = field_info->get_next_field_filtered(dialog_field_filter))
				{
					HWND dlg_window = dialog->Create(field_info, *static_cast<CWindow *>(this), this);

					match_assert(THIS_FILE, 281, dlg_window);

					dialog->SetWindowLong(GWL_STYLE, dialog->GetWindowLong(GWL_STYLE) | WS_CHILD | WS_CLIPSIBLINGS);
					dialog++;
				}
			}

			UpdateLayout();
		}
	}

	if (changed)
	{
		reset_addresses();
	}
}
