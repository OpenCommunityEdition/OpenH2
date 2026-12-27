/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"
#include "guerilla/tag_field_control_helpers.h"

/* ---------- constants */

#define THIS_FILE ".\\tag_field_control_helpers.cpp"

/* ---------- code */

void tag_field_fill_combo_box(CComboBox* combo_box, const enum_definition* definition)
{
	match_assert(THIS_FILE, 7, definition->strings);

	combo_box->ResetContent();
	for (short index = 0; index < definition->count; index++)
	{
		int item = combo_box->AddString(definition->strings[index] ? definition->strings[index] : "");

		combo_box->SetItemData(item, index);
	}
}

void tag_field_fill_combo_box_filtered(CComboBox* combo_box, const enum_definition* definition, const unsigned long* filter_flags)
{
	match_assert(THIS_FILE, 24, definition->strings);

	combo_box->ResetContent();
	for (short index = 0; index < definition->count; index++)
	{
		if (BIT_VECTOR_TEST_FLAG(filter_flags, index))
		{
			int item = combo_box->AddString(definition->strings[index] ? definition->strings[index] : "");

			if (item != CB_ERR)
			{
				combo_box->SetItemData(item, index);
			}
		}
	}
}

long tag_field_combo_get_enum_value(CComboBox* combo_box)
{
	long value = NONE;
	int item = combo_box->GetCurSel();

	if (item != CB_ERR)
	{
		value = combo_box->GetItemData(item);
	}

	return value;
}

void tag_field_combo_set_enum_value(CComboBox* combo_box, long value)
{
	int count = combo_box->GetCount();

	for (int item = 0; item < count; item++)
	{
		if (combo_box->GetItemData(item) == value)
		{
			combo_box->SetCurSel(item);
			break;
		}
	}
}
