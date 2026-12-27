/* ---------- headers */

#include "stdafx.h"
#include "guerilla/GridCtrl.h"
#include "bitmaps/bitmaps_inlines.h"
#include "guerilla/color_grid_field_editor.h"
#include "guerilla/edit_grid_ui_state.h"
#include "guerilla/tag_information.h"
#include "tool/tag_block_format_element.h"

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE "color_grid_field_editor.cpp"

/* ---------- structures */

struct real_ahsv_color
{
	real alpha;
	real_hsv_color hsv;
};

struct aggregate_color
{
	union
	{
		unsigned long pixel;
		real_rgb_color rgb;
		real_argb_color argb;
		real_hsv_color hsv;
		real_ahsv_color ahsv;
	};
};

/* ---------- prototypes */

void extract_color_from_field(const field_information* field, real_argb_color* color);
void assign_color_to_field(field_information* field, const real_argb_color& color, aggregate_color* value);

/* ---------- code */

void color_grid_field_editor::start_editing(CGridCtrl* grid, const RECT& rectangle, long row, long column, field_information* field, edit_grid_ui_state* ui_state, edit_grid_visual_state* visual_state, unsigned int first_character)
{
	if (field->address)
	{
		real_argb_color color;

		extract_color_from_field(field, &color);

		CColorDialog picker;

		picker.m_cc.Flags |= CC_RGBINIT | CC_FULLOPEN;
		picker.m_cc.rgbResult = RGB(color.red * 255.0f + 0.5f, color.green * 255.0f + 0.5f, color.blue * 255.0f + 0.5f);

		if (picker.DoModal() == IDOK)
		{
			COLORREF new_color = picker.GetColor();
			aggregate_color value;

			color.red = GetRValue(new_color) * (1.0f / 255.0f);
			color.green = GetGValue(new_color) * (1.0f / 255.0f);
			color.blue = GetBValue(new_color) * (1.0f / 255.0f);
			assign_color_to_field(field, color, &value);

			CString text;

			format_field_name(ui_state->get_tag_index_from_column(column - grid->GetFixedColumnCount()), field->field, &value, NULL, text.GetBuffer(256), 255, false, ',');
			text.ReleaseBuffer();
			grid->SetItemText(row, column, text);
		}
	}
}

void color_grid_field_editor::end_editing(bool cancel)
{
}

bool color_grid_field_editor::active() const
{
	return false;
}

void extract_color_from_field(const field_information* field, real_argb_color* color)
{
	switch (field->field->type)
	{
	case _field_real_rgb_color:
		color->rgb = *(const real_rgb_color*)field->address;
		break;
	case _field_real_argb_color:
		*color = *(const real_argb_color*)field->address;
		break;
	case _field_real_hsv_color:
		real_hsv_color_to_real_rgb_color((const real_hsv_color*)field->address, &color->rgb);
		break;
	case _field_real_ahsv_color:
	{
		const real_ahsv_color* ahsv = (const real_ahsv_color*)field->address;

		real_hsv_color_to_real_rgb_color(&ahsv->hsv, &color->rgb);
		color->alpha = ahsv->alpha;
		break;
	}
	case _field_rgb_color:
	case _field_argb_color:
		pixel32_to_real_argb_color(*(const unsigned long*)field->address, color);
		break;
	default:
		match_unreachable(THIS_FILE, 120);
	}
}

void assign_color_to_field(field_information* field, const real_argb_color& color, aggregate_color* value)
{
	switch (field->field->type)
	{
	case _field_real_rgb_color:
		value->rgb = color.rgb;
		break;
	case _field_real_argb_color:
		value->argb = color;
		break;
	case _field_real_hsv_color:
		real_rgb_color_to_real_hsv_color(&color.rgb, &value->hsv);
		break;
	case _field_real_ahsv_color:
		real_rgb_color_to_real_hsv_color(&color.rgb, &value->ahsv.hsv);
		value->ahsv.alpha = color.alpha;
		break;
	case _field_rgb_color:
		value->pixel = real_rgb_color_to_pixel32(&color.rgb);
		break;
	case _field_argb_color:
		value->pixel = real_argb_color_to_pixel32(&color);
		break;
	default:
		match_unreachable(THIS_FILE, 162);
	}
}
