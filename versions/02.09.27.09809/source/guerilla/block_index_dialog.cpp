/* ---------- headers */

#include "stdafx.h"
#include "guerilla/block_index_dialog.h"
#include "guerilla/dialog_utilities.h"
#include "guerilla/tag_view.h"
#include "tool/tag_block_format_element.h"
#include "guerilla/tag_information.h"
#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	MAXIMUM_BLOCK_ELEMENT_NAME_LENGTH = 64,
	ODS_COMBOBOXEDIT_BIT = 12
};

/* ---------- macros */

#define FIELD_IS_CUSTOM_BLOCK_INDEX(field) \
	((field)->type == _field_char_block_index_custom_search || (field)->type == _field_short_block_index_custom_search || (field)->type == _field_long_block_index_custom_search)

/* ---------- prototypes */

static tag_block* tag_block_index_resolve_internal(field_information* field_info);

/* ---------- message map */

BEGIN_MESSAGE_MAP(block_index_dialog, field_dialog)
	ON_CBN_DROPDOWN(IDC_BLOCK_INDEX, OnBlockIndexDropdown)
	ON_CBN_SELENDOK(IDC_BLOCK_INDEX, OnBlockIndexSelectionOK)
	ON_WM_DRAWITEM()
	ON_CBN_SELCHANGE(IDC_BLOCK_INDEX, OnSelchangeBlockIndex)
	ON_CBN_SETFOCUS(IDC_BLOCK_INDEX, OnBlockIndexDropdown)
	ON_WM_MEASUREITEM()
	ON_BN_CLICKED(IDC_BLOCK_INDEX_GOTO, OnGoto)
END_MESSAGE_MAP()

/* ---------- code */

IMPLEMENT_DYNCREATE(block_index_dialog, field_dialog_named)

block_index_dialog::block_index_dialog()
{
}

BOOL block_index_dialog::create(CWnd* parent, field_information* field)
{
	BOOL result = field_dialog_named::create(parent, block_index_dialog::IDD, field, field->field->type);

	if (result)
	{
		m_goto_button.ShowWindow(FIELD_IS_CUSTOM_BLOCK_INDEX(field_info->field) ? SW_HIDE : SW_SHOW);
	}

	return result;
}

long block_index_dialog::get_selection()
{
	long block_index = NONE;

	if (field_info->address)
	{
		block_index = tag_field_get_block_index(field_info->field, field_info->address);
	}

	return block_index != NONE ? block_index + 1 : 0;
}

void block_index_dialog::set_selection(long selection)
{
	if (selection > 0)
	{
		selection--;
	}
	else
	{
		selection = NONE;
	}

	tag_field_set_block_index(field_info->field, field_info->address, selection);
}

void block_index_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	field_dialog_named::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDC_BLOCK_INDEX, m_block_index);
	DDX_Control(data_exchange, IDC_BLOCK_INDEX_GOTO, m_goto_button);
	CheckEnablement(data_exchange);

	if (data_exchange->m_bSaveAndValidate && m_block_index.GetCount() > 0 && m_block_index.GetCurSel() != CB_ERR)
	{
		tag_block* block = tag_block_index_resolve_internal(field_info);

		if (block)
		{
			long selection = m_block_index.GetCurSel();

			set_selection(MIN(selection, block->count));
		}
	}
	else
	{
		m_block_index.Invalidate(FALSE);
	}

	m_block_index.SetCurSel(-1);

	m_goto_button.EnableWindow(!FIELD_IS_CUSTOM_BLOCK_INDEX(field_info->field));
}

void block_index_dialog::OnBlockIndexDropdown()
{
	tag_block* block = tag_block_index_resolve_internal(field_info);

	if (block)
	{
		int index;

		if (m_block_index.GetCount() == 0)
		{
			m_block_index.InitStorage(block->count + 1, 0);
		}

		for (index = m_block_index.GetCount(); index > block->count; index--)
		{
			m_block_index.DeleteString(index);
		}

		for (index = m_block_index.GetCount(); index < block->count + 1; index++)
		{
			m_block_index.AddString(NULL);
		}
	}

	m_block_index.SetCurSel(get_selection());
}

void block_index_dialog::OnBlockIndexSelectionOK()
{
	int selection = m_block_index.GetCurSel();

	if (selection != get_selection())
	{
		SetModifiedFlag();
	}
}

void block_index_dialog::OnDrawItem(int control_id, LPDRAWITEMSTRUCT draw_item)
{
	if (control_id == IDC_BLOCK_INDEX)
	{
		if (is_visible())
		{
			if (draw_item->itemID != NONE || TEST_FLAG(draw_item->itemState, ODS_COMBOBOXEDIT_BIT))
			{
				char block_name[MAXIMUM_BLOCK_ELEMENT_NAME_LENGTH] = "";
				long item_index = TEST_FLAG(draw_item->itemState, ODS_COMBOBOXEDIT_BIT) ? get_selection() : draw_item->itemID;
				tag_block* block = tag_block_index_resolve_internal(field_info);

				if (block || item_index == 0)
				{
					if (item_index == 0)
					{
						csstrnzcpy(block_name, "NONE", MAXIMUM_BLOCK_ELEMENT_NAME_LENGTH);
					}
					else if (item_index - 1 < block->count)
					{
						format_block_element_name(field_info->tag_info->tag_index, block, item_index - 1, block_name, MAXIMUM_BLOCK_ELEMENT_NAME_LENGTH);
					}

					draw_combo_box_item(draw_item, block_name);
				}
			}
		}
	}
	else
	{
		CWnd::OnDrawItem(control_id, draw_item);
	}
}

void block_index_dialog::OnSelchangeBlockIndex()
{
	tag_block* block = tag_block_index_resolve_internal(field_info);

	if (block)
	{
		int block_index = m_block_index.GetCurSel() - 1;

		if (block_index >= block->count)
		{
			m_block_index.SetCurSel(block->count);
			m_block_index.Invalidate(FALSE);
		}
	}
}

void block_index_dialog::OnMeasureItem(int control_id, LPMEASUREITEMSTRUCT measure_item)
{
	if (control_id == IDC_BLOCK_INDEX)
	{
		measure_item->itemHeight -= 4;
	}
	else
	{
		CWnd::OnMeasureItem(control_id, measure_item);
	}
}

/* shows the element in the dialog of the block that the index refers to */
void block_index_dialog::OnGoto()
{
	block_information* block_info = field_info->tag_info->tag_block_index_resolve(field_info);

	if (block_info)
	{
		field_dialog* dialog = block_info->dialog;

		if (dialog)
		{
			CWnd* window = dialog->GetDlgItem(IDC_BLOCK_LIST);

			if (window)
			{
				if (!window->IsWindowEnabled())
				{
					window = dialog->GetNextDlgTabItem(NULL);
				}

				if (window)
				{
					m_field_parent->save_undo_state();
					dialog->GotoDlgCtrl(window);

					long block_index = tag_field_get_block_index(field_info->field, field_info->address);

					if (block_index != NONE)
					{
						block_info->set_element(block_index);
					}

					dialog->update(FALSE);
				}
			}
		}
	}
}

/* ---------- private code */

static tag_block* tag_block_index_resolve_internal(field_information* field_info)
{
	tag_block* block = NULL;

	if (field_info->address)
	{
		block_information* block_info = field_info->tag_info->tag_block_index_resolve(field_info);

		if (block_info)
		{
			block = block_info->get_block();
		}
		else if (FIELD_IS_CUSTOM_BLOCK_INDEX(field_info->field))
		{
			block = tag_block_index_resolve(field_info->tag_info->tag_index, field_info->field, field_info->address, offset_pointer(field_info->address, -field_info->parent_element_offset()));
		}
	}

	return block;
}
