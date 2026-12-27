/* ---------- headers */

#include "stdafx.h"
#include "guerilla/block_index_dialog.h"
#include "guerilla/dialog_utilities.h"
#include "tool/tag_block_format_element.h"
#include "guerilla/tag_information.h"
#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	MAXIMUM_BLOCK_ELEMENT_NAME_LENGTH = 64
};

/* ---------- prototypes */

static tag_block* tag_block_index_resolve_internal(field_information* field_info);

/* ---------- message map */

BEGIN_MESSAGE_MAP(block_index_dialog, field_dialog)
	ON_CBN_DROPDOWN(IDC_BLOCK_INDEX, OnBlockIndexDropdown)
	ON_CBN_SELENDOK(IDC_BLOCK_INDEX, OnBlockIndexSelectionOK)
	ON_WM_DRAWITEM()
	ON_CBN_SELCHANGE(IDC_BLOCK_INDEX, OnSelchangeBlockIndex)
	ON_WM_MEASUREITEM()
END_MESSAGE_MAP()

/* ---------- code */

IMPLEMENT_DYNCREATE(block_index_dialog, field_dialog_named)

block_index_dialog::block_index_dialog()
{
}

BOOL block_index_dialog::create(CWnd* parent, field_information* field_info)
{
	return field_dialog_named::create(parent, block_index_dialog::IDD, field_info, field_info->field->type);
}

void block_index_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	field_dialog_named::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDC_BLOCK_INDEX, m_block_index);
	CheckEnablement(data_exchange);

	tag_block* block = tag_block_index_resolve_internal(field_info);

	if (block)
	{
		if (data_exchange->m_bSaveAndValidate)
		{
			long selection = m_block_index.GetCurSel();

			selection = MIN(selection, block->count);

			tag_field_set_block_index(field_info->field, field_info->address, selection > 0 ? selection - 1 : NONE, true);
		}
		else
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

			long block_index = tag_field_get_block_index(field_info->field, field_info->address, false);

			m_block_index.SetCurSel(block_index != NONE ? block_index + 1 : 0);
		}
	}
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

	long block_index = tag_field_get_block_index(field_info->field, field_info->address, false);

	m_block_index.SetCurSel(block_index != NONE ? block_index + 1 : 0);
}

void block_index_dialog::OnBlockIndexSelectionOK()
{
	int selection = m_block_index.GetCurSel();
	long block_index = tag_field_get_block_index(field_info->field, field_info->address, false);

	if (selection != (block_index != NONE ? block_index + 1 : 0))
	{
		SetModifiedFlag();
	}
}

void block_index_dialog::OnDrawItem(int control_id, LPDRAWITEMSTRUCT draw_item)
{
	if (control_id == IDC_BLOCK_INDEX)
	{
		long item_index = draw_item->itemID;

		if (item_index != NONE)
		{
			char block_name[MAXIMUM_BLOCK_ELEMENT_NAME_LENGTH + 1] = "";
			tag_block* block = tag_block_index_resolve_internal(field_info);

			if (block)
			{
				if (item_index == 0)
				{
					csstrnzcpy(block_name, "NONE", sizeof(block_name));
				}
				else if (item_index - 1 < block->count)
				{
					format_block_element_name(field_info->tag_info->tag_index, block, item_index - 1, block_name, MAXIMUM_BLOCK_ELEMENT_NAME_LENGTH);
				}

				draw_combo_box_item(draw_item, block_name);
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
		else if (field_info->field->type == _field_short_block_index_custom_search || field_info->field->type == _field_long_block_index_custom_search)
		{
			block = tag_block_index_resolve(field_info->tag_info->tag_index, field_info->field, field_info->address, offset_pointer(field_info->address, -field_info->parent_element_offset()));
		}
	}

	return block;
}
