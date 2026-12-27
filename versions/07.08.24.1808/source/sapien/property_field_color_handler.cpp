/* ---------- headers */

#include "stdafx.h"
#include "sapien/property_field_color_handler.h"

#include "architect/h2alang/h2alang.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "sapien/property_field_private_definitions.h"
#include "sapien/resource.h"
#include "sapien/selection_updater.h"
#include "tag_files/tag_field_values.h"
#include "toolbox/misc_helpers.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\property_field_color_handler.cpp"

enum
{
	MAXIMUM_COLOR_COMPONENTS = 4
};

enum e_color_style
{
	_color_style_argb = 0,
	_color_style_rgb,
	_color_style_ahsv,
	_color_style_hsv,

	NUMBER_OF_COLOR_STYLES
};

/* ---------- types */

struct s_color_style
{
	short component_count;
	char const *component_names[MAXIMUM_COLOR_COMPONENTS];
};

/* Sets a color. */
class c_color_updater : public c_selection_updater
{
public:
	c_color_updater(real_argb_color const &color) :
		m_color(color)
	{
	}

	virtual void update(tag_field const *field, void *data) const
	{
		tag_field_set_color(field, data, &m_color);
	}

private:
	real_argb_color m_color;
};

/* ---------- globals */

static short const component_control_ids[MAXIMUM_COLOR_COMPONENTS] =
{
	IDC_COLOR_COMPONENT0,
	IDC_COLOR_COMPONENT1,
	IDC_COLOR_COMPONENT2,
	IDC_COLOR_COMPONENT3
};

static short const component_name_control_ids[MAXIMUM_COLOR_COMPONENTS] =
{
	IDC_COLOR_COMPONENT_NAME0,
	IDC_COLOR_COMPONENT_NAME1,
	IDC_COLOR_COMPONENT_NAME2,
	IDC_COLOR_COMPONENT_NAME3
};

/* The names are strings of h2alang.dll; the x is never shown. */
static s_color_style color_styles[NUMBER_OF_COLOR_STYLES] =
{
	{ 4, { MAKEINTRESOURCEA(10), MAKEINTRESOURCEA(11), MAKEINTRESOURCEA(12), MAKEINTRESOURCEA(13) } },
	{ 3, { MAKEINTRESOURCEA(11), MAKEINTRESOURCEA(12), MAKEINTRESOURCEA(13), "x" } },
	{ 4, { MAKEINTRESOURCEA(10), MAKEINTRESOURCEA(14), MAKEINTRESOURCEA(15), MAKEINTRESOURCEA(16) } },
	{ 3, { MAKEINTRESOURCEA(14), MAKEINTRESOURCEA(15), MAKEINTRESOURCEA(16), "x" } }
};

/* ---------- types */

/* The dialog of a color: its components, and a button in that color that opens the dialog of Windows. */
class field_color_dialog_handler : public field_info_dialog_base, public CWindow, public CWinDataExchange<field_color_dialog_handler>
{
public:
	virtual void create(field_information *field_info, HWND window, property_view_interface *view)
	{
		field_info_dialog_base::create(field_info, window, view);
		m_field_info = field_info;
		m_address = m_field_info->address;
		m_hWnd = window;
		m_updating = false;

		match_vassert(THIS_FILE, 101, m_field_info, "field_info");
		match_vassert(THIS_FILE, 102, m_field_info->field, "field_info->field");

		switch (m_field_info->field->type)
		{
		case _field_rgb_color:
			m_style = _color_style_rgb;
			m_real_components = false;
			break;
		case _field_argb_color:
			m_style = _color_style_argb;
			m_real_components = false;
			break;
		case _field_real_rgb_color:
			m_style = _color_style_rgb;
			m_real_components = true;
			break;
		case _field_real_argb_color:
			m_style = _color_style_argb;
			m_real_components = true;
			break;
		case _field_real_hsv_color:
			m_style = _color_style_hsv;
			m_real_components = true;
			break;
		case _field_real_ahsv_color:
			m_style = _color_style_ahsv;
			m_real_components = true;
			break;
		default:
			match_assert(THIS_FILE, 131, FALSE);
			break;
		}
	}

	virtual void reset_address(void *address)
	{
		m_address = address;

		c_reentrancy_guard edit_lock(&m_updating);

		if (edit_lock.entered())
		{
			exchange_components(false, false);
		}

		::EnumChildWindows(*this, EnumChildProc, is_field_writable(m_field_info, m_address));
	}

	void exchange_components(bool initialize, bool save)
	{
		if (initialize)
		{
			for (long index = 0; index < color_styles[m_style].component_count; index++)
			{
				::SetWindowText(GetDlgItem(component_name_control_ids[index]), c_string_resource(color_styles[m_style].component_names[index]).c_str());
			}

			if (color_styles[m_style].component_count == 3)
			{
				::DestroyWindow(GetDlgItem(component_control_ids[3]));
				::DestroyWindow(GetDlgItem(component_name_control_ids[3]));
			}
		}

		if (m_address)
		{
			for (long index = 0; index < color_styles[m_style].component_count; index++)
			{
				if (m_real_components)
				{
					DDX_Float(component_control_ids[index], ((real *)m_address)[index], save);
					((real *)m_address)[index] = PIN(((real *)m_address)[index], 0.0f, 1.0f);
				}
				else
				{
					DDX_Int(component_control_ids[index], ((byte *)m_address)[color_styles[m_style].component_count - index - 1], FALSE, save);
				}
			}

			GetDlgItem(IDC_COLOR_BUTTON).InvalidateRect(NULL, FALSE);
		}
	}

	BEGIN_MSG_MAP(field_color_dialog_handler)
		COMMAND_HANDLER(IDC_COLOR_BUTTON, BN_CLICKED, OnColorButton)
		COMMAND_CODE_HANDLER(EN_CHANGE, OnChange)
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		MESSAGE_HANDLER(WM_DRAWITEM, OnDrawItem)
	match_end_msg_map(THIS_FILE, 90)

	LRESULT OnChange(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		c_reentrancy_guard edit_lock(&m_updating);

		if (edit_lock.entered())
		{
			real_argb_color color;

			exchange_components(false, true);
			tag_field_get_color(m_field_info->field, m_address, &color);

			c_color_updater updater(color);

			parent_view()->update_field(m_field_info->field, m_address, &updater);
			parent_view()->set_modified();
		}

		return 0;
	}

	LRESULT OnDrawItem(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		DRAWITEMSTRUCT *draw_item = (DRAWITEMSTRUCT *)lParam;

		bHandled = FALSE;

		if (draw_item->CtlID == IDC_COLOR_BUTTON)
		{
			bHandled = TRUE;

			CDCHandle dc = draw_item->hDC;
			CRect bounds(draw_item->rcItem);
			COLORREF outer_top_left;
			COLORREF inner_top_left;
			COLORREF outer_bottom_right;
			COLORREF inner_bottom_right;
			real_argb_color color;

			if (draw_item->itemState & ODS_SELECTED)
			{
				outer_top_left = ::GetSysColor(COLOR_3DDKSHADOW);
				outer_bottom_right = ::GetSysColor(COLOR_3DHILIGHT);
				inner_top_left = ::GetSysColor(COLOR_3DSHADOW);
				inner_bottom_right = ::GetSysColor(COLOR_3DLIGHT);
			}
			else
			{
				outer_top_left = ::GetSysColor(COLOR_3DHILIGHT);
				outer_bottom_right = ::GetSysColor(COLOR_3DDKSHADOW);
				inner_top_left = ::GetSysColor(COLOR_3DLIGHT);
				inner_bottom_right = ::GetSysColor(COLOR_3DSHADOW);
			}

			dc.FillSolidRect(&bounds, ::GetSysColor(COLOR_3DFACE));
			dc.Draw3dRect(&bounds, outer_top_left, outer_bottom_right);
			bounds.DeflateRect(1, 1);
			dc.Draw3dRect(&bounds, inner_top_left, inner_bottom_right);

			if (m_address)
			{
				tag_field_get_color(m_field_info->field, m_address, &color);
			}
			else
			{
				color = *global_real_argb_grey;
			}

			COLORREF button_color = RGB(color.red * 255.0f + 0.5f, color.green * 255.0f + 0.5f, color.blue * 255.0f + 0.5f);

			bounds.DeflateRect(1, 1);
			dc.FillSolidRect(&bounds, button_color);
		}

		return 0;
	}

	LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		c_reentrancy_guard edit_lock(&m_updating);

		if (edit_lock.entered())
		{
			exchange_components(true, false);
		}

		return 0;
	}

	LRESULT OnColorButton(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		real_argb_color color;
		CColorDialog picker(0, 0, *this);

		tag_field_get_color(m_field_info->field, m_address, &color);
		picker.m_cc.Flags |= CC_RGBINIT | CC_FULLOPEN;
		picker.m_cc.rgbResult = RGB(color.red * 255.0f + 0.5f, color.green * 255.0f + 0.5f, color.blue * 255.0f + 0.5f);

		if (picker.DoModal() == IDOK)
		{
			color.red = GetRValue(picker.m_cc.rgbResult) / 255.0f;
			color.green = GetGValue(picker.m_cc.rgbResult) / 255.0f;
			color.blue = GetBValue(picker.m_cc.rgbResult) / 255.0f;

			c_color_updater updater(color);

			parent_view()->update_field(m_field_info->field, m_address, &updater);
			parent_view()->set_modified();
		}

		return 0;
	}

	static BOOL CALLBACK EnumChildProc(HWND window, LPARAM enable)
	{
		if (enable != ::IsWindowEnabled(window))
		{
			::InvalidateRect(window, NULL, TRUE);
			::EnableWindow(window, enable);
		}

		return TRUE;
	}

private:
	field_information *m_field_info;
	void *m_address;
	long m_style;
	bool m_real_components;
	bool m_updating;
};

/* ---------- code */

field_info_dialog_base *create_color_dialog(field_information *field)
{
	return new field_color_dialog_handler;
}
