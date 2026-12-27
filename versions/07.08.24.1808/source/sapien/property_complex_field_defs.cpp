/* ---------- headers */

#include "stdafx.h"
#include "property_complex_field_defs.h"
#include "architect/h2alang/h2alang.h"
#include "bitmaps/bitmaps_inlines.h"
#include "cseries/cseries_errors.h"
#include "guerilla/tag_information.h"
#include "math/color_math.h"
#include "resource.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\property_complex_field_defs.cpp"

enum
{
	MAXIMUM_COLOR_COMPONENTS = 4,

	FIRST_FLAG_CHECK_BOX_ID = 10000
};

/* the elements of styles */
enum
{
	_color_dialog_style_argb = 0,
	_color_dialog_style_rgb,
	_color_dialog_style_ahsv,
	_color_dialog_style_hsv,
	NUMBER_OF_COLOR_DIALOG_STYLES
};

/* ---------- types */

/* Lets the data exchange of WTL work with a window that has no class of its own. */
class CDialogBlahHelper : public CWindow, public CWinDataExchange<CDialogBlahHelper>
{
public:
	CDialogBlahHelper(HWND window) :
		CWindow(window)
	{
	}
};

struct color_dialog_style_definition
{
	short component_count;
	char const *component_names[MAXIMUM_COLOR_COMPONENTS];
};

/* ---------- prototypes */

HWND create_flags_check_box(HWND window, field_information *field_info, flags_definition *definition);
static void field_color_convert(BOOL to_real_argb, tag_field const *field, void *address, real_argb_color *color);
static void field_color_update(bool save, tag_field const *field, void *address, HWND window, int style_index, bool real_components);
static short get_preferred_height(HWND window, wchar_t const *text);

/* ---------- globals */

/* The names are strings of h2alang.dll; the x is never shown. */
color_dialog_style_definition styles[NUMBER_OF_COLOR_DIALOG_STYLES] =
{
	{4, {MAKEINTRESOURCEA(10), MAKEINTRESOURCEA(11), MAKEINTRESOURCEA(12), MAKEINTRESOURCEA(13)}},
	{3, {MAKEINTRESOURCEA(11), MAKEINTRESOURCEA(12), MAKEINTRESOURCEA(13), "x"}},
	{4, {MAKEINTRESOURCEA(10), MAKEINTRESOURCEA(14), MAKEINTRESOURCEA(15), MAKEINTRESOURCEA(16)}},
	{3, {MAKEINTRESOURCEA(14), MAKEINTRESOURCEA(15), MAKEINTRESOURCEA(16), "x"}}
};

static short const color_component_ids[MAXIMUM_COLOR_COMPONENTS] =
{
	IDC_COLOR_COMPONENT0,
	IDC_COLOR_COMPONENT1,
	IDC_COLOR_COMPONENT2,
	IDC_COLOR_COMPONENT3
};

static short const color_component_name_ids[MAXIMUM_COLOR_COMPONENTS] =
{
	IDC_COLOR_COMPONENT_NAME0,
	IDC_COLOR_COMPONENT_NAME1,
	IDC_COLOR_COMPONENT_NAME2,
	IDC_COLOR_COMPONENT_NAME3
};

static CDC check_box_dc;

/* ---------- code */

/* The names of these two are ours. */
static bool flag_has_name(flags_definition const *definition, long flag_index)
{
	if (flag_index >= definition->count)
	{
		return false;
	}

	if (c_string_resource(definition->strings[flag_index]).c_str()[0] != 0)
	{
		return true;
	}
	else
	{
		return false;
	}
}

static long count_flags_with_names(flags_definition const *definition)
{
	if (!definition)
	{
		return 0;
	}

	long count = 0;

	for (long flag_index = 0; flag_index < definition->count; flag_index++)
	{
		if (flag_has_name(definition, flag_index))
		{
			count++;
		}
	}

	return count;
}

HWND create_flags_check_box(HWND window, field_information *field_info, flags_definition *definition)
{
	match_line_base(52);

	if (GetDlgItem(window, FIRST_FLAG_CHECK_BOX_ID))
	{
		return NULL;
	}

	CWindow parent(window);
	CStatic box_frame;
	HFONT font = parent.GetFont();
	long check_box_height;

	match_assert(THIS_FILE, __LINE__Var + 8, definition);

	{
		CButton button(parent.GetDlgItem(IDC_FLAG_CHECK_BOX));
		CRect button_rect;

		button.GetWindowRect(&button_rect);
		check_box_height = button_rect.Height();
		button.ShowWindow(SW_HIDE);
		button.Detach();
	}

	CWindow list_box = parent.GetDlgItem(IDC_FLAGS_BORDER);

	if (definition->count)
	{
		CRect rcPos;
		CRect client;

		list_box.GetWindowRect(&rcPos);
		list_box.GetClientRect(&client);
		::ScreenToClient(parent.GetParent(), (POINT *)&rcPos);
		::ScreenToClient(parent.GetParent(), (POINT *)&rcPos + 1);

		long border_height = rcPos.Height() - client.Height();

		rcPos.bottom = rcPos.top + border_height + count_flags_with_names(definition) * check_box_height;
		box_frame.Create(window, rcPos, NULL, WS_CHILD | WS_VISIBLE, WS_EX_CLIENTEDGE);
		SetProp(parent, _T("index"), (HANDLE)NONE);
		parent.GetWindowRect(&rcPos);
		rcPos.bottom = rcPos.top + border_height + count_flags_with_names(definition) * check_box_height;
		::ScreenToClient(parent.GetParent(), (POINT *)&rcPos);
		::ScreenToClient(parent.GetParent(), (POINT *)&rcPos + 1);
		parent.MoveWindow(&rcPos);
	}
	else
	{
		CWindow name = parent.GetDlgItem(IDC_FIELD_NAME);

		name.ShowWindow(SW_HIDE);
		name.Detach();
	}

	list_box.ShowWindow(SW_HIDE);
	list_box.Detach();

	if (definition->count)
	{
		CRect rect;

		{
			CRect client;

			box_frame.GetClientRect(&client);
			box_frame.ClientToScreen(&client);
			parent.ScreenToClient((POINT *)&client);
			parent.ScreenToClient((POINT *)&client + 1);
			rect = client;
			rect.left += 2;
			rect.bottom = rect.top + check_box_height;
		}

		long flag_index;
		long visible_index;
		CButton button;

		for (flag_index = visible_index = 0; flag_index < definition->count; flag_index++, visible_index++)
		{
			if (!flag_has_name(definition, flag_index))
			{
				visible_index--;
				continue;
			}

			wchar_t buf[256];

			button.Create(window, rect, field_information::unpack_name_field(buf, definition->strings[flag_index], NUMBEROF(buf), NONE),
				(visible_index ? 0 : WS_GROUP | WS_TABSTOP) | WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX | BS_FLAT);
			button.SetWindowLong(GWL_ID, flag_index + FIRST_FLAG_CHECK_BOX_ID);
			SetProp(button, _T("Check status"), NULL);
			button.SetFont(font);
			rect += CSize(0, check_box_height);
			button.Invalidate();
			button.SetWindowPos(box_frame, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE);
			button.Detach();
		}
	}

	if (!check_box_dc)
	{
		check_box_dc.CreateCompatibleDC(parent.GetDC());

		CBitmapHandle bmp;

		bmp.LoadBitmap(MAKEINTRESOURCE(IDB_CHECK_BOXES));
		check_box_dc.SelectBitmap(bmp);
	}

	return box_frame;
}

/* Draws one of the check boxes. Nobody calls it in 2007: its name, and the parameters that it does not use, are a guess. */
LRESULT field_flags_draw_item(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	DRAWITEMSTRUCT *draw_item = (DRAWITEMSTRUCT *)lparam;
	CDCHandle dc(draw_item->hDC);
	CWindow parent(window);
	CButton btn(draw_item->hwndItem);
	long checked = (long)GetProp(draw_item->hwndItem, _T("Check status"));
	bool disabled = GetProp(GetParent(draw_item->hwndItem), _T("disabled")) != NULL;
	CRect rect(draw_item->rcItem);
	long space = rect.Height() - 11;
	unsigned long focus_index = (unsigned long)GetProp(parent, _T("index"));

	if (!disabled)
	{
		if ((draw_item->itemAction & ODA_FOCUS) && (draw_item->itemState & ODS_FOCUS))
		{
			focus_index = draw_item->CtlID;
		}
		else if (!(draw_item->itemAction & ODA_SELECT) && focus_index == draw_item->CtlID)
		{
			focus_index = NONE;
		}
	}
	else
	{
		focus_index = NONE;
	}

	if (draw_item->CtlID == focus_index)
	{
		dc.SetBkColor(GetSysColor(COLOR_HIGHLIGHT));
		dc.FillRect(&rect, GetSysColorBrush(COLOR_HIGHLIGHT));
		dc.DrawFocusRect(&rect);
		dc.SetTextColor(GetSysColor(COLOR_HIGHLIGHTTEXT));
	}
	else
	{
		dc.SetBkColor(GetSysColor(COLOR_WINDOW));
		dc.FillRect(&rect, GetSysColorBrush(COLOR_WINDOW));

		if (disabled)
		{
			dc.SetTextColor(GetSysColor(COLOR_GRAYTEXT));
		}
		else
		{
			dc.SetTextColor(GetSysColor(COLOR_WINDOWTEXT));
		}
	}

	if ((draw_item->itemAction & ODA_SELECT) && (draw_item->itemState & (ODS_SELECTED | ODS_FOCUS)) == (ODS_SELECTED | ODS_FOCUS))
	{
		checked = !checked;
		SetProp(draw_item->hwndItem, _T("Check status"), (HANDLE)checked);
	}

	btn.SetCheck(checked);
	dc.BitBlt(2, space / 2, 11, 11, check_box_dc, checked * 11, 0, SRCCOPY);
	rect.left += 14;
	rect.top++;

	wchar_t buf[256];

	btn.GetWindowText(buf, NUMBEROF(buf));
	dc.DrawText(buf, wcslen(buf), &rect, 0);
	SetProp(parent, _T("index"), (HANDLE)focus_index);

	return TRUE;
}

bool field_flags_color_control(HWND window, UINT message, WPARAM wparam, LPARAM lparam, long &result)
{
	if (GetDlgCtrlID((HWND)lparam) >= FIRST_FLAG_CHECK_BOX_ID)
	{
		if (message == WM_CTLCOLORSTATIC)
		{
			CDCHandle dc((HDC)wparam);

			dc.SetBkMode(TRANSPARENT);
			result = (long)GetSysColorBrush(COLOR_WINDOW);
		}
		else if (message == WM_CTLCOLORBTN)
		{
			CDCHandle dc((HDC)wparam);

			dc.SetBkMode(TRANSPARENT);
			result = (long)GetStockObject(WHITE_BRUSH);
		}

		return true;
	}

	return false;
}

void field_flags_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	match_line_base(275);

	field_dialog_data *field_data = (field_dialog_data *)GetWindowLong(window, GWL_USERDATA);
	field_information *field_info = field_data ? field_data->field_info : NULL;
	flags_definition *definition = field_info && field_info->field ? (flags_definition *)field_info->field->definition : NULL;

	match_assert(THIS_FILE, __LINE__Var + 7, field_data);
	match_assert(THIS_FILE, __LINE__Var + 8, field_info);
	match_assert(THIS_FILE, __LINE__Var + 9, definition);
	SetProp(window, _T("disabled"), (HANDLE)(address == NULL));

	if (!field_data->initialized)
	{
		create_flags_check_box(window, field_info, definition);
		field_data->initialized = true;
	}

	if (address)
	{
		if (save)
		{
			bool changed = false;

			for (long flag_index = 0; flag_index < definition->count; flag_index++)
			{
				if (!flag_has_name(definition, flag_index))
				{
					continue;
				}

				CButton btn(GetDlgItem(window, flag_index + FIRST_FLAG_CHECK_BOX_ID));
				bool checked = btn.GetCheck() != 0;

				switch (field_data->field_info->field->type)
				{
				case _field_long_flags:
				{
					unsigned long old_flags = *(unsigned long *)address;

					SET_FLAG(*(unsigned long *)address, flag_index, checked);
					changed = *(unsigned long *)address != old_flags;
					break;
				}

				case _field_word_flags:
				{
					unsigned short old_flags = *(unsigned short *)address;

					SET_FLAG(*(unsigned short *)address, flag_index, checked);
					changed = *(unsigned short *)address != old_flags;
					break;
				}

				case _field_byte_flags:
				{
					unsigned char old_flags = *(unsigned char *)address;

					SET_FLAG(*(unsigned char *)address, flag_index, checked);
					changed = *(unsigned char *)address != old_flags;
					break;
				}

				default:
					match_halt(THIS_FILE, __LINE__Var + 58);
					break;
				}
			}
		}
		else
		{
			for (long flag_index = 0; flag_index < definition->count; flag_index++)
			{
				bool check;

				if (!flag_has_name(definition, flag_index))
				{
					continue;
				}

				switch (field_data->field_info->field->type)
				{
				case _field_long_flags:
					check = TEST_FLAG(*(unsigned long *)address, flag_index) != 0;
					break;

				case _field_word_flags:
					check = TEST_FLAG(*(unsigned short *)address, flag_index) != 0;
					break;

				case _field_byte_flags:
					check = TEST_FLAG(*(unsigned char *)address, flag_index) != 0;
					break;

				default:
					match_halt(THIS_FILE, __LINE__Var + 84);
					break;
				}

				CButton btn(GetDlgItem(window, flag_index + FIRST_FLAG_CHECK_BOX_ID));

				btn.SetCheck(check);
			}
		}
	}
}

void field_editor_color_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	match_line_base(408);

	field_dialog_data *field_data = (field_dialog_data *)GetWindowLong(window, GWL_USERDATA);
	field_information *field_info = field_data ? field_data->field_info : NULL;
	int style_index = 0;
	bool real_components = false;

	match_assert(THIS_FILE, __LINE__Var + 7, field_data);
	match_assert(THIS_FILE, __LINE__Var + 8, field_info);
	match_assert(THIS_FILE, __LINE__Var + 9, field_info->field);

	switch (field_info->field->type)
	{
	case _field_rgb_color:
		style_index = _color_dialog_style_rgb;
		real_components = false;
		break;

	case _field_argb_color:
		style_index = _color_dialog_style_argb;
		real_components = false;
		break;

	case _field_real_rgb_color:
		style_index = _color_dialog_style_rgb;
		real_components = true;
		break;

	case _field_real_argb_color:
		style_index = _color_dialog_style_argb;
		real_components = true;
		break;

	case _field_real_hsv_color:
		style_index = _color_dialog_style_hsv;
		real_components = true;
		break;

	case _field_real_ahsv_color:
		style_index = _color_dialog_style_ahsv;
		real_components = true;
		break;

	default:
		match_assert(THIS_FILE, __LINE__Var + 38, FALSE);
		break;
	}

	if (!field_data->initialized)
	{
		long component_index;

		for (component_index = 0; component_index < styles[style_index].component_count; component_index++)
		{
			SetWindowText(GetDlgItem(window, color_component_name_ids[component_index]), c_string_resource(styles[style_index].component_names[component_index]).c_str());
		}

		if (address)
		{
			real_argb_color color;

			field_color_convert(TRUE, field, address, &color);
			SetWindowLong(GetDlgItem(window, IDC_COLOR_BUTTON), GWL_USERDATA,
				RGB(color.red * 255.0f + 0.5f, color.green * 255.0f + 0.5f, color.blue * 255.0f + 0.5f));
		}
		else
		{
			SetWindowLong(GetDlgItem(window, IDC_COLOR_BUTTON), GWL_USERDATA, 0);
		}

		if (styles[style_index].component_count == 3)
		{
			DestroyWindow(GetDlgItem(window, color_component_ids[3]));
			DestroyWindow(GetDlgItem(window, color_component_name_ids[3]));
		}
	}

	if (message == WM_COMMAND && HIWORD(wparam) == BN_CLICKED && LOWORD(wparam) == IDC_COLOR_BUTTON)
	{
		real_argb_color color;
		CColorDialog picker(0, 0, window);

		field_color_update(true, field, address, window, style_index, real_components);
		field_color_convert(TRUE, field, address, &color);
		picker.m_cc.Flags |= CC_RGBINIT | CC_FULLOPEN;
		picker.m_cc.rgbResult = RGB(color.red * 255.0f + 0.5f, color.green * 255.0f + 0.5f, color.blue * 255.0f + 0.5f);

		if (picker.DoModal() == IDOK)
		{
			color.red = GetRValue(picker.m_cc.rgbResult) / 255.0f;
			color.green = GetGValue(picker.m_cc.rgbResult) / 255.0f;
			color.blue = GetBValue(picker.m_cc.rgbResult) / 255.0f;
			SetWindowLong(GetDlgItem(window, IDC_COLOR_BUTTON), GWL_USERDATA, picker.m_cc.rgbResult);
			field_color_convert(FALSE, field, address, &color);
			field_color_update(false, field, address, window, style_index, real_components);
			__debugbreak();
		}
	}
	else
	{
		field_color_update(save, field, address, window, style_index, real_components);
	}
}

static void field_color_update(bool save, tag_field const *field, void *address, HWND window, int style_index, bool real_components)
{
	if (address)
	{
		CDialogBlahHelper ddx(window);
		long component_index;

		for (component_index = 0; component_index < styles[style_index].component_count; component_index++)
		{
			if (real_components)
			{
				ddx.DDX_Float(color_component_ids[component_index], ((real *)address)[component_index], save);
				((real *)address)[component_index] = PIN(((real *)address)[component_index], 0.0f, 1.0f);
			}
			else
			{
				ddx.DDX_Int(color_component_ids[MAXIMUM_COLOR_COMPONENTS - 1 - component_index], ((unsigned char *)address)[component_index], FALSE, save);
			}
		}

		::InvalidateRect(ddx.GetDlgItem(IDC_COLOR_BUTTON), NULL, FALSE);
	}
}

static void field_color_convert(BOOL to_real_argb, tag_field const *field, void *address, real_argb_color *color)
{
	match_line_base(549);

	if (to_real_argb)
	{
		switch (field->type)
		{
		case _field_real_rgb_color:
			color->rgb = *(real_rgb_color *)address;
			break;

		case _field_real_argb_color:
			*color = *(real_argb_color *)address;
			break;

		case _field_real_hsv_color:
			real_hsv_color_to_real_rgb_color((real_hsv_color *)address, &color->rgb);
			break;

		case _field_real_ahsv_color:
			real_hsv_color_to_real_rgb_color((real_hsv_color *)((real *)address + 1), &color->rgb);
			color->alpha = *(real *)address;
			break;

		case _field_rgb_color:
		case _field_argb_color:
			pixel32_to_real_argb_color(*(pixel32 *)address, color);
			break;

		default:
			match_assert(THIS_FILE, __LINE__Var + 29, FALSE);
			break;
		}
	}
	else
	{
		switch (field->type)
		{
		case _field_real_rgb_color:
			*(real_rgb_color *)address = color->rgb;
			break;

		case _field_real_argb_color:
			*(real_argb_color *)address = *color;
			break;

		case _field_real_hsv_color:
			real_rgb_color_to_real_hsv_color(&color->rgb, (real_hsv_color *)address);
			break;

		case _field_real_ahsv_color:
			real_rgb_color_to_real_hsv_color(&color->rgb, (real_hsv_color *)((real *)address + 1));
			*(real *)address = color->alpha;
			break;

		case _field_rgb_color:
			*(pixel32 *)address = real_rgb_color_to_pixel32(&color->rgb);
			break;

		case _field_argb_color:
			*(pixel32 *)address = real_argb_color_to_pixel32(color);
			break;

		default:
			match_assert(THIS_FILE, __LINE__Var + 56, FALSE);
			break;
		}
	}
}

bool field_color_color_control(HWND window, UINT message, WPARAM wparam, LPARAM lparam, long &result)
{
	if (message == WM_DRAWITEM)
	{
		DRAWITEMSTRUCT *draw_item = (DRAWITEMSTRUCT *)lparam;

		if (draw_item->CtlID == IDC_COLOR_BUTTON)
		{
			CDCHandle dc(draw_item->hDC);
			CRect bounds(draw_item->rcItem);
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

			dc.FillSolidRect(&bounds, GetSysColor(COLOR_3DFACE));
			dc.Draw3dRect(&bounds, outer_top_left, outer_bottom_right);
			bounds.DeflateRect(1, 1);
			dc.Draw3dRect(&bounds, inner_top_left, inner_bottom_right);
			COLORREF color = GetWindowLong(GetDlgItem(window, draw_item->CtlID), GWL_USERDATA);
			bounds.DeflateRect(1, 1);
			dc.FillSolidRect(&bounds, color);

			return true;
		}
	}

	return false;
}

void field_field_data_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	match_line_base(658);

	static CString text;
	field_dialog_data *field_data = (field_dialog_data *)GetWindowLong(window, GWL_USERDATA);
	field_information *field_info = field_data ? field_data->field_info : NULL;
	tag_data *data = (tag_data *)address;
	CEdit edit(GetDlgItem(window, IDC_DATA_TEXT));

	match_assert(THIS_FILE, __LINE__Var + 8, field_data);
	match_assert(THIS_FILE, __LINE__Var + 9, field_info);
	match_assert(THIS_FILE, __LINE__Var + 10, field_info->field);
	match_assert(THIS_FILE, __LINE__Var + 11, edit);

	if (data && data->definition && TEST_FLAG(data->definition->flags, _tag_data_is_text_bit))
	{
		CDialogBlahHelper blah(window);

		if (!field_data->initialized)
		{
			edit.LimitText(data->definition->maximum_size);
		}

		blah.DDX_Int(IDC_DATA_SIZE, data->size, FALSE, save);

		if (!save && text)
		{
			if (data->size)
			{
				char *buf = new char[data->size];

				match_assert(THIS_FILE, __LINE__Var + 30, buf);
				strncpy_s(buf, data->size, (char const *)tag_data_get_address(data), data->size);
				text = buf;
				delete[] buf;
			}
			else
			{
				text = '\0';
			}
		}

		blah.DDX_Text(IDC_DATA_TEXT, text, data->definition->maximum_size, save);

		if (save)
		{
			if (tag_data_resize(data, text.GetLength() + 1))
			{
				csstrnzcpy((char *)tag_data_get_address(data), c_string_converter(text).get_utf8(), data->size);
				blah.DDX_Int(IDC_DATA_SIZE, data->size, FALSE, FALSE);
			}
			else
			{
				match_vassert(THIS_FILE, __LINE__Var + 54, false, "error: couldn't resize tag data");
			}
		}
	}
	else
	{
		edit.EnableWindow(FALSE);
	}
}

static short get_preferred_height(HWND window, wchar_t const *text)
{
	CWindow win(window);
	CWindowDC dc(window);
	CRect bounds;
	short height;
	UINT format;
	CFontHandle font(win.GetFont());

	win.GetClientRect(&bounds);
	dc.SetBkMode(TRANSPARENT);

	COLORREF old_text_color = dc.SetTextColor(GetSysColor(COLOR_WINDOWTEXT));
	CFontHandle pfntOld(dc.SelectFont(font));

	format = DT_CALCRECT | DT_WORDBREAK | DT_VCENTER;
	height = (short)DrawTextEx(dc, (wchar_t *)text, NONE, bounds, format, NULL);
	dc.SelectFont(pfntOld);
	dc.SetTextColor(old_text_color);

	return height;
}

void field_explanation_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	match_line_base(725);

	field_dialog_data *field_data = (field_dialog_data *)GetWindowLong(window, GWL_USERDATA);
	field_information *field_info = field_data ? field_data->field_info : NULL;
	c_string_resource explanation_text(field_info ? (char const *)field_info->field->definition : "");
	CStatic border(GetDlgItem(window, IDC_EXPLANATION_BORDER));
	CStatic title(GetDlgItem(window, IDC_EXPLANATION_TITLE));
	CStatic text(GetDlgItem(window, IDC_EXPLANATION_TEXT));
	CWindow parent_win(window);

	match_assert(THIS_FILE, __LINE__Var + 11, parent_win);
	match_assert(THIS_FILE, __LINE__Var + 12, field_data);
	match_assert(THIS_FILE, __LINE__Var + 13, field_info);
	match_assert(THIS_FILE, __LINE__Var + 14, border);
	match_assert(THIS_FILE, __LINE__Var + 15, title);
	match_assert(THIS_FILE, __LINE__Var + 16, text);

	if (!field_data->initialized)
	{
		CRect dialog_bounds;
		CRect border_bounds;
		CRect title_bounds;
		CRect text_bounds;
		CSize border_offset;
		CSize text_offset;
		CSize text_insets;
		short text_height;
		short title_height;
		short parent_height;
		c_string_resource field_name(field_info->field->name);
		bool has_title = wcslen(field_name.c_str()) > 0;
		bool has_text = wcslen(explanation_text.c_str()) > 0;

		GetWindowRect(window, &dialog_bounds);
		border.GetWindowRect(&border_bounds);
		title.GetWindowRect(&title_bounds);
		text.GetWindowRect(&text_bounds);
		text_offset = dialog_bounds.Size() - text_bounds.Size();
		text_insets = text_bounds.TopLeft() - dialog_bounds.TopLeft();

		if (!has_title)
		{
			text_insets.cy -= title_bounds.Size().cy;
			text_offset.cy -= title_bounds.Size().cy;
		}

		border_offset = dialog_bounds.Size() - border_bounds.Size();
		text_height = has_text ? get_preferred_height(text, explanation_text.c_str()) : 0;
		title_height = has_title ? title_bounds.Size().cy : 0;
		parent_height = has_text ? text_offset.cy + text_height : text_offset.cy;

		CRect new_rect = dialog_bounds;

		ScreenToClient(GetParent(window), (POINT *)&dialog_bounds);
		ScreenToClient(GetParent(window), (POINT *)&dialog_bounds + 1);
		parent_win.SetWindowPos(NULL, 0, 0, dialog_bounds.Size().cx, parent_height, SWP_NOOWNERZORDER | SWP_NOZORDER | SWP_NOMOVE);
		GetWindowRect(window, &dialog_bounds);
		text.SetWindowPos(NULL, text_insets.cx, text_insets.cy, text_bounds.Size().cx, text_height, SWP_SHOWWINDOW | SWP_NOZORDER);
		title.SetWindowPos(NULL, 0, 0, title_bounds.Size().cx, title_height, SWP_SHOWWINDOW | SWP_NOZORDER | SWP_NOMOVE);
		border.SetWindowPos(NULL, 0, 0, dialog_bounds.Size().cx - border_offset.cx, dialog_bounds.Size().cy - border_offset.cy, SWP_SHOWWINDOW | SWP_NOZORDER | SWP_NOMOVE);

		{
			CWindow local_parent_win(window);
			CFontHandle font(local_parent_win.GetFont());
			CFontHandle title_font;
			LOGFONT lf;
			CString title_str(field_name.c_str());

			title_str.MakeUpper();
			title.SetWindowText(title_str);
			font.GetLogFont(&lf);
			lf.lfWeight = FW_BOLD;
			title_font.CreateFontIndirect(&lf);
			title.SetFont(title_font);
		}

		text.SetWindowText(explanation_text.c_str());
	}
}
