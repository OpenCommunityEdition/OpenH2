/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "guerilla/color_dialog.h"
#include "guerilla/resource.h"
#include "guerilla/tag_information.h"
#include "guerilla/tolerant_data_exchange.h"
#include "math/real_math.h"
#include "math/color_math.h"
#include "bitmaps/bitmaps_inlines.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\color_dialog.cpp";

#define SOURCE_FILE ".\\color_dialog.cpp"

enum
{
	_color_dialog_style_argb = 0,
	_color_dialog_style_rgb,
	_color_dialog_style_ahsv,
	_color_dialog_style_hsv,
	NUMBER_OF_COLOR_DIALOG_STYLES,
};

/* ---------- structures */

struct color_dialog_style_definition
{
	short number_of_fields;
	const char* labels[MAXIMUM_NUMBER_OF_COLOR_DIALOG_FIELDS];
};

/* ---------- globals */

static const short edit_ids[MAXIMUM_NUMBER_OF_COLOR_DIALOG_FIELDS] =
{
	IDC_COLOR_EDIT_0,
	IDC_COLOR_EDIT_1,
	IDC_COLOR_EDIT_2,
	IDC_COLOR_EDIT_3,
};

static const short label_ids[MAXIMUM_NUMBER_OF_COLOR_DIALOG_FIELDS] =
{
	IDC_COLOR_LABEL_0,
	IDC_COLOR_LABEL_1,
	IDC_COLOR_LABEL_2,
	IDC_COLOR_LABEL_3,
};

color_dialog_style_definition styles[NUMBER_OF_COLOR_DIALOG_STYLES] =
{
	{ 4, { "a", "r", "g", "b" } },
	{ 3, { "r", "g", "b", "x" } },
	{ 4, { "a", "h", "s", "v" } },
	{ 3, { "h", "s", "v", "x" } },
};

/* ---------- message map */

#define new match_debug_new(48)
IMPLEMENT_DYNCREATE(color_dialog, field_dialog_named)
#undef new

color_dialog::color_dialog()
{
}

BEGIN_MESSAGE_MAP(color_dialog, field_dialog)
	ON_BN_CLICKED(IDC_COLOR_BUTTON, OnColor)
	ON_WM_DRAWITEM()
	ON_EN_CHANGE(IDC_COLOR_EDIT_0, SetModifiedFlag)
	ON_EN_CHANGE(IDC_COLOR_EDIT_1, SetModifiedFlag)
	ON_EN_CHANGE(IDC_COLOR_EDIT_2, SetModifiedFlag)
	ON_EN_CHANGE(IDC_COLOR_EDIT_3, SetModifiedFlag)
END_MESSAGE_MAP()

/* ---------- code */

void color_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	match_assert(SOURCE_FILE, 75, style>=0 && style<NUMBER_OF_COLOR_DIALOG_STYLES);

	field_dialog_named::DoDataExchange(data_exchange);

	short i;

	for (i = 0; i < (m_created ? styles[style].number_of_fields : MAXIMUM_NUMBER_OF_COLOR_DIALOG_FIELDS); i++)
	{
		DDX_Control(data_exchange, edit_ids[i], m_edits[i]);
	}

	DDX_Control(data_exchange, IDC_COLOR_BUTTON, m_color_button);

	if (!m_created)
	{
		for (i = 0; i < MAXIMUM_NUMBER_OF_COLOR_DIALOG_FIELDS; i++)
		{
			DDX_Control(data_exchange, label_ids[i], m_labels[i]);
			m_labels[i].SetWindowText(c_string_resource((long)styles[style].labels[i]).c_str());
		}
	}

	CheckEnablement(data_exchange);

	if (field_info->address)
	{
		for (i = 0; i < styles[style].number_of_fields; i++)
		{
			if (m_is_real)
			{
				TolerantDDX_Text(data_exchange, edit_ids[i], ((real*)field_info->address)[i]);
				((real*)field_info->address)[i] = PIN(((real*)field_info->address)[i], 0.0f, 1.0f);
			}
			else
			{
				TolerantDDX_Text(data_exchange, edit_ids[i], ((BYTE*)field_info->address)[(styles[style].number_of_fields + 3 - i) % 4]);
			}
		}

		m_color_button.Invalidate(FALSE);
	}
}

BOOL color_dialog::create(CWnd* parent, field_information* field)
{
	switch (field->field->type)
	{
	case _field_rgb_color:
		style = _color_dialog_style_rgb;
		m_is_real = false;
		break;
	case _field_argb_color:
		style = _color_dialog_style_argb;
		m_is_real = false;
		break;
	case _field_real_rgb_color:
		style = _color_dialog_style_rgb;
		m_is_real = true;
		break;
	case _field_real_argb_color:
		style = _color_dialog_style_argb;
		m_is_real = true;
		break;
	case _field_real_hsv_color:
		style = _color_dialog_style_hsv;
		m_is_real = true;
		break;
	case _field_real_ahsv_color:
		style = _color_dialog_style_ahsv;
		m_is_real = true;
		break;
	default:
		match_halt(SOURCE_FILE, 152);
		break;
	}

	BYTE created = field_dialog_named::create(parent, IDD_COLOR, field, field->field->type);

	if (created && styles[style].number_of_fields == 3)
	{
		m_labels[3].DestroyWindow();
		m_edits[3].DestroyWindow();
	}

	return created;
}

void color_dialog::convert(BOOL from_field, real_argb_color* color)
{
	if (from_field)
	{
		switch (field_info->field->type)
		{
		case _field_real_rgb_color:
			color->rgb = *(real_rgb_color*)field_info->address;
			break;
		case _field_real_argb_color:
			*color = *(real_argb_color*)field_info->address;
			break;
		case _field_real_hsv_color:
			real_hsv_color_to_real_rgb_color((real_hsv_color*)field_info->address, &color->rgb);
			break;
		case _field_real_ahsv_color:
			real_hsv_color_to_real_rgb_color((real_hsv_color*)((real*)field_info->address + 1), &color->rgb);
			color->alpha = *(real*)field_info->address;
			break;
		case _field_rgb_color:
		case _field_argb_color:
			pixel32_to_real_argb_color(*(unsigned long*)field_info->address, color);
			break;
		default:
			match_halt(SOURCE_FILE, 193);
			break;
		}
	}
	else
	{
		switch (field_info->field->type)
		{
		case _field_real_rgb_color:
			*(real_rgb_color*)field_info->address = color->rgb;
			break;
		case _field_real_argb_color:
			*(real_argb_color*)field_info->address = *color;
			break;
		case _field_real_hsv_color:
			real_rgb_color_to_real_hsv_color(&color->rgb, (real_hsv_color*)field_info->address);
			break;
		case _field_real_ahsv_color:
			real_rgb_color_to_real_hsv_color(&color->rgb, (real_hsv_color*)((real*)field_info->address + 1));
			*(real*)field_info->address = color->alpha;
			break;
		case _field_rgb_color:
			*(unsigned long*)field_info->address = real_rgb_color_to_pixel32(&color->rgb);
			break;
		case _field_argb_color:
			*(unsigned long*)field_info->address = real_argb_color_to_pixel32(color);
			break;
		default:
			match_halt(SOURCE_FILE, 220);
			break;
		}
	}
}

/* the Windows dialog for colors */
class c_custom_color_dialog : public CColorDialog
{
protected:
	virtual LRESULT WindowProc(UINT message, WPARAM wparam, LPARAM lparam)
	{
		return CColorDialog::WindowProc(message, wparam, lparam);
	}

	virtual void OnCancel();
	afx_msg void OnValueChanged(UINT control_id);

	DECLARE_MESSAGE_MAP()
};

/* the edit controls of the Windows dialog for hue, saturation, luminosity, red, green and blue */
BEGIN_MESSAGE_MAP(c_custom_color_dialog, CColorDialog)
	ON_CONTROL_RANGE(EN_CHANGE, 703, 708, OnValueChanged)
END_MESSAGE_MAP()

void c_custom_color_dialog::OnValueChanged(UINT control_id)
{
	Default();
}

void c_custom_color_dialog::OnCancel()
{
	CColorDialog::OnCancel();
}

void color_dialog::OnColor()
{
	real_argb_color color;
	c_custom_color_dialog picker;

	update(TRUE);
	convert(TRUE, &color);
	picker.m_cc.Flags |= CC_RGBINIT | CC_FULLOPEN;
	picker.m_cc.rgbResult = RGB(color.red * 255.0f + 0.5f, color.green * 255.0f + 0.5f, color.blue * 255.0f + 0.5f);

	if (picker.DoModal() == IDOK)
	{
		color.red = GetRValue(picker.m_cc.rgbResult) / 255.0f;
		color.green = GetGValue(picker.m_cc.rgbResult) / 255.0f;
		color.blue = GetBValue(picker.m_cc.rgbResult) / 255.0f;
		convert(FALSE, &color);
		update(FALSE);
		SetModifiedFlag();
	}
}

void color_dialog::OnDrawItem(int control_id, LPDRAWITEMSTRUCT draw_item)
{
	if (control_id == IDC_COLOR_BUTTON)
	{
		CDC* dc = CDC::FromHandle(draw_item->hDC);
		CRect bounds = draw_item->rcItem;
		COLORREF outer_top_left;
		COLORREF inner_top_left;
		COLORREF outer_bottom_right;
		COLORREF inner_bottom_right;

		if (draw_item->itemState & ODS_SELECTED)
		{
			outer_top_left = GetSysColor(COLOR_3DDKSHADOW);
			outer_bottom_right = GetSysColor(COLOR_3DHILIGHT);
			inner_top_left = GetSysColor(COLOR_3DSHADOW);
			inner_bottom_right = GetSysColor(COLOR_3DLIGHT);
		}
		else
		{
			outer_top_left = GetSysColor(COLOR_3DHILIGHT);
			outer_bottom_right = GetSysColor(COLOR_3DDKSHADOW);
			inner_top_left = GetSysColor(COLOR_3DLIGHT);
			inner_bottom_right = GetSysColor(COLOR_3DSHADOW);
		}

		dc->FillSolidRect(&bounds, GetSysColor(COLOR_3DFACE));
		dc->Draw3dRect(&bounds, outer_top_left, outer_bottom_right);
		bounds.DeflateRect(1, 1);
		dc->Draw3dRect(&bounds, inner_top_left, inner_bottom_right);

		if (field_info->address)
		{
			real_argb_color color;

			convert(TRUE, &color);
			bounds.DeflateRect(1, 1);
			dc->FillSolidRect(&bounds, RGB(color.red * 255.0f + 0.5f, color.green * 255.0f + 0.5f, color.blue * 255.0f + 0.5f));
		}
	}
	else
	{
		field_dialog_named::OnDrawItem(control_id, draw_item);
	}
}

void color_dialog::SetModifiedFlag()
{
	UpdateData();
	field_dialog_named::SetModifiedFlag();
}
