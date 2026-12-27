/* ---------- headers */

#include "stdafx.h"
#include "sapien/guerilla_view.h"

#include "math/real_math.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/editor_save.h"
#include "sapien/property_view.h"
#include "sapien/selection_updater.h"
#include "sapien/tag_block_interface.h"
#include "tag_files/tag_field_scan.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE ".\\guerilla_view.cpp"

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

void CGuerillaView::refresh_fields()
{
	reset_addresses();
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

		match_assert(THIS_FILE, 90, field_index>=0 && field_index<custom_field_count);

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

		match_assert(THIS_FILE, 112, new_state_scan_result);
		match_assert(THIS_FILE, 113, master_state.next_field_index==new_state.next_field_index);
		match_assert(THIS_FILE, 114, master_state.base_address_offset==new_state.base_address_offset);
		match_assert(THIS_FILE, 115, master_state.size==new_state.size);
	}

	tag_field_scan(&new_state);

	match_assert(THIS_FILE, 119, master_state.done && new_state.done);
	match_assert(THIS_FILE, 120, master_state.next_field_index==new_state.next_field_index);
	match_assert(THIS_FILE, 121, master_state.base_address_offset==new_state.base_address_offset);
	match_assert(THIS_FILE, 122, master_state.size==new_state.size);

	custom_field_count = master_state.next_field_index;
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

void CEmbeddedGuerillaView::update_field(const tag_field *field, const void *address, const c_selection_updater *updater)
{
	updater->update(field, const_cast<void *>(address));
	reset_addresses();

	if (m_parent)
	{
		m_parent->on_field_updated(field, address, updater);
	}
}

bool CEmbeddedGuerillaView::can_display_field(const tag_field *field)
{
	return true;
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
	return m_block_interface ? m_block_interface->resolve_block_reference(definition) : NULL;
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

BOOL CGuerillaView::OnIdle()
{
	if (m_update_when_idle)
	{
		reset_addresses();
	}

	return FALSE;
}

void CGuerillaView::force_property_fields(const tag_field *fields)
{
	validate_custom_fields(fields);
	ResetPropertyDialogs(get_tag_index(), fields, field_data, include_blocks);
}

LRESULT CGuerillaView::OnCreate(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	m_size = CSize(1, 1);

	CMessageLoop *message_loop = _Module.GetMessageLoop();

	message_loop->AddIdleHandler(this);
	m_update_when_idle = false;

	return 0;
}

void CGuerillaView::activate()
{
	long dialog_count = m_dlg.size();
	long i;

	for (i = 0; i < dialog_count; i++)
	{
		if (m_dlg.element(i).handle_activate())
		{
			break;
		}
	}
}

void CGuerillaView::UpdateLayout()
{
	if (m_dlg.size() > 0)
	{
		HDWP dwp;
		long dialog_count;
		long i;

		m_size = CSize(0, 0);

		dwp = BeginDeferWindowPos(tag_info.filtered_field_count(dialog_field_filter));
		match_assert(THIS_FILE, 206, dwp);

		dialog_count = m_dlg.size();

		for (i = 0; i < dialog_count; i++)
		{
			field_information *field_info = m_dlg.element(i).field_info;

			if (global_property_information->can_display_field(field_info->field))
			{
				CRect rect;

				if (!m_dlg.element(i).IsWindowVisible())
				{
					m_dlg.element(i).ShowWindow(SW_SHOW);
				}

				m_dlg.element(i).GetWindowRect(&rect);
				ScreenToClient(&rect);
				dwp = m_dlg.element(i).DeferWindowPos(dwp, NULL, rect.left - m_ptOffset.x, m_size.cy - m_ptOffset.y, 0, 0, DIALOG_WINDOW_POSITION_FLAGS);
				m_size.cy += rect.Height();
				m_size.cx = MAX(m_size.cx, rect.Width());
			}
			else if (m_dlg.element(i).IsWindowVisible())
			{
				m_dlg.element(i).ShowWindow(SW_HIDE);
			}
		}

		m_size.cx = MAX(m_size.cx, 1);
		m_size.cy = MAX(m_size.cy, 1);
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
			match_assert(THIS_FILE, 349, field_info);
			match_assert(THIS_FILE, 350, m_dlg.element(i).field_info==field_info);

			m_dlg.element(i).reset_address(field_info->address);
			m_dlg.element(i).reset_field_name();
			i++;
		}

		match_assert(THIS_FILE, 358, i==tag_info.filtered_field_count(dialog_field_filter));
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
	DoPaint((HDC)wParam);

	return 0;
}

LRESULT CGuerillaView::OnDestroy(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	CMessageLoop *message_loop = _Module.GetMessageLoop();

	message_loop->RemoveIdleHandler(this);

	return 0;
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
		m_update_when_idle = false;
		m_dlg.clear();
		tag_info.set_document((tag_doc_interface *)fields);

		if (fields && tag_info.set_field_info(fields, data, include_blocks))
		{
			long dialog_count = tag_info.filtered_field_count(dialog_field_filter);

			m_dlg.resize(dialog_count);

			if (dialog_count > 0)
			{
				field_information *field_info = tag_info.get_first_field_filtered(dialog_field_filter);
				CFieldDialog *dialog = m_dlg.get_elements();

				for (; field_info; field_info = field_info->get_next_field_filtered(dialog_field_filter))
				{
					HWND dlg_window = dialog->Create(field_info, *static_cast<CWindow *>(this), this);

					match_assert(THIS_FILE, 314, dlg_window);

					dialog->SetWindowLong(GWL_STYLE, dialog->GetWindowLong(GWL_STYLE) | WS_CHILD | WS_CLIPSIBLINGS);
					dialog++;
				}
			}
		}
	}

	UpdateLayout();

	if (changed)
	{
		reset_addresses();
	}
}

CGuerillaView::CGuerillaView() :
	property_fields(NULL),
	master_fields(NULL)
{
}

CGuerillaView::~CGuerillaView()
{
}

CEmbeddedGuerillaView::CEmbeddedGuerillaView(c_embedded_tag_view_parent_interface *parent) :
	m_parent(parent),
	m_selected_items(0)
{
}
