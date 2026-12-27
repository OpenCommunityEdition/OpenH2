/* ---------- headers */

#include "stdafx.h"
#include "property_complex_field_defs.h"
#include "bitmaps/bitmaps_inlines.h"
#include "cseries/cseries_errors.h"
#include "guerilla/tag_information.h"
#include "math/color_math.h"
#include "resource.h"

/* ---------- constants */

#define THIS_FILE "property_complex_field_defs.cpp"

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
static short get_preferred_height(HWND window, char *text);

/* ---------- globals */

color_dialog_style_definition styles[NUMBER_OF_COLOR_DIALOG_STYLES] =
{
	{4, {"a", "r", "g", "b"}},
	{3, {"r", "g", "b", "x"}},
	{4, {"a", "h", "s", "v"}},
	{3, {"h", "s", "v", "x"}}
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

HWND create_flags_check_box(HWND window, field_information *field_info, flags_definition *definition)
{
	HFONT font;
	HWND check_box_window;
	HWND list_box;
	CRect rect;
	CRect client;
	long check_box_height;
	long flag_index;

	if (GetDlgItem(window, FIRST_FLAG_CHECK_BOX_ID))
	{
		return NULL;
	}

	CStatic box_frame;

	font = CWindow(window).GetFont();
	match_assert(THIS_FILE, 37, definition);
	check_box_window = GetDlgItem(window, IDC_FLAG_CHECK_BOX);
	GetWindowRect(check_box_window, &client);
	check_box_height = client.Height();
	ShowWindow(check_box_window, SW_HIDE);
	list_box = GetDlgItem(window, IDC_FLAGS_BORDER);

	if (definition->count)
	{
		long border_height;

		GetWindowRect(list_box, &rect);
		GetClientRect(list_box, &client);
		CWindow(window).GetParent().ScreenToClient(&rect.TopLeft());
		CWindow(window).GetParent().ScreenToClient(&rect.BottomRight());
		border_height = rect.Height() - client.Height();
		rect.bottom = rect.top + definition->count * check_box_height + border_height;
		box_frame.Create(window, rect, NULL, WS_CHILD | WS_VISIBLE, WS_EX_CLIENTEDGE);
		SetProp(window, "index", (HANDLE)NONE);
		GetWindowRect(window, &rect);
		rect.bottom = rect.top + definition->count * check_box_height + border_height;
		CWindow(window).GetParent().ScreenToClient(&rect.TopLeft());
		CWindow(window).GetParent().ScreenToClient(&rect.BottomRight());
		CWindow(window).MoveWindow(&rect);
	}
	else
	{
		CWindow(window).GetDlgItem(IDC_FIELD_NAME).ShowWindow(SW_HIDE);
	}

	ShowWindow(list_box, SW_HIDE);

	if (definition->count)
	{
		box_frame.GetClientRect(&client);
		box_frame.ClientToScreen(&client);
		ScreenToClient(window, &client.TopLeft());
		ScreenToClient(window, &client.BottomRight());
		rect = client;
		rect.left += 2;
		rect.bottom = rect.top + check_box_height;

		for (flag_index = 0; flag_index < definition->count; flag_index++)
		{
			CButton button;

			button.Create(window, &rect, field_info->unpack_name_field(temporary, definition->strings[flag_index], sizeof(temporary), NONE),
				WS_CHILD | WS_VISIBLE | BS_FLAT | BS_AUTOCHECKBOX | (flag_index ? 0 : WS_GROUP | WS_TABSTOP));
			button.SetDlgCtrlID(FIRST_FLAG_CHECK_BOX_ID + flag_index);
			SetProp(button, "Check status", NULL);
			button.SetFont(font);
			OffsetRect(&rect, 0, check_box_height);
			button.Invalidate();
			button.SetWindowPos(box_frame, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE);
		}
	}

	if (!check_box_dc.m_hDC)
	{
		CBitmapHandle bmp;

		check_box_dc.CreateCompatibleDC(GetDC(window));
		bmp.LoadBitmap(IDB_CHECK_BOXES);
		check_box_dc.SelectBitmap(bmp);
	}

	return box_frame;
}

bool field_flags_color_control(HWND window, UINT message, WPARAM wparam, LPARAM lparam, long &result)
{
	if (GetDlgCtrlID((HWND)lparam) >= FIRST_FLAG_CHECK_BOX_ID)
	{
		if (message == WM_CTLCOLORSTATIC)
		{
			SetBkMode((HDC)wparam, TRANSPARENT);
			result = (long)GetSysColorBrush(COLOR_WINDOW);
		}
		else if (message == WM_CTLCOLORBTN)
		{
			SetBkMode((HDC)wparam, TRANSPARENT);
			result = (long)GetStockObject(WHITE_BRUSH);
		}

		return true;
	}

	return false;
}

void field_flags_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	field_dialog_data *field_data = (field_dialog_data *)GetWindowLong(window, GWL_USERDATA);
	field_information *field_info = field_data ? field_data->field_info : NULL;
	flags_definition *definition = field_info && field_info->field ? (flags_definition *)field_info->field->definition : NULL;
	long flag_index;

	match_assert(THIS_FILE, 253, field_data);
	match_assert(THIS_FILE, 254, field_info);
	SetProp(window, "disabled", (HANDLE)(address == NULL));

	if (!field_data->initialized)
	{
		create_flags_check_box(window, field_info, definition);
		field_data->initialized = true;
	}

	if (address)
	{
		if (save)
		{
			for (flag_index = 0; flag_index < definition->count; flag_index++)
			{
				CButton check_box(GetDlgItem(window, FIRST_FLAG_CHECK_BOX_ID + flag_index));
				bool checked = check_box.GetCheck() != 0;

				switch (field_data->field_info->field->type)
				{
				case _field_long_flags:
					SET_FLAG(*(unsigned long *)address, flag_index, checked);
					break;

				case _field_word_flags:
					SET_FLAG(*(unsigned short *)address, flag_index, checked);
					break;

				case _field_byte_flags:
					SET_FLAG(*(unsigned char *)address, flag_index, checked);
					break;

				default:
					match_halt(THIS_FILE, 299);
					break;
				}
			}
		}
		else
		{
			for (flag_index = 0; flag_index < definition->count; flag_index++)
			{
				bool checked;

				switch (field_data->field_info->field->type)
				{
				case _field_long_flags:
					checked = TEST_FLAG(*(unsigned long *)address, flag_index);
					break;

				case _field_word_flags:
					checked = TEST_FLAG(*(unsigned short *)address, flag_index);
					break;

				case _field_byte_flags:
					checked = TEST_FLAG(*(unsigned char *)address, flag_index);
					break;

				default:
					match_halt(THIS_FILE, 322);
					break;
				}

				CButton check_box(GetDlgItem(window, FIRST_FLAG_CHECK_BOX_ID + flag_index));
				check_box.SetCheck(checked);
			}
		}
	}
}

void field_editor_color_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	field_dialog_data *field_data = (field_dialog_data *)GetWindowLong(window, GWL_USERDATA);
	field_information *field_info = field_data ? field_data->field_info : NULL;
	int style_index;
	bool real_components;

	match_assert(THIS_FILE, 378, field_data);
	match_assert(THIS_FILE, 379, field_info);
	match_assert(THIS_FILE, 380, field_info->field);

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
		match_assert(THIS_FILE, 409, FALSE);
		break;
	}

	if (!field_data->initialized)
	{
		long component_index;

		for (component_index = 0; component_index < styles[style_index].component_count; component_index++)
		{
			SetWindowText(GetDlgItem(window, color_component_name_ids[component_index]), styles[style_index].component_names[component_index]);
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
			DestroyWindow(GetDlgItem(window, IDC_COLOR_COMPONENT3));
			DestroyWindow(GetDlgItem(window, IDC_COLOR_COMPONENT_NAME3));
		}
	}

	if (message == WM_COMMAND && HIWORD(wparam) == BN_CLICKED && LOWORD(wparam) == IDC_COLOR_BUTTON)
	{
		CColorDialog picker(0, 0, window);
		real_argb_color color;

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

			if (is_debugger_present())
			{
				__debugbreak();
			}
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
				real *components = (real *)address;

				ddx.DDX_Float(color_component_ids[component_index], components[component_index], save);
				components[component_index] = PIN(components[component_index], 0.0f, 1.0f);
			}
			else
			{
				unsigned char *components = (unsigned char *)address;

				ddx.DDX_Int(color_component_ids[MAXIMUM_COLOR_COMPONENTS - 1 - component_index], components[component_index], FALSE, save);
			}
		}

		ddx.GetDlgItem(IDC_COLOR_BUTTON).Invalidate(FALSE);
	}
}

static void field_color_convert(BOOL to_real_argb, tag_field const *field, void *address, real_argb_color *color)
{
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
			match_assert(THIS_FILE, 541, FALSE);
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
			match_assert(THIS_FILE, 568, FALSE);
			break;
		}
	}
}

bool field_color_color_control(HWND window, UINT message, WPARAM wparam, LPARAM lparam, long &result)
{
	if (message == WM_DRAWITEM && ((DRAWITEMSTRUCT *)lparam)->CtlID == IDC_COLOR_BUTTON)
	{
		DRAWITEMSTRUCT *draw_item = (DRAWITEMSTRUCT *)lparam;
		CDCHandle dc(draw_item->hDC);
		CRect bounds(draw_item->rcItem);
		COLORREF outer_top_left;
		COLORREF outer_bottom_right;
		COLORREF inner_top_left;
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
		bounds.InflateRect(-1, -1);
		dc.Draw3dRect(&bounds, inner_top_left, inner_bottom_right);
		COLORREF color = GetWindowLong(GetDlgItem(window, draw_item->CtlID), GWL_USERDATA);
		bounds.InflateRect(-1, -1);
		dc.FillSolidRect(&bounds, color);

		return true;
	}

	return false;
}

void field_field_data_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	static CString text;
	field_dialog_data *field_data = (field_dialog_data *)GetWindowLong(window, GWL_USERDATA);
	field_information *field_info = field_data ? field_data->field_info : NULL;
	HWND edit = GetDlgItem(window, IDC_DATA_TEXT);
	tag_data *data = (tag_data *)address;

	match_assert(THIS_FILE, 629, field_data);
	match_assert(THIS_FILE, 630, field_info);
	match_assert(THIS_FILE, 631, field_info->field);
	match_assert(THIS_FILE, 632, edit);

	if (data && data->definition && TEST_FLAG(data->definition->flags, _tag_data_is_text_bit))
	{
		CDialogBlahHelper blah(window);

		if (!field_data->initialized)
		{
			SendMessage(edit, EM_LIMITTEXT, data->definition->maximum_size, 0);
		}

		blah.DDX_Int(IDC_DATA_SIZE, data->size, FALSE, save);

		if (!save && text)
		{
			if (data->size)
			{
				strncpy(text.GetBufferSetLength(data->size), (char const *)data->address, data->size);
				text.ReleaseBuffer();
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
				strcpy((char *)data->address, text);
				blah.DDX_Int(IDC_DATA_SIZE, data->size, FALSE, FALSE);
			}
			else
			{
				error(_error_immediate, "error: couldn't resize tag data");
			}
		}
	}
	else
	{
		EnableWindow(edit, FALSE);
	}
}

static short get_preferred_height(HWND window, char *text)
{
	CWindowDC dc(window);
	HFONT font = (HFONT)SendMessage(window, WM_GETFONT, 0, 0);
	RECT bounds;
	COLORREF old_text_color;
	HGDIOBJ pfntOld;
	long height;

	GetClientRect(window, &bounds);
	SetBkMode(dc, TRANSPARENT);
	old_text_color = SetTextColor(dc, GetSysColor(COLOR_WINDOWTEXT));
	pfntOld = SelectObject(dc, font);
	height = DrawTextEx(dc, text, NONE, &bounds, DT_CALCRECT | DT_WORDBREAK | DT_VCENTER, NULL);
	SelectObject(dc, pfntOld);
	SetTextColor(dc, old_text_color);

	return (short)height;
}

void field_explanation_exchange(bool save, tag_field const *field, void *address, HWND parent_win, UINT message, WPARAM wparam, LPARAM lparam)
{
	field_dialog_data *field_data = (field_dialog_data *)GetWindowLong(parent_win, GWL_USERDATA);
	field_information *field_info = field_data ? field_data->field_info : NULL;
	char *explanation_text = field_info ? (char *)field_info->field->definition : NULL;
	HWND border = GetDlgItem(parent_win, IDC_EXPLANATION_BORDER);
	HWND title = GetDlgItem(parent_win, IDC_EXPLANATION_TITLE);
	HWND text = GetDlgItem(parent_win, IDC_EXPLANATION_TEXT);

	match_assert(THIS_FILE, 695, parent_win);
	match_assert(THIS_FILE, 696, field_data);
	match_assert(THIS_FILE, 697, field_info);
	match_assert(THIS_FILE, 698, border);
	match_assert(THIS_FILE, 699, title);
	match_assert(THIS_FILE, 700, text);

	if (!field_data->initialized)
	{
		bool has_title = strlen(field_info->field->name) > 0;
		bool has_text = strlen(explanation_text) > 0;
		CRect dialog_bounds;
		CRect border_bounds;
		CRect title_bounds;
		CRect text_bounds;
		CSize border_size;
		CSize text_offset;
		CSize border_offset;
		CPoint text_insets;
		short text_height;
		short title_height;
		short parent_height;

		GetWindowRect(parent_win, &dialog_bounds);
		GetWindowRect(border, &border_bounds);
		GetWindowRect(title, &title_bounds);
		GetWindowRect(text, &text_bounds);
		text_offset = dialog_bounds.Size() - text_bounds.Size();
		text_insets = text_bounds.TopLeft() - dialog_bounds.TopLeft();

		if (!has_title)
		{
			long height = title_bounds.Height();

			text_insets.y -= height;
			text_offset.cy -= height;
		}

		border_offset = dialog_bounds.Size() - border_bounds.Size();
		text_height = has_text ? get_preferred_height(text, explanation_text) : 0;
		title_height = has_title ? title_bounds.Height() : 0;
		parent_height = has_text ? text_offset.cy + text_height : text_offset.cy;
		ScreenToClient(GetParent(parent_win), &dialog_bounds.TopLeft());
		ScreenToClient(GetParent(parent_win), &dialog_bounds.BottomRight());
		CWindow(parent_win).SetWindowPos(NULL, 0, 0, dialog_bounds.Width(), parent_height, SWP_NOOWNERZORDER | SWP_NOZORDER | SWP_NOMOVE);
		GetWindowRect(parent_win, &dialog_bounds);
		CWindow(text).SetWindowPos(NULL, text_insets.x, text_insets.y, text_bounds.Width(), text_height, SWP_SHOWWINDOW | SWP_NOZORDER);
		CWindow(title).SetWindowPos(NULL, 0, 0, title_bounds.Width(), title_height, SWP_SHOWWINDOW | SWP_NOZORDER | SWP_NOMOVE);
		border_size = dialog_bounds.Size() - border_offset;
		CWindow(border).SetWindowPos(NULL, 0, 0, border_size.cx, border_size.cy, SWP_SHOWWINDOW | SWP_NOZORDER | SWP_NOMOVE);

		{
			CFontHandle font(CWindow(parent_win).GetFont());
			CFontHandle title_font;
			CString title_str(field_info->field->name);
			LOGFONT lf;

			title_str.MakeUpper();
			SetWindowText(title, title_str);
			font.GetLogFont(&lf);
			lf.lfWeight = FW_BOLD;
			title_font.CreateFontIndirect(&lf);
			SendMessage(title, WM_SETFONT, (WPARAM)title_font.m_hFont, TRUE);
		}

		SetWindowText(text, explanation_text);
	}
}
