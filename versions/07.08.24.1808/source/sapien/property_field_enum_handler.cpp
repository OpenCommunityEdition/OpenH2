/* ---------- headers */

#include "stdafx.h"
#include "sapien/property_field_enum_handler.h"

#include "architect/h2alang/h2alang.h"
#include "guerilla/enum_items.h"
#include "math/real_math.h"
#include "sapien/property_field_private_definitions.h"
#include "sapien/resource.h"
#include "sapien/selection_updater.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\property_field_enum_handler.cpp"

/* ---------- types */

/* Sets the value of an enum. */
class c_enum_updater : public c_selection_updater
{
public:
	c_enum_updater(long value) :
		m_value(value)
	{
	}

	virtual void update(tag_field const *field, void *data) const
	{
		tag_field_set_enum(field, data, m_value);
	}

private:
	long m_value;
};

/* The dialog of an enum field: a list of its values, with their colors if the definition has some. */
class field_enum_dialog_handler : public field_info_dialog_base, public CWindow, public CWinDataExchange<field_enum_dialog_handler>
{
public:
	virtual void create(field_information *field, HWND window, property_view_interface *view)
	{
		field_info_dialog_base::create(field, window, view);
		m_field = field;
		m_address = m_field->address;
		m_hWnd = window;

		return;
	}

	virtual void reset_address(void *address)
	{
		CComboBox enum_combo = GetDlgItem(IDC_FIELD_ENUM);

		m_address = address;
		InvalidateRect(NULL);
		::EnumChildWindows(*this, EnumChildProc, is_field_writable(m_field, m_address));
		enum_combo.SetCurSel(m_address ? m_items.get_item_index(tag_field_get_enum(m_field->field, m_address)) : NONE);

		return;
	}

	BEGIN_MSG_MAP(field_enum_dialog_handler)
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		MESSAGE_HANDLER(WM_MEASUREITEM, OnMeasureItem)
		MESSAGE_HANDLER(WM_DRAWITEM, OnDrawItem)
		MESSAGE_HANDLER(WM_CTLCOLOREDIT, OnControlColor)
		MESSAGE_HANDLER(WM_CTLCOLORSTATIC, OnControlColor)
		COMMAND_HANDLER(IDC_FIELD_ENUM, CBN_SELENDOK, OnSelEndOk)
	match_end_msg_map(THIS_FILE, 54)

	LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		enum_definition const *definition = (enum_definition const *)m_field->field->definition;
		CComboBox enum_combo = GetDlgItem(IDC_FIELD_ENUM);

		m_items.set_definition(definition);

		long string_count = m_items.get_count();

		enum_combo.InitStorage(string_count, 0);

		for (long string_index = 0; string_index < string_count; string_index++)
		{
			enum_combo.AddString(0);
		}

		enum_combo.SetCurSel(m_address ? m_items.get_item_index(tag_field_get_enum(m_field->field, m_address)) : NONE);

		if (sticky_ai_enum_focus)
		{
			enum_combo.SetFocus();
		}

		sticky_ai_enum_focus = false;

		return FALSE;
	}

	LRESULT OnMeasureItem(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		bHandled = wParam == IDC_FIELD_ENUM;

		if (wParam == IDC_FIELD_ENUM)
		{
			MEASUREITEMSTRUCT *measure_item = (MEASUREITEMSTRUCT *)lParam;
		}

		return TRUE;
	}

	LRESULT OnDrawItem(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		bHandled = wParam == IDC_FIELD_ENUM;

		if (bHandled)
		{
			enum_definition const *definition = (enum_definition const *)m_field->field->definition;
			DRAWITEMSTRUCT *draw_item = (DRAWITEMSTRUCT *)lParam;

			if (definition && draw_item->itemID != NONE && draw_item->itemID < m_items.get_count())
			{
				CDCHandle dc = draw_item->hDC;
				COLORREF text_color = dc.GetTextColor();
				COLORREF background_color = dc.GetBkColor();

				if (draw_item->itemState & ODS_SELECTED)
				{
					dc.SetTextColor(::GetSysColor(COLOR_HIGHLIGHTTEXT));
					dc.SetBkColor(::GetSysColor(COLOR_HIGHLIGHT));
				}

				{
					CBrush brush = ::CreateSolidBrush(dc.GetBkColor());
					CPen pen = ::CreatePen(PS_SOLID, 1, dc.GetBkColor());
					HBRUSH old_brush = dc.SelectBrush(brush);
					HPEN old_pen = dc.SelectPen(pen);

					dc.Rectangle(&draw_item->rcItem);
					dc.SelectBrush(old_brush);
					dc.SelectPen(old_pen);
				}

				if (definition->colors)
				{
					real_rgb_color palette_color = definition->colors[draw_item->itemID];
					CBrush brush = ::CreateSolidBrush(RGB(palette_color.red * 255.0f, palette_color.green * 255.0f, palette_color.blue * 255.0f));
					CPen pen = ::CreatePen(PS_SOLID, 1, RGB(0, 0, 0));
					HBRUSH old_brush = dc.SelectBrush(brush);
					HPEN old_pen = dc.SelectPen(pen);
					CRect rect = draw_item->rcItem;

					rect.top++;
					rect.bottom--;
					rect.left++;
					rect.right = rect.left + 20;
					dc.Rectangle(&rect);
					dc.SelectBrush(old_brush);
					dc.SelectPen(old_pen);
					rect = draw_item->rcItem;
					rect.left += 23;
					dc.DrawText(c_string_resource(m_items.get_name(draw_item->itemID)).c_str(), -1, &rect, DT_SINGLELINE);
				}
				else
				{
					dc.DrawText(c_string_resource(m_items.get_name(draw_item->itemID)).c_str(), -1, &draw_item->rcItem, DT_SINGLELINE);
				}

				if (draw_item->itemState & ODS_FOCUS)
				{
					dc.DrawFocusRect(&draw_item->rcItem);
				}

				dc.SetTextColor(text_color);
				dc.SetBkColor(background_color);
			}
		}

		return TRUE;
	}

	LRESULT OnControlColor(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		LRESULT result = ::DefWindowProc(*this, uMsg, wParam, lParam);
		CDCHandle dc = (HDC)wParam;
		COLORREF color = parent_view()->can_display_field_data(m_field->field, m_address) ? dc.GetTextColor() : RGB(128, 128, 128);

		dc.SetTextColor(color);
		dc.SetBkMode(TRANSPARENT);
		bHandled = TRUE;

		return result;
	}

	LRESULT OnSelEndOk(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		CComboBox enum_combo = GetDlgItem(IDC_FIELD_ENUM);
		long old_item_index = m_items.get_item_index(tag_field_get_enum(m_field->field, m_address));
		long value = enum_combo.GetCurSel();
		bool changed = m_address && (old_item_index != value || parent_view()->can_display_field_data(m_field->field, m_address));

		::EnumChildWindows(m_hWnd, EnumChildProc, is_field_writable(m_field, m_address));

		if (m_address)
		{
			value = m_items.get_value(enum_combo.GetCurSel());
		}

		if (changed)
		{
			c_enum_updater updater(value);

			parent_view()->update_field(m_field->field, m_address, &updater);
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

	static bool sticky_ai_enum_focus;

private:
	field_information *m_field;
	void *m_address;
	c_enum_items m_items;
};

/* ---------- globals */

bool field_enum_dialog_handler::sticky_ai_enum_focus = false;

/* ---------- code */

field_info_dialog_base *create_enum_dialog(field_information *field)
{
	return new field_enum_dialog_handler;
}
