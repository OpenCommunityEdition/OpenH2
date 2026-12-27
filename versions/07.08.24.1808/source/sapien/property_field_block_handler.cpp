/* ---------- headers */

#include "stdafx.h"

#include <boost/scoped_ptr.hpp>

#include "architect/h2alang/h2alang.h"
#include "sapien/property_field_block_handler.h"
#include "sapien/property_field_private_definitions.h"
#include "sapien/resource.h"
#include "sapien/editor_scenario_palette.h"
#include "sapien/guerilla_view.h"
#include "sapien/property_view.h"
#include "sapien/single_element_block_interface.h"
#include "math/real_math.h"
#include "sapien/selection_updater.h"
#include "tag_files/tag_field_values.h"
#include "tag_files/tag_group_editing.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\property_field_block_handler.cpp"

/* ---------- types */

/* Puts a block that was changed in place of the old one. */
class c_block_selection_updater : public c_selection_updater
{
public:
	c_block_selection_updater(tag_block *updated_block) :
		m_updated_block(updated_block)
	{
		match_assert(THIS_FILE, 26, m_updated_block);
	}

	virtual void update(tag_field const *field, void *data) const
	{
		match_assert(THIS_FILE, 31, field->type==_field_block);

		if (data != m_updated_block)
		{
			csmemcpy(data, m_updated_block, sizeof(tag_block));
		}
	}

private:
	tag_block *m_updated_block;
};

/* Changes nothing, but remembers the block of the tag itself, which the dialog only has a copy of. */
class c_evil_block_selection_updater : public c_selection_updater
{
public:
	c_evil_block_selection_updater(tag_block *updated_block) :
		m_actual_block(NULL),
		m_updated_block(updated_block)
	{
		match_assert(THIS_FILE, 50, m_updated_block);
	}

	virtual void update(tag_field const *field, void *data) const
	{
		match_assert(THIS_FILE, 55, field->type==_field_block);

		if (data != m_updated_block)
		{
			m_actual_block = static_cast<tag_block *>(data);
		}
	}

	tag_block *get_block_evilly() const
	{
		return m_actual_block ? m_actual_block : m_updated_block;
	}

private:
	mutable tag_block *m_actual_block;
	tag_block *m_updated_block;
};

/* The dialog of a block: chooses one of its elements, and shows the fields of that element in a view of their own. */
class field_block_dialog_handler : public field_info_dialog_base, public CWindow, public CWinDataExchange<field_block_dialog_handler>, public c_embedded_tag_view_parent_interface
{
public:
	field_block_dialog_handler() :
		view(this)
	{
	}

	virtual void on_field_updated(tag_field const *field, void const *address, c_selection_updater const *updater)
	{
		parent_view()->refresh_fields();
	}

	virtual void create(field_information *field, HWND window, property_view_interface *view)
	{
		field_info_dialog_base::create(field, window, view);
		field_info = field;
		reset_block(field_info->address);
		m_hWnd = window;
	}

	void reset_block(void *address)
	{
		actual_block = (tag_block *)address;

		long parent_index = get_parent_index();

		if (parent_index != NONE)
		{
			parent_element.reset(new single_element_block_interface(parent_view()->get_block_interface()));
			parent_element->reset_index(parent_index);
			block_interface = parent_element->resolve_block_reference(actual_block->definition);
			match_assert(THIS_FILE, 133, (!actual_block && !block_interface) || (block_interface && actual_block && block_interface->matches_real_block(actual_block)));
		}
		else
		{
			block_interface = NULL;
			parent_element.reset();
		}
	}

	virtual void reset_address(void *address)
	{
		reset_block(address);
		InvalidateRect(NULL);
		set_index(get_element_index());
		reset_block_box();
	}

	void set_index(long index)
	{
		element_index = actual_block && actual_block->count ? PIN(index, 0, actual_block->count - 1) : NONE;

		bool enabled = enable_state();

		view.ResetView(parent_view()->get_tag_index(), ((tag_block_definition const *)field_info->field->definition)->current_field_set->field_ptr, block_interface,
			enabled ? element_index : NONE, enabled && element_index != NONE ? block_interface->get_element(element_index) : NULL, true);
	}

	long get_parent_index()
	{
		return parent_view()->get_single_selected_index();
	}

	long get_element_index() const
	{
		return element_index;
	}

	bool enable_state()
	{
		return actual_block && get_parent_index() != NONE;
	}

	void reset_block_box()
	{
		block_box.ResetContent();

		if (enable_state())
		{
			long count = actual_block ? actual_block->count : 0;

			for (long index = 0; index < count; index++)
			{
				wchar_t name_storage[256];

				block_interface->get_element_name(index, name_storage, NUMBEROF(name_storage));
				block_box.AddString(name_storage);
			}
		}

		block_box.EnableWindow(actual_block && actual_block->count);
		block_box.SetCurSel(get_element_index());

		bool can_add = enable_state() && !block_interface->full();
		bool can_delete = enable_state() && block_interface->count();

		add_button.EnableWindow(can_add);
		insert_button.EnableWindow(can_add && block_interface->count());
		duplicate_button.EnableWindow(can_add && block_interface->count());
		delete_button.EnableWindow(can_delete);
		delete_all_button.EnableWindow(can_delete);
	}

	BEGIN_MSG_MAP(field_block_dialog_handler)
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		MESSAGE_HANDLER(WM_CTLCOLORSTATIC, OnColorControl)
		MESSAGE_HANDLER(WM_ENABLE, OnEnable)
		MESSAGE_HANDLER(WM_CLOSE, OnClose)
		COMMAND_HANDLER(IDC_BLOCK_ADD, BN_CLICKED, OnAdd)
		COMMAND_HANDLER(IDC_BLOCK_INSERT, BN_CLICKED, OnInsert)
		COMMAND_HANDLER(IDC_BLOCK_DUPLICATE, BN_CLICKED, OnDuplicate)
		COMMAND_HANDLER(IDC_BLOCK_DELETE, BN_CLICKED, OnDelete)
		COMMAND_HANDLER(IDC_BLOCK_DELETE_ALL, BN_CLICKED, OnDeleteAll)
		COMMAND_HANDLER(IDC_BLOCK_ELEMENTS, CBN_DROPDOWN, OnDropDown)
		COMMAND_HANDLER(IDC_BLOCK_ELEMENTS, CBN_SELCHANGE, OnSelectionChange)
		COMMAND_HANDLER(IDC_BLOCK_ELEMENTS, CBN_SELENDOK, OnSelectionChange)
	match_end_msg_map(THIS_FILE, 120)

	LRESULT OnEnable(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		reset_block_box();

		return 0;
	}

	LRESULT OnClose(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		view.DestroyWindow();
		bHandled = FALSE;

		return 0;
	}

	LRESULT OnDropDown(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		reset_block_box();

		return 0;
	}

	LRESULT OnSelectionChange(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		if (actual_block)
		{
			set_index(block_box.GetCurSel());
		}

		return 0;
	}

	void reset_to_index(long index)
	{
		c_block_selection_updater updater(actual_block);

		parent_view()->update_field(field_info->field, actual_block, &updater);
		set_index(index);
		reset_block_box();
	}

	LRESULT OnAdd(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		long index = tag_block_add_element(actual_block);

		if (index != NONE)
		{
			reset_to_index(index);
		}

		return 0;
	}

	LRESULT OnInsert(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		c_evil_block_selection_updater updater(actual_block);

		parent_view()->update_field(field_info->field, actual_block, &updater);
		match_assert(THIS_FILE, 380, updater.get_block_evilly());

		long index = tag_block_insert_element_and_adjust_indexes(parent_view()->get_tag_index(), updater.get_block_evilly(), get_element_index());

		*actual_block = *updater.get_block_evilly();

		if (index != NONE)
		{
			reset_to_index(get_element_index());
		}

		return 0;
	}

	LRESULT OnDuplicate(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		long index = tag_block_duplicate_element(actual_block, get_element_index());

		if (index != NONE)
		{
			reset_to_index(index);
		}

		return 0;
	}

	LRESULT OnDelete(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		c_evil_block_selection_updater updater(actual_block);

		parent_view()->update_field(field_info->field, actual_block, &updater);
		match_assert(THIS_FILE, 405, updater.get_block_evilly());

		tag_block_delete_element_and_adjust_indexes(parent_view()->get_tag_index(), updater.get_block_evilly(), get_element_index());
		*actual_block = *updater.get_block_evilly();
		reset_to_index(get_element_index());

		return 0;
	}

	LRESULT OnDeleteAll(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		if (MessageBox(c_string_resource(2145).c_str(), L"", MB_YESNO) == IDYES)
		{
			c_evil_block_selection_updater updater(actual_block);

			parent_view()->update_field(field_info->field, actual_block, &updater);
			match_assert(THIS_FILE, 418, updater.get_block_evilly());

			tag_block_delete_all_elements_and_adjust_indexes(parent_view()->get_tag_index(), updater.get_block_evilly());
			*actual_block = *updater.get_block_evilly();
			reset_to_index(NONE);
		}

		return 0;
	}

	LRESULT OnColorControl(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		CDCHandle dc((HDC)wParam);
		LRESULT result = ::DefWindowProc(*this, uMsg, wParam, lParam);
		HWND control = (HWND)lParam;
		int control_id = ::GetDlgCtrlID(control);

		if (control_id == IDC_BLOCK_NAME)
		{
			dc.SetBkMode(TRANSPARENT);
			result = (LRESULT)::GetStockObject(GRAY_BRUSH);
		}

		return result;
	}

	LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		add_button.Attach(GetDlgItem(IDC_BLOCK_ADD));
		insert_button.Attach(GetDlgItem(IDC_BLOCK_INSERT));
		duplicate_button.Attach(GetDlgItem(IDC_BLOCK_DUPLICATE));
		delete_button.Attach(GetDlgItem(IDC_BLOCK_DELETE));
		delete_all_button.Attach(GetDlgItem(IDC_BLOCK_DELETE_ALL));
		block_box.Attach(GetDlgItem(IDC_BLOCK_ELEMENTS));
		reset_block_box();

		CStatic border(GetDlgItem(IDC_BLOCK_TITLE_BAR));

		border.SetWindowLong(GWL_STYLE, border.GetStyle() | WS_CLIPSIBLINGS);

		CStatic block_name(GetDlgItem(IDC_BLOCK_NAME));
		wchar_t buf[256];

		block_name.SetWindowText(csstrnupr(field_info->get_visible_name(buf, NUMBEROF(buf) - 1), NUMBEROF(buf)));

		{
			CFontHandle font(block_name.GetFont());
			LOGFONT lf;

			font.GetLogFont(&lf);
			lf.lfWeight = FW_BOLD;
			font.Detach();
			font.CreateFontIndirect(&lf);
			block_name.SetFont(font);
		}

		view.Create(m_hWnd, CWindow::rcDefault, NULL, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN, WS_EX_CONTROLPARENT);
		set_index(0);

		CStatic left_border(GetDlgItem(IDC_BLOCK_SIDE_BAR));
		CStatic block_field_static(GetDlgItem(IDC_BLOCK_FIELDS));
		CRect block_field_rect;

		block_field_static.GetWindowRect(&block_field_rect);
		ScreenToClient(&block_field_rect);

		CRect rect;

		GetWindowRect(&rect);
		ScreenToClient(&rect);

		CRect block_view_rect;

		view.SetWindowPos(NULL, block_field_rect.left, block_field_rect.top, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER);
		view.GetWindowRect(&block_view_rect);
		ScreenToClient(&block_view_rect);
		SetWindowPos(NULL, 0, 0, MAX(rect.right, block_view_rect.right), MAX(block_field_rect.top, block_view_rect.bottom), SWP_NOMOVE | SWP_NOZORDER | SWP_NOOWNERZORDER);
		GetWindowRect(&rect);
		ScreenToClient(&rect);

		CRect border_rect;

		left_border.GetWindowRect(&border_rect);
		ScreenToClient(&border_rect);
		left_border.SetWindowPos(NULL, 0, 0, border_rect.Width(), rect.Height() - border_rect.top, SWP_NOMOVE | SWP_NOZORDER | SWP_NOOWNERZORDER);

		return 0;
	}

private:
	field_information *field_info;
	CComboBox block_box;
	CEmbeddedGuerillaView view;
	long element_index;
	boost::scoped_ptr<single_element_block_interface> parent_element;
	tag_block *actual_block;
	tag_block_interface *block_interface;
	CButton add_button;
	CButton insert_button;
	CButton duplicate_button;
	CButton delete_button;
	CButton delete_all_button;
};

/* ---------- code */

field_info_dialog_base *create_block_dialog(field_information *field)
{
	return new field_block_dialog_handler;
}
