/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/color_grid_field_editor.h"
#include "guerilla/edit_grid_ui_state.h"
#include "guerilla/edit_grid_visual_state.h"
#include "guerilla/GridCtrl.h"
#include "guerilla/tag_information.h"
#include "math/color_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE ".\\color_grid_field_editor.cpp"

/* ---------- prototypes */

void field_get_color(field_information const* field, real_argb_color* color);
void field_convert_color(field_information const* field, real_argb_color const* color, void* data);

/* ---------- code */

void color_grid_field_editor::start_editing(CGridCtrl* grid, const RECT& rectangle, long row, long column, field_information* field, edit_grid_ui_state* ui_state, edit_grid_visual_state* visual_state, unsigned int first_character)
{
	if (field->address)
	{
		real_argb_color color;

		field_get_color(field, &color);

		CColorDialog picker;

		picker.m_cc.Flags |= CC_RGBINIT | CC_FULLOPEN;
		picker.m_cc.rgbResult = RGB(color.red * 255.0f + 0.5f, color.green * 255.0f + 0.5f, color.blue * 255.0f + 0.5f);
		if (picker.DoModal() == IDOK)
		{
			real_argb_color output_color;

			color.red = GetRValue(picker.m_cc.rgbResult) / 255.0f;
			color.green = GetGValue(picker.m_cc.rgbResult) / 255.0f;
			color.blue = GetBValue(picker.m_cc.rgbResult) / 255.0f;
			field_convert_color(field, &color, &output_color);

			CString color_string;

			ui_state->format_cell_data(visual_state->physical_row_to_logical_row(row), visual_state->physical_column_to_logical_column(column), color_string, false, &output_color, ',');
			color_string.ReleaseBuffer();
			grid->SetItemText(row, column, color_string);
		}
	}
}

bool color_grid_field_editor::active() const
{
	return false;
}

void color_grid_field_editor::end_editing(bool cancel)
{
}

/* ---------- private code */

void field_get_color(field_information const* field, real_argb_color* color)
{
	switch (field->field->type)
	{
	case _field_real_rgb_color:
		{
			real_rgb_color const* rgb_color = (real_rgb_color const*)field->address;

			color->rgb = *rgb_color;
		}
		break;
	case _field_real_argb_color:
		{
			real_argb_color const* argb_color = (real_argb_color const*)field->address;

			*color = *argb_color;
		}
		break;
	case _field_real_hsv_color:
		{
			real_hsv_color const* hsv_color = (real_hsv_color const*)field->address;

			real_hsv_color_to_real_rgb_color(hsv_color, &color->rgb);
		}
		break;
	case _field_real_ahsv_color:
		{
			real_ahsv_color const* ahsv_color = (real_ahsv_color const*)field->address;

			real_hsv_color_to_real_rgb_color(&ahsv_color->hsv, &color->rgb);
			color->alpha = ahsv_color->alpha;
		}
		break;
	case _field_rgb_color:
	case _field_argb_color:
		{
			unsigned long const* pixel = (unsigned long const*)field->address;

			pixel32_to_real_argb_color(*pixel, color);
		}
		break;
	default:
		match_unreachable(THIS_FILE, 121);
		break;
	}
}

/* what the field would hold with this color */
void field_convert_color(field_information const* field, real_argb_color const* color, void* data)
{
	switch (field->field->type)
	{
	case _field_real_rgb_color:
		*(real_rgb_color*)data = color->rgb;
		break;
	case _field_real_argb_color:
		*(real_argb_color*)data = *color;
		break;
	case _field_real_hsv_color:
		real_rgb_color_to_real_hsv_color(&color->rgb, (real_hsv_color*)data);
		break;
	case _field_real_ahsv_color:
		real_rgb_color_to_real_hsv_color(&color->rgb, &((real_ahsv_color*)data)->hsv);
		((real_ahsv_color*)data)->alpha = color->alpha;
		break;
	case _field_rgb_color:
		*(unsigned long*)data = real_rgb_color_to_pixel32(&color->rgb);
		break;
	case _field_argb_color:
		*(unsigned long*)data = real_argb_color_to_pixel32(color);
		break;
	default:
		match_unreachable(THIS_FILE, 163);
		break;
	}
}
