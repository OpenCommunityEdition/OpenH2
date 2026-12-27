/* ---------- headers */

#include "stdafx.h"
#include "sapien/property_field_block_index_handler.h"
#include "sapien/counting_iterator.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/field_editing_blackboard.h"
#include "sapien/field_information_extractor.h"
#include "sapien/generic_blackboard.h"
#include "sapien/generic_blackboard.inl"
#include "sapien/property_field_private_definitions.h"
#include "sapien/scenario_block_field_extractor.h"
#include "sapien/selection_updater.h"
#include "sapien/tag_block_interface.h"
#include "cseries/cseries_windows.h"
#include "math/real_math.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "tool/tag_block_format_element.h"

#include <algorithm>
#include <vector>

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\property_field_block_index_handler.cpp"

enum
{
	/* the numbers of the resources; their names are not known */
	IDC_BLOCK_INDEX = 361,
	IDC_BLOCK_INDEX_EDIT = 1070,
	IDC_BLOCK_INDEX_GO_TO = 1110,
	IDC_BLOCK_INDEX_NEW = 1111,

	/* the keys typed within this time belong to one name */
	k_search_timeout_milliseconds = 1000
};

class hierarchy_item_container;

/* ---------- prototypes */

/* The container in the tree that shows the block, or NULL. */
hierarchy_item_container *find_block_hierarchy_container(tag_block_interface *block);

/* ---------- types */

typedef post_handler<field_editing_message, field_editing_descriptor> field_editing_handler;

/* Sets a block index in every selected element. */
class c_block_index_updater : public c_selection_updater
{
public:
	c_block_index_updater(long block_index) :
		m_block_index(block_index)
	{
	}

	virtual void update(tag_field const *field, void *data) const
	{
		tag_field_set_block_index(field, data, m_block_index);
	}

private:
	long m_block_index;
};

/* Tells its parent about the characters typed. */
class c_block_index_combo_box : public CWindowImpl<c_block_index_combo_box, CComboBox>
{
public:
	BEGIN_MSG_MAP(c_block_index_combo_box)
		MESSAGE_HANDLER(WM_CHAR, OnChar)
	match_end_msg_map(THIS_FILE, 52)

	LRESULT OnChar(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		int control_id = GetDlgCtrlID();
		NMCHAR nmchar;

		nmchar.hdr.code = NM_CHAR;
		nmchar.hdr.idFrom = control_id;
		nmchar.hdr.hwndFrom = *this;
		nmchar.ch = wParam;
		nmchar.dwItemPrev = lParam;

		::SendMessage(GetParent(), WM_NOTIFY, control_id, (LPARAM)&nmchar);

		return 0;
	}
};

/* Compares the names of two elements, or that of one with a text. */
struct s_block_element_name_less
{
	s_block_element_name_less(std::vector<CString> const &names) :
		names(&names)
	{
	}

	bool operator()(long first_index, long second_index) const
	{
		return names->at(first_index).CompareNoCase(names->at(second_index)) < 0;
	}

	bool operator()(long index, CString const &text) const
	{
		return names->at(index).CompareNoCase(text) < 0;
	}

	/* asked for by the library of Visual C++ 2005 when it checks the order */
	bool operator()(CString const &text, long index) const
	{
		return text.CompareNoCase(names->at(index)) < 0;
	}

	std::vector<CString> const *names;
};

/* A block index, chosen from a list with the names of the block's elements. The keys typed look for a name. */
class field_block_index_dialog_handler : public field_info_dialog_base, public CWindow, public CWinDataExchange<field_block_index_dialog_handler>
{
public:
	virtual void reset_address(void *address)
	{
		m_address = address;

		tag_block_interface *block = parent_view()->resolve_block_reference((tag_block_definition const *)m_field->field->definition);
		bool can_go_to = m_address && block && find_block_hierarchy_container(block);

		::EnableWindow(GetDlgItem(IDC_BLOCK_INDEX_GO_TO), can_go_to);
		::ShowWindow(GetDlgItem(IDC_BLOCK_INDEX_GO_TO), can_go_to ? SW_SHOW : SW_HIDE);
		::ShowWindow(GetDlgItem(IDC_BLOCK_INDEX_NEW), can_go_to && block->can_edit() && !block->full() && object_type_from_block_interface(block) == NONE ? SW_SHOW : SW_HIDE);
		::EnumChildWindows(*this, EnumChildProc, is_field_writable(m_field, m_address));
		reset_block_box();
	}

	virtual void create(field_information *field, HWND window, property_view_interface *view)
	{
		field_info_dialog_base::create(field, window, view);
		m_field = field;
		m_address = m_field->address;
		m_error = false;
		m_hWnd = window;
		m_updating = false;
	}

	virtual void reset_block_box()
	{
		m_block_box.ResetContent();
		m_block_box.AddString(NULL);

		if (m_address)
		{
			tag_block_interface *block = parent_view()->resolve_block_reference((tag_block_definition const *)m_field->field->definition);
			long element_count = block ? block->count() : 0;

			m_names.resize(element_count);

			for (long element_index = 0; element_index < element_count; element_index++)
			{
				wchar_t name_storage[256];

				block->get_element_name(element_index, name_storage, NUMBEROF(name_storage));
				m_block_box.AddString(NULL);
				m_names.at(element_index) = name_storage;
			}
		}

		sort_names();
		m_block_box.SetCurSel(get_index_for_combo_box());
		::EnumChildWindows(*this, EnumChildProc, is_field_writable(m_field, m_address));
	}

	long get_index_for_combo_box()
	{
		return m_address ? get_block_index() + 1 : NONE;
	}

	BEGIN_MSG_MAP(field_block_index_dialog_handler)
		if (!m_updating)
		{
			MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
			MESSAGE_HANDLER(WM_CTLCOLOREDIT, OnColorEdit)
			MESSAGE_HANDLER(WM_CTLCOLORLISTBOX, OnColorControl)
			MESSAGE_HANDLER(WM_CTLCOLORSTATIC, OnColorControl)
			COMMAND_HANDLER(IDC_BLOCK_INDEX, CBN_DROPDOWN, OnDropDown)
			COMMAND_HANDLER(IDC_BLOCK_INDEX, CBN_SELCHANGE, OnSelEndOk)
			COMMAND_HANDLER(IDC_BLOCK_INDEX, CBN_SELENDOK, OnSelEndOk)
			COMMAND_HANDLER(IDC_BLOCK_INDEX_GO_TO, BN_CLICKED, OnGoTo)
			COMMAND_HANDLER(IDC_BLOCK_INDEX_NEW, BN_CLICKED, OnNew)
			MESSAGE_HANDLER(WM_MEASUREITEM, OnMeasureItem)
			MESSAGE_HANDLER(WM_DRAWITEM, OnDrawItem)
			MESSAGE_HANDLER(WM_CLOSE, OnClose)
			NOTIFY_HANDLER(IDC_BLOCK_INDEX, NM_CHAR, OnChar)
		}
	match_end_msg_map(THIS_FILE, 101)

	LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		m_block_box.SubclassWindow(GetDlgItem(IDC_BLOCK_INDEX));
		reset_block_box();

		return 0;
	}

	LRESULT OnClose(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		m_block_box.UnsubclassWindow();
		m_names.clear();
		bHandled = FALSE;

		return 0;
	}

	LRESULT OnDropDown(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		reset_block_box();

		return 0;
	}

	LRESULT OnSelEndOk(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		::EnumChildWindows(m_hWnd, EnumChildProc, is_field_writable(m_field, m_address));

		if (m_address)
		{
			set_block_index(m_block_box.GetCurSel() == CB_ERR ? NONE : m_block_box.GetCurSel() - 1);
		}

		update_field();
		m_search_text.Empty();

		return 0;
	}

	/* Shows the element in the hierarchy. */
	LRESULT OnGoTo(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		tag_block_interface *block = parent_view()->resolve_block_reference((tag_block_definition const *)m_field->field->definition);

		if (block)
		{
			global_editor_facade->navigate_to_block(block, get_block_index());
		}

		return 0;
	}

	/* Adds an element to the block, and shows it. */
	LRESULT OnNew(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		if (m_address)
		{
			tag_block_interface *block = parent_view()->resolve_block_reference((tag_block_definition const *)m_field->field->definition);

			if (block && object_type_from_block_interface(block) == NONE)
			{
				long element_index = block == global_editor_facade->get_field_extractor()->get_tag_block() ? global_editor_facade->duplicate_item(true) : block->add_element();

				if (element_index != NONE && block != global_editor_facade->get_field_extractor()->get_tag_block())
				{
					generic_blackboard<field_editing_message, field_editing_descriptor> block_add_blackboard;
					std::set<field_editing_handler *> const &handlers = self_registered_handler_list<field_editing_handler>::update_handler_list(NULL, false);

					std::for_each(handlers.begin(), handlers.end(), boost::bind(&blackboard<field_editing_message, field_editing_descriptor>::add_handler, &block_add_blackboard, _1));

					field_editing_descriptor descriptor(block, false);

					block_add_blackboard.set_descriptor(descriptor);

					bit_vector fake_selection(block->count());

					fake_selection.set_flag(element_index, true);

					{
						field_editing_message message(_field_editing_message_item_added, block, NULL, NULL, NULL, fake_selection, element_index);

						block_add_blackboard.post_message(message);
					}

					{
						field_editing_message message(_field_editing_message_item_duplicated, block, NULL, NULL, NULL, fake_selection, element_index);

						block_add_blackboard.post_message(message);
					}
				}

				if (element_index != NONE)
				{
					set_block_index(element_index);
					update_field();
					global_editor_facade->navigate_to_block(block, get_block_index());
				}
			}
		}

		return 0;
	}

	LRESULT OnColorControl(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		CDCHandle dc((HDC)wParam);
		LRESULT result = ::DefWindowProc(*this, uMsg, wParam, lParam);
		COLORREF color = parent_view()->can_display_field_data(m_field->field, m_address) ? dc.GetTextColor() : RGB(128, 128, 128);

		dc.SetTextColor(color);
		dc.SetBkMode(TRANSPARENT);

		return result;
	}

	LRESULT OnColorEdit(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		CDCHandle dc((HDC)wParam);
		LRESULT result = ::DefWindowProc(*this, uMsg, wParam, lParam);
		COLORREF color = parent_view()->can_display_field_data(m_field->field, m_address) ? dc.GetTextColor() : RGB(128, 128, 128);

		dc.SetTextColor(color);
		dc.SetBkMode(TRANSPARENT);

		if (::GetDlgCtrlID((HWND)lParam) == IDC_BLOCK_INDEX_EDIT && m_error)
		{
			dc.SetTextColor(RGB(255, 0, 0));
		}

		return result;
	}

	LRESULT OnMeasureItem(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		bHandled = wParam == IDC_BLOCK_INDEX;

		if (wParam == IDC_BLOCK_INDEX)
		{
			MEASUREITEMSTRUCT *measure_item = (MEASUREITEMSTRUCT *)lParam;
		}

		return TRUE;
	}

	/* The strings of the box are empty: the names come from m_names. */
	LRESULT OnDrawItem(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		bHandled = wParam == IDC_BLOCK_INDEX;

		if (bHandled)
		{
			DRAWITEMSTRUCT *draw_item = (DRAWITEMSTRUCT *)lParam;
			long element_index = draw_item->itemID - 1;

			if (element_index == NONE || PIN(element_index, 0, (long)m_names.size() - 1) == element_index)
			{
				CDCHandle dc(draw_item->hDC);
				COLORREF text_color = dc.GetTextColor();
				COLORREF background_color = dc.GetBkColor();

				if (draw_item->itemState & ODS_SELECTED)
				{
					dc.SetTextColor(::GetSysColor(COLOR_HIGHLIGHTTEXT));
					dc.SetBkColor(::GetSysColor(COLOR_HIGHLIGHT));
				}

				{
					CBrush brush(::CreateSolidBrush(dc.GetBkColor()));
					CPen pen(::CreatePen(PS_SOLID, 1, dc.GetBkColor()));
					HBRUSH old_brush = dc.SelectBrush(brush);
					HPEN old_pen = dc.SelectPen(pen);

					dc.Rectangle(&draw_item->rcItem);
					dc.SelectBrush(old_brush);
					dc.SelectPen(old_pen);
				}

				dc.DrawText(element_index == NONE ? CString("NONE") : m_names.at(element_index), -1, &draw_item->rcItem, DT_SINGLELINE);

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

	/* Chooses the first name that is not before the characters typed. */
	LRESULT OnChar(int idCtrl, NMHDR *pnmh, BOOL &bHandled)
	{
		NMCHAR *nmchar = (NMCHAR *)pnmh;
		unsigned long time = system_milliseconds();

		if (!m_search_text.IsEmpty() && time - m_last_key_time >= k_search_timeout_milliseconds)
		{
			m_search_text.Empty();
		}

		m_last_key_time = time;
		m_search_text.AppendChar((wchar_t)nmchar->ch);

		if (!m_sorted_indices.empty())
		{
			std::vector<long>::const_iterator iter = std::lower_bound(m_sorted_indices.begin(), m_sorted_indices.end(), m_search_text, s_block_element_name_less(m_names));

			iter = PIN(iter, m_sorted_indices.begin(), m_sorted_indices.end() - 1);
			set_block_index(*iter);
			update_field();
			m_block_box.SetCurSel(*iter + 1);
			m_block_box.Invalidate(FALSE);
		}

		bHandled = FALSE;

		return 0;
	}

	static BOOL CALLBACK EnumChildProc(HWND window, LPARAM enable)
	{
		if (enable != ::IsWindowEnabled(window) && ::GetDlgCtrlID(window) != IDC_BLOCK_INDEX_GO_TO)
		{
			::InvalidateRect(window, NULL, TRUE);
			::EnableWindow(window, enable);
		}

		return TRUE;
	}

protected:
	long get_block_index()
	{
		return m_address ? tag_field_get_block_index(m_field->field, m_address) : NONE;
	}

	void set_block_index(long block_index)
	{
		tag_field_set_block_index(m_field->field, &m_block_index, block_index);
		m_block_index = block_index;
	}

	void update_field()
	{
		c_block_index_updater updater(m_block_index);

		parent_view()->update_field(m_field->field, m_address, &updater);
		parent_view()->set_modified();
	}

	void sort_names()
	{
		m_sorted_indices.resize(m_names.size());

		std::copy(make_counting_iterator<long>(0), make_counting_iterator<long>(m_sorted_indices.size()), m_sorted_indices.begin());
		std::sort(m_sorted_indices.begin(), m_sorted_indices.end(), s_block_element_name_less(m_names));
	}

	field_information *m_field;
	c_block_index_combo_box m_block_box;
	void *m_address;
	long m_block_index;
	bool m_error;
	bool m_updating;
	unsigned long m_last_key_time;
	CString m_search_text;
	std::vector<long> m_sorted_indices;
	std::vector<CString> m_names;
};

/* The same for a block that a function of the field finds: the property view does not know it. */
class field_block_index_custom_search_dialog_handler : public field_block_index_dialog_handler
{
public:
	virtual void reset_block_box()
	{
		m_block_box.ResetContent();
		m_block_box.AddString(NULL);

		if (m_address)
		{
			long tag_index = parent_view()->get_tag_index();
			tag_block *block = tag_block_index_resolve(tag_index, m_field->field, m_address, offset_pointer((void const *)m_address, -m_field->parent_element_offset()));
			long element_count = block ? block->count : 0;

			m_names.resize(element_count);

			for (long element_index = 0; element_index < element_count; element_index++)
			{
				wchar_t name_storage[256];

				format_block_element_name(tag_index, block, element_index, name_storage, NUMBEROF(name_storage));
				m_block_box.AddString(NULL);
				m_names.at(element_index) = name_storage;
			}
		}

		sort_names();
		m_block_box.SetCurSel(get_index_for_combo_box());
		::EnumChildWindows(*this, EnumChildProc, is_field_writable(m_field, m_address));
	}
};

/* ---------- code */

field_info_dialog_base *create_block_index_dialog(field_information *field)
{
	return new field_block_index_dialog_handler;
}

field_info_dialog_base *create_block_index_custom_search_dialog(field_information *field)
{
	return new field_block_index_custom_search_dialog_handler;
}
