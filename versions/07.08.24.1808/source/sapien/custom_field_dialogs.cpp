/* ---------- headers */

#include "stdafx.h"
#include "sapien/custom_field_dialogs.h"
#include "architect/h2alang/h2alang.h"
#include "decorators/decorator_definitions.h"
#include "guerilla/tag_information.h"
#include "hs/hs.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "models/model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/object_placement.h"
#include "objects/object_scenario_definitions.h"
#include "objects/objects.h"
#include "objects/scenery_definitions.h"
#include "sapien/bit_vector.h"
#include "sapien/camera_point_game_view_message_handler.h"
#include "sapien/create_tool_cursor.h"
#include "sapien/dynamic_context_menu.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/light_volume_picker.h"
#include "sapien/object_name_index_handler.h"
#include "sapien/property_field_private_definitions.h"
#include "sapien/property_view_interface.h"
#include "sapien/resource.h"
#include "sapien/scenario_block_field_extractor.h"
#include "sapien/selection_updater.h"
#include "sapien/tag_block_interface.h"
#include "scenario/scenario.h"
#include "scenario/scenario_object_definitions.h"
#include "structures/structure_runtime_decals.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_field_values.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_editing.h"
#include "tag_files/tag_group_tags.h"

#include <set>

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\custom_field_dialogs.cpp"

enum
{
	/* the buttons of the flags have the numbers from here on */
	FIRST_FLAG_BUTTON_ID = 10000,

	MAXIMUM_STRING_LENGTH = 256,
	SLIDER_STEP_COUNT = 10
};

/* The texts are those of 2004: h2alang.dll, which has them now, is not at hand. */
enum
{
	_string_none = 21, /* "NONE" */
	_string_x_axis_positive = 2146, /* "x-axis positive" */
	_string_x_axis_negative,
	_string_y_axis_positive,
	_string_y_axis_negative,
	_string_z_axis_positive,
	_string_z_axis_negative,
	_string_default_pathfinding, /* "Default pathfinding" */
	_string_random_permutation, /* "<random permutation>" */
	_string_light_editing_flags = 4984, /* "light editing flags" */
	_string_light_plane_alpha, /* "light plane alpha" */
	_string_camera_editing_flags, /* "camera editing flags" */
	_string_lock_placement_to_object, /* "lock placement to object!" */
	_string_object_editing_flags, /* "object editing flags" */
	_string_manual_bsp_flags = 4991 /* "manual bsp flags" */
};

/* ---------- types */

typedef bool (*custom_flags_update_proc)(unsigned long flags, long bit_index, bool value, property_view_interface *view);

/* ---------- prototypes/SCENARIO_BLOCK_FIELD_EXTRACTOR.CPP */

e_object_type object_type_from_block_interface(tag_block_interface *block_interface);
long editor_get_object_index(e_object_type object_type, long scenario_datum_index);

/* ---------- prototypes */

bool on_scenario_object_editing_flags_update(unsigned long flags, long bit_index, bool value, property_view_interface *view);

/* ---------- globals */

extern tag_block_definition scenario_decorator_set_palette_entry_block;
extern enum_definition scenery_pathfinding_policy_enum;

static char const *scenario_object_editing_flags_strings[] =
{
	MAKEINTRESOURCEA(_string_lock_placement_to_object)
};

static flags_definition scenario_object_editing_flags_definition = { NUMBEROF(scenario_object_editing_flags_strings), scenario_object_editing_flags_strings };
static unsigned long global_scenario_object_editing_flags = 0;

/* ---------- structures */

class custom_field_dialog_handler : public field_info_dialog_base
{
public:
	virtual void create(field_information *in_field, HWND window, property_view_interface *view)
	{
		field_info_dialog_base::create(in_field, window, view);
		field = in_field;
	}

protected:
	field_information *field;
};

template<typename t_dialog, int t_dialog_id>
class custom_factory : public field_info_dialog_factory
{
public:
	virtual int get_dialog_id(field_information *field)
	{
		return t_dialog_id;
	}

	virtual field_info_dialog_handler *create(field_information *field, HWND window, property_view_interface *view)
	{
		t_dialog *dialog = new t_dialog;

		dialog->create(field, window, view);

		return dialog;
	}

	virtual void dispose(field_info_dialog_handler *handler)
	{
		delete handler;
	}
};

class firing_point_offset_dialog : public custom_field_dialog_handler, public CWindow, public CWinDataExchange<firing_point_offset_dialog>
{
public:
	virtual void reset_address(void *address)
	{
	}

	BEGIN_MSG_MAP(firing_point_offset_dialog)
		m_hWnd = hWnd;
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		COMMAND_CODE_HANDLER(EN_CHANGE, OnChange)
	match_end_msg_map(THIS_FILE, 95)

	BEGIN_DDX_MAP(firing_point_offset_dialog)
		DDX_FLOAT(IDC_FIRING_POINT_HEIGHT, firing_point_height)
		DDX_FLOAT(IDC_FIRING_POINT_VARIANCE, firing_point_variance)
	END_DDX_MAP()

	LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		DoDataExchange(DDX_LOAD);

		return 0;
	}

	LRESULT OnChange(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		DoDataExchange(DDX_SAVE);

		return 0;
	}
};

class decal_alignment_dialog : public custom_field_dialog_handler, public CWindow, public CWinDataExchange<decal_alignment_dialog>
{
public:
	virtual void reset_address(void *address)
	{
	}

	BEGIN_DDX_MAP(decal_alignment_dialog)
	END_DDX_MAP()

	BEGIN_MSG_MAP(decal_alignment_dialog)
		m_hWnd = hWnd;
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		COMMAND_CODE_HANDLER(CBN_SELCHANGE, OnSelectionChange)
	match_end_msg_map(THIS_FILE, 162)

	LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		DoDataExchange(DDX_LOAD);
		axis = GetDlgItem(IDC_DECAL_ALIGNMENT_AXIS);
		axis.ResetContent();
		axis.AddString(c_string_resource(_string_none).c_str());
		axis.AddString(c_string_resource(_string_x_axis_positive).c_str());
		axis.AddString(c_string_resource(_string_x_axis_negative).c_str());
		axis.AddString(c_string_resource(_string_y_axis_positive).c_str());
		axis.AddString(c_string_resource(_string_y_axis_negative).c_str());
		axis.AddString(c_string_resource(_string_z_axis_positive).c_str());
		axis.AddString(c_string_resource(_string_z_axis_negative).c_str());
		axis.SetCurSel(decal_alignment_axis);

		return 0;
	}

	LRESULT OnSelectionChange(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		DoDataExchange(DDX_SAVE);
		decal_alignment_axis = axis.GetCurSel();

		return 0;
	}

private:
	CComboBox axis;
};

/* The pathfinding policy that the definitions of the selected scenery have in common. */
class c_scenery_default_pathfinding_dialog : public custom_field_dialog_handler, public CWindow
{
public:
	BEGIN_MSG_MAP(c_scenery_default_pathfinding_dialog)
		m_hWnd = hWnd;
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
	match_end_msg_map(THIS_FILE, 391)

	LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		::SetWindowText(GetDlgItem(IDC_FIELD_NAME), c_string_resource(_string_default_pathfinding).c_str());
		::EnableWindow(GetDlgItem(IDC_STRING_EDIT), FALSE);

		return 0;
	}

	virtual void reset_address(void *address)
	{
		long policy = NONE;

		if (address && parent_view())
		{
			bit_vector const &selected_items = parent_view()->get_selected_items();

			if (selected_items.first_set_flag() != NONE)
			{
				tag_block_interface *block = parent_view()->get_block_interface();

				if (block->get_definition() == &scenario_scenery_block)
				{
					tag_block_interface *palette = block->resolve_block_reference(&scenario_scenery_palette_block);
					long palette_count = palette->count();
					bit_vector selected_palette_entries(palette_count);

					for (long index = selected_items.first_set_flag(); index != NONE; index = selected_items.next_set_flag(index))
					{
						s_scenario_object const *scenario_object = (s_scenario_object const *)block->get_element(index);

						if (IN_RANGE(scenario_object->header.palette_entry_index, 0, palette_count - 1))
						{
							selected_palette_entries.set_flag(scenario_object->header.palette_entry_index, true);
						}
					}

					for (long palette_index = selected_palette_entries.first_set_flag(); palette_index != NONE; palette_index = selected_palette_entries.next_set_flag(palette_index))
					{
						tag_reference const *reference = (tag_reference const *)palette->get_element(palette_index);

						if (reference->index != NONE)
						{
							scenery_definition const *definition = (scenery_definition const *)tag_get(SCENERY_DEFINITION_TAG, reference->index);

							if (policy == NONE)
							{
								policy = definition->scenery.pathfinding_policy;
							}
							else if (policy != definition->scenery.pathfinding_policy)
							{
								policy = NONE;
								break;
							}
						}
					}
				}
			}
		}

		if (policy != NONE && IN_RANGE(policy, 0, scenery_pathfinding_policy_enum.count - 1))
		{
			::SetWindowText(GetDlgItem(IDC_STRING_EDIT), c_string_resource(scenery_pathfinding_policy_enum.strings[policy]).c_str());
		}
		else
		{
			::SetWindowText(GetDlgItem(IDC_STRING_EDIT), _T(""));
		}
	}
};

/* A check box for each flag; a flag with a '!' in its name gets a button. */
class c_flags_dialog_base : public custom_field_dialog_handler, public CWindow
{
public:
	BEGIN_MSG_MAP(c_flags_dialog_base)
		m_hWnd = hWnd;
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		MESSAGE_HANDLER(WM_CTLCOLORSTATIC, OnColorControl)
		COMMAND_CODE_HANDLER(BN_CLICKED, OnButtonClick)
	match_end_msg_map(THIS_FILE, 476)

	LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		CStatic box_frame;
		HFONT font = GetFont();
		long flag_count = get_flag_count();
		long flag_height;

		::SetWindowText(GetDlgItem(IDC_FIELD_NAME), get_name());

		{
			CButton button = GetDlgItem(IDC_FLAG);
			CRect button_rect;

			button.GetWindowRect(&button_rect);
			flag_height = button_rect.Height();
			button.ShowWindow(SW_HIDE);
			button.Detach();
		}

		CWindow list_box = GetDlgItem(IDC_FLAGS_FRAME);

		if (flag_count > 0)
		{
			CRect rcPos;
			CRect client;

			list_box.GetWindowRect(&rcPos);
			list_box.GetClientRect(&client);
			::ScreenToClient(GetParent(), (POINT *)&rcPos.left);
			::ScreenToClient(GetParent(), (POINT *)&rcPos + 1);

			long border_height = rcPos.Height() - client.Height();

			rcPos.bottom = rcPos.top + border_height + flag_height * flag_count;
			box_frame.Create(*this, rcPos, NULL, WS_CHILD | WS_VISIBLE, WS_EX_CLIENTEDGE);

			GetWindowRect(&rcPos);
			rcPos.bottom = rcPos.top + border_height + flag_height * flag_count;
			::ScreenToClient(GetParent(), (POINT *)&rcPos.left);
			::ScreenToClient(GetParent(), (POINT *)&rcPos + 1);
			MoveWindow(&rcPos);
		}
		else
		{
			CWindow name = GetDlgItem(IDC_FIELD_NAME);

			name.ShowWindow(SW_HIDE);
			name.Detach();
		}

		list_box.ShowWindow(SW_HIDE);
		list_box.Detach();

		if (flag_count > 0)
		{
			CRect rect;
			CRect client;

			box_frame.GetClientRect(&client);
			box_frame.ClientToScreen(&client);
			ScreenToClient((POINT *)&client.left);
			ScreenToClient((POINT *)&client.right);

			rect = client;
			rect.left += 2;
			rect.bottom = rect.top + flag_height;

			long bit_index;
			CButton button;

			for (bit_index = 0; bit_index < flag_count; bit_index++)
			{
				CString flag_name = get_flag_name(bit_index);
				bool is_button = wcsrchr(flag_name, L'!') != NULL;

				button.Create(m_hWnd, rect, flag_name, (bit_index == 0 ? WS_GROUP | WS_TABSTOP : 0) | WS_CHILD | WS_VISIBLE | (is_button ? BS_PUSHBUTTON : BS_AUTOCHECKBOX) | BS_FLAT);
				button.SetWindowLong(GWL_ID, FIRST_FLAG_BUTTON_ID + bit_index);
				button.SetFont(font);
				rect += CSize(0, flag_height);
				button.Invalidate();
				button.SetWindowPos(box_frame, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE);
				button.Detach();
			}
		}

		return 0;
	}

	LRESULT OnColorControl(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		long control_id = ::GetDlgCtrlID((HWND)lParam);

		if (control_id >= FIRST_FLAG_BUTTON_ID)
		{
			if (uMsg == WM_CTLCOLORSTATIC)
			{
				CDCHandle dc((HDC)wParam);

				dc.SetBkMode(TRANSPARENT);

				if (can_display_flag(control_id - FIRST_FLAG_BUTTON_ID))
				{
				}
				else
				{
					dc.SetTextColor(RGB(128, 128, 128));
				}

				return (LRESULT)::GetSysColorBrush(COLOR_WINDOW);
			}
			else if (uMsg == WM_CTLCOLORBTN)
			{
				CDCHandle dc((HDC)wParam);

				dc.SetBkMode(TRANSPARENT);

				if (can_display_flag(control_id - FIRST_FLAG_BUTTON_ID))
				{
				}
				else
				{
					dc.SetTextColor(RGB(128, 128, 128));
				}

				return (LRESULT)::GetStockObject(WHITE_BRUSH);
			}
		}

		bHandled = FALSE;

		return 0;
	}

	LRESULT OnButtonClick(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		CButton changed_btn = GetDlgItem(wID);
		bool checked = changed_btn.GetCheck() == BST_CHECKED;

		update_flag(get_flags(), wID - FIRST_FLAG_BUTTON_ID, checked);

		return 0;
	}

protected:
	virtual wchar_t const *get_name() = 0;
	virtual CString get_flag_name(long bit_index) = 0;
	virtual long get_flag_count() = 0;
	virtual unsigned long get_flags() = 0;

	virtual bool can_display_flag(long bit_index)
	{
		return true;
	}

	virtual void update_flag(unsigned long flags, long bit_index, bool value)
	{
	}

	void update_buttons()
	{
		unsigned long flags = get_flags();

		for (long bit_index = 0; bit_index < get_flag_count(); bit_index++)
		{
			CButton btn = GetDlgItem(FIRST_FLAG_BUTTON_ID + bit_index);

			btn.SetCheck(TEST_FLAG(flags, bit_index));
		}
	}

	void set_editable_flags(unsigned long editable_flags)
	{
		for (long bit_index = 0; bit_index < get_flag_count(); bit_index++)
		{
			CButton btn = GetDlgItem(FIRST_FLAG_BUTTON_ID + bit_index);
			bool editable = TEST_FLAG(editable_flags, bit_index);

			if (editable != (btn.IsWindowEnabled() != FALSE))
			{
				btn.Invalidate();
				btn.EnableWindow(editable);
			}
		}
	}
};

/* The flags of a definition, which stand in a variable of the editor. */
class custom_flags_dialog : public c_flags_dialog_base
{
public:
	custom_flags_dialog(flags_definition *definition, unsigned long *flags, custom_flags_update_proc update_proc, char const *name_string) :
		flags(flags),
		definition(definition),
		update_proc(update_proc)
	{
		name = c_string_resource(name_string).c_str();
	}

	virtual void reset_address(void *address)
	{
		update_buttons();
	}

protected:
	virtual wchar_t const *get_name()
	{
		return name;
	}

	virtual CString get_flag_name(long bit_index)
	{
		match_assert(THIS_FILE, 722, definition);

		return c_string_resource(definition->strings[bit_index]).c_str();
	}

	virtual long get_flag_count()
	{
		match_assert(THIS_FILE, 728, definition);

		return definition->count;
	}

	virtual unsigned long get_flags()
	{
		return *flags;
	}

	virtual void update_flag(unsigned long new_flags, long bit_index, bool value)
	{
		if (!update_proc || update_proc(new_flags, bit_index, value, parent_view()))
		{
			SET_FLAG(*flags, bit_index, value);
		}
	}

private:
	unsigned long *flags;
	flags_definition *definition;
	custom_flags_update_proc update_proc;
	CString name;
};

class light_volume_editing_flags_dialog : public custom_flags_dialog
{
public:
	light_volume_editing_flags_dialog() :
		custom_flags_dialog(&light_volume_editing_flags_definition, &global_light_volume_editing_flags_value, on_light_editing_flags_update, MAKEINTRESOURCEA(_string_light_editing_flags))
	{
	}
};

/* A slider for a value from 0 to 1. */
class custom_slider_dialog : public custom_field_dialog_handler, public CWindow
{
public:
	custom_slider_dialog(real *value, char const *name) :
		value(value),
		name(name)
	{
	}

	virtual void reset_address(void *address)
	{
	}

	BEGIN_MSG_MAP(custom_slider_dialog)
		m_hWnd = hWnd;
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		MESSAGE_HANDLER(WM_HSCROLL, OnScroll)
	match_end_msg_map(THIS_FILE, 768)

	LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		CStatic name_static = GetDlgItem(IDC_FIELD_NAME);

		name_static.SetWindowText(name);

		CTrackBarCtrl slider = GetDlgItem(IDC_SLIDER);

		slider.SetRange(0, SLIDER_STEP_COUNT);
		slider.SetPos(*value * slider.GetRangeMax());

		return 0;
	}

	LRESULT OnScroll(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		CTrackBarCtrl slider = GetDlgItem(IDC_SLIDER);

		if ((HWND)lParam == slider)
		{
			*value = (real)slider.GetPos() / (real)slider.GetRangeMax();
		}

		return 0;
	}

private:
	real *value;
	CString name;
};

class light_volume_alpha_slider : public custom_slider_dialog
{
public:
	light_volume_alpha_slider() :
		custom_slider_dialog(&light_plane_alpha, MAKEINTRESOURCEA(_string_light_plane_alpha))
	{
	}
};

class camera_point_editing_flags_dialog : public custom_flags_dialog
{
public:
	camera_point_editing_flags_dialog() :
		custom_flags_dialog(&camera_point_editing_flags_definition, &global_camera_point_editing_flags_value, NULL, MAKEINTRESOURCEA(_string_camera_editing_flags))
	{
	}
};

/* Has one flag, a button: the objects of the selected placements give them the places where they are now. */
class c_scenario_object_editing_flags_dialog : public custom_flags_dialog
{
public:
	c_scenario_object_editing_flags_dialog() :
		custom_flags_dialog(&scenario_object_editing_flags_definition, &global_scenario_object_editing_flags, on_scenario_object_editing_flags_update, MAKEINTRESOURCEA(_string_object_editing_flags))
	{
	}
};

/* Gives the field of the selected items a string. */
class c_string_selection_updater : public c_selection_updater
{
public:
	c_string_selection_updater(char const *string) :
		m_string(string)
	{
	}

	virtual void update(tag_field const *field, void *data) const
	{
		tag_field_set_string(field, data, c_string_converter(m_string).get_utf8());
	}

private:
	CString m_string;
};

/* The dialog of a string whose color tells whether it is valid. */
class c_custom_string_dialog_handler : public custom_field_dialog_handler, public CWindow
{
public:
	c_custom_string_dialog_handler(char const *name) :
		updating(false),
		string(NULL),
		name(name)
	{
	}

	virtual void reset_address(void *address)
	{
		if (!updating)
		{
			string = (char *)address;

			char new_text[MAXIMUM_STRING_LENGTH] = "";

			if (string)
			{
				tag_field_get_string(field->field, string, new_text, sizeof(new_text));
			}

			updating = true;
			edit.EnableWindow(string != NULL);
			edit.SetWindowText(c_string_converter(new_text).get_wide());
			edit.SetReadOnly(!is_field_writable(field, string));
			updating = false;
		}
	}

	BEGIN_MSG_MAP(c_custom_string_dialog_handler)
		m_hWnd = hWnd;

		if (!updating)
		{
			MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
			MESSAGE_HANDLER(WM_CTLCOLOREDIT, OnColorEdit)
			COMMAND_CODE_HANDLER(EN_CHANGE, OnFieldChange)
		}
	match_end_msg_map(THIS_FILE, 961)

	LRESULT OnFieldChange(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		if (string)
		{
			char new_text[MAXIMUM_STRING_LENGTH] = "";
			wchar_t str[MAXIMUM_STRING_LENGTH];

			edit.GetWindowText(str, MAXIMUM_STRING_LENGTH);
			csstrnzcpy(new_text, c_string_converter(str).get_utf8(), sizeof(new_text));
			updating = true;

			c_string_selection_updater updater(new_text);

			parent_view()->update_field(field->field, string, &updater);
			edit.Invalidate();
			updating = false;
		}

		return 0;
	}

	LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		edit = GetDlgItem(IDC_STRING_EDIT);
		edit.SetLimitText(tag_field_max_string_size(field->field));

		CStatic field_name_static = GetDlgItem(IDC_FIELD_NAME);

		field_name_static.SetWindowText(name);

		return 0;
	}

	virtual LRESULT OnColorEdit(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled) = 0;

protected:
	bool updating;
	char *string;
	CEdit edit;
	CString name;
};

/* The name of a script; it is red as long as there is no such script. */
class c_hs_string_dialog_handler : public c_custom_string_dialog_handler
{
public:
	c_hs_string_dialog_handler() :
		c_custom_string_dialog_handler("Script")
	{
	}

	virtual LRESULT OnColorEdit(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		CDCHandle dc((HDC)wParam);
		LRESULT result = ::DefWindowProc(*this, uMsg, wParam, lParam);

		if (string && ::GetDlgCtrlID((HWND)lParam) == IDC_STRING_EDIT && hs_find_script_by_name(string) == NONE)
		{
			dc.SetTextColor(RGB(255, 0, 0));
		}

		return result;
	}
};

/* The variant of an object; the right button shows a menu with those of its model. */
class c_object_variant_string_dialog_handler : public c_custom_string_dialog_handler
{
public:
	class c_variant_menu : public c_dynamic_context_menu
	{
	public:
		c_variant_menu(HWND parent, CPoint point, object_definition const *definition) :
			c_dynamic_context_menu(parent, point),
			selected_variant(NONE)
		{
			CMenuHandle menu = get_menu();

			if (definition->object.model.index != NONE)
			{
				s_model_definition const *model = model_definition_get(definition->object.model.index);

				for (long variant_index = 0; variant_index < model->variants.count; variant_index++)
				{
					s_model_variant const *variant = TAG_BLOCK_GET_ELEMENT(&model->variants, variant_index, s_model_variant);

					add_item(menu, variant->name, c_string_converter(string_id_get_string_const(variant->name)).get_wide());
				}
			}
		}

		long selected_variant;         /* a string_id */

	protected:
		virtual void on_open_submenu(CMenuHandle menu, long value, long index)
		{
			return;
		}

		virtual void on_select_item(long value)
		{
			selected_variant = value;
		}
	};

	c_object_variant_string_dialog_handler() :
		c_custom_string_dialog_handler("Variant")
	{
	}

	BEGIN_MSG_MAP(c_object_variant_string_dialog_handler)
		if (!updating)
		{
			CHAIN_MSG_MAP(c_custom_string_dialog_handler)
			MESSAGE_HANDLER(WM_RBUTTONDOWN, OnRightButtonDown)
		}
	match_end_msg_map(THIS_FILE, 1062)

	LRESULT OnRightButtonDown(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		if (parent_view()->can_edit_field_data(field->field, string))
		{
			std::set<object_definition const *> object_definitions;
			tag_block_interface *block = parent_view()->get_block_interface();
			bit_vector const &selected_items = parent_view()->get_selected_items();

			for (long index = selected_items.first_set_flag(); index != NONE; index = selected_items.next_set_flag(index))
			{
				s_scenario_object const *scenario_object = (s_scenario_object const *)block->get_element(index);
				object_definition const *definition = scenario_object_get_object_definition(global_scenario_get(), scenario_object);

				if (definition)
				{
					object_definitions.insert(definition);
				}
			}

			if (object_definitions.size() == 1)
			{
				c_variant_menu variant_menu(*this, CPoint(lParam), *object_definitions.begin());

				variant_menu.run();

				if (variant_menu.selected_variant != NONE && variant_menu.selected_variant != 0)
				{
					char const *variant_name = string_id_get_string_const((string_id)variant_menu.selected_variant);

					edit.SetWindowText(c_string_converter(variant_name).get_wide());
				}
			}
		}

		return 0;
	}

	virtual LRESULT OnColorEdit(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		CDCHandle dc((HDC)wParam);
		LRESULT result = ::DefWindowProc(*this, uMsg, wParam, lParam);

		if (string && ::GetDlgCtrlID((HWND)lParam) == IDC_STRING_EDIT)
		{
			if (parent_view()->can_display_field_data(field->field, string))
			{
			}
			else
			{
				dc.SetTextColor(RGB(128, 128, 128));
			}
		}

		return result;
	}
};

/* What the decorator tool paints. */
struct s_decorator_brush_reference
{
	unsigned long type_flags;       /* the e_decorator_type that can be selected; 0 for all */
	long palette_index;
	long class_index;
	long permutation_index;         /* NONE for a random one */
};

class c_decorator_set_dialog_handler : public custom_field_dialog_handler, public CWindow, public CWinDataExchange<c_decorator_set_dialog_handler>
{
public:
	c_decorator_set_dialog_handler() :
		m_updating(false),
		m_brush(NULL)
	{
	}

private:
	void update_sets(bool fill_sets, bool fill_classes, bool fill_permutations)
	{
		tag_block_interface *palette = parent_view()->resolve_block_reference(&scenario_decorator_set_palette_entry_block);

		if (fill_sets)
		{
			m_set_index_map.clear();
			m_sets.ResetContent();

			if (m_brush && palette)
			{
				long selection = NONE;

				for (long palette_index = 0, palette_count = palette->count(); palette_index < palette_count; palette_index++)
				{
					tag_reference const *set = (tag_reference const *)palette->get_element(palette_index);

					if (!m_brush->type_flags || set_has_type(set->index, m_brush->type_flags))
					{
						wchar_t name_buffer[256];

						palette->get_element_name(palette_index, name_buffer, NUMBEROF(name_buffer));

						long string_index = m_sets.InsertString(m_set_index_map.size(), name_buffer);

						match_assert(THIS_FILE, 1258, string_index==(long)m_set_index_map.size());
						m_set_index_map.new_element() = palette_index;
					}

					if (palette_index == m_brush->palette_index)
					{
						selection = m_set_index_map.size() - 1;
					}
				}

				if (selection == NONE)
				{
					selection = m_set_index_map.size() - 1;
				}

				m_sets.SetCurSel(selection);
				if (selection != NONE)
				{
					m_brush->palette_index = m_set_index_map.element(selection);
				}
				else
				{
					m_brush->palette_index = NONE;
				}
			}
		}

		update_classes(palette, fill_classes, fill_permutations);
	}

public:
	LRESULT OnSetChange(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		if (m_brush)
		{
			m_brush->palette_index = m_set_index_map.element(m_sets.GetCurSel());
			update_sets(false, true, true);
		}

		return 0;
	}

	LRESULT OnClassChange(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		if (m_brush)
		{
			m_brush->class_index = m_class_index_map.element(m_classes.GetCurSel());
			update_sets(false, false, true);
		}

		return 0;
	}

	LRESULT OnPermutationChange(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		if (m_brush)
		{
			/* the first line is the random permutation */
			m_brush->permutation_index = m_permutations.GetCurSel() - 1;
		}

		return 0;
	}

	LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		m_sets = GetDlgItem(IDC_DECORATOR_SET);
		m_classes = GetDlgItem(IDC_DECORATOR_CLASS);
		m_permutations = GetDlgItem(IDC_DECORATOR_PERMUTATION);

		return 0;
	}

	BEGIN_MSG_MAP(c_decorator_set_dialog_handler)
		m_hWnd = hWnd;

		if (!m_updating)
		{
			MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
			COMMAND_HANDLER(IDC_DECORATOR_SET, CBN_SELENDOK, OnSetChange)
			COMMAND_HANDLER(IDC_DECORATOR_CLASS, CBN_SELENDOK, OnClassChange)
			COMMAND_HANDLER(IDC_DECORATOR_PERMUTATION, CBN_SELENDOK, OnPermutationChange)
		}
	match_end_msg_map(THIS_FILE, 1181)

	virtual void reset_address(void *address)
	{
		m_brush = (s_decorator_brush_reference *)address;
		update_sets(true, true, true);
	}

private:
	void update_classes(tag_block_interface *palette, bool fill_classes, bool fill_permutations)
	{
		c_decorator_set_definition const *set = NULL;

		if (m_brush && palette && IN_RANGE(m_brush->palette_index, 0, palette->count() - 1))
		{
			tag_reference const *reference = (tag_reference const *)palette->get_element(m_brush->palette_index);

			if (reference->index != NONE)
			{
				set = c_decorator_set_definition::get(reference->index);

				if (fill_classes)
				{
					m_class_index_map.clear();
					m_classes.ResetContent();

					long selection = NONE;

					for (long class_index = 0, class_count = set->get_class_count(); class_index < class_count; class_index++)
					{
						long string_index = NONE;

						if (!m_brush->type_flags || TEST_FLAG(m_brush->type_flags, set->get_class(class_index).get_type()))
						{
							string_index = m_classes.InsertString(m_class_index_map.size(), c_string_converter(string_id_get_string_const(set->get_class(class_index).get_name())).get_wide());
							match_assert(THIS_FILE, 1325, string_index==(long)m_class_index_map.size());
							m_class_index_map.new_element() = class_index;
						}

						if (class_index == m_brush->class_index)
						{
							selection = string_index;
						}
					}

					if (selection == NONE)
					{
						selection = m_class_index_map.size() - 1;
					}

					m_classes.SetCurSel(selection);
					if (selection != NONE)
					{
						m_brush->class_index = m_class_index_map.element(selection);
					}
					else
					{
						m_brush->class_index = NONE;
					}
				}
			}
		}

		update_permutations(set, fill_permutations);
	}

	void update_permutations(c_decorator_set_definition const *set, bool fill_permutations)
	{
		if (fill_permutations)
		{
			m_permutations.ResetContent();
			m_permutations.InsertString(0, c_string_resource(_string_random_permutation).c_str());

			if (m_brush && set && IN_RANGE(m_brush->class_index, 0, set->get_class_count() - 1))
			{
				c_decorator_class_definition const &decorator_class = set->get_class(m_brush->class_index);

				for (long permutation_index = 0, permutation_count = decorator_class.get_permutation_count(); permutation_index < permutation_count; permutation_index++)
				{
					m_permutations.InsertString(permutation_index + 1, c_string_converter(string_id_get_string_const(decorator_class.get_permutation(permutation_index).get_name())).get_wide());
				}

				m_brush->permutation_index = PIN(m_brush->permutation_index, NONE, decorator_class.get_permutation_count() - 1);
				m_permutations.SetCurSel(m_brush->permutation_index + 1);
			}
		}
	}

	static bool set_has_type(long set_index, unsigned long type_flags)
	{
		bool result = false;

		if (set_index != NONE)
		{
			c_decorator_set_definition const *set = c_decorator_set_definition::get(set_index);

			for (long class_index = 0, class_count = set->get_class_count(); class_index < class_count; class_index++)
			{
				if (TEST_FLAG(type_flags, set->get_class(class_index).get_type()))
				{
					result = true;
					break;
				}
			}
		}

		return result;
	}

	bool m_updating;
	s_decorator_brush_reference *m_brush;
	CComboBox m_sets;
	CComboBox m_classes;
	CComboBox m_permutations;
	array_template<long> m_set_index_map;
	array_template<long> m_class_index_map;
};

/* ---------- globals */

real firing_point_height;
real firing_point_variance;
long decal_alignment_axis;

/* The structure bsps in which an object is placed by hand. */
class c_manual_bsp_flags_dialog : public c_flags_dialog_base
{
public:
	class c_flags_updater : public c_selection_updater
	{
	public:
		c_flags_updater(unsigned long flags) :
			m_flags(flags)
		{
		}

		virtual void update(tag_field const *field, void *data) const
		{
			tag_field_set_flags(field, data, m_flags);
		}

	private:
		unsigned long m_flags;
	};

	c_manual_bsp_flags_dialog() :
		m_address(NULL)
	{
		m_name = c_string_resource(_string_manual_bsp_flags).c_str();
	}

protected:
	virtual wchar_t const *get_name()
	{
		return m_name;
	}

	virtual CString get_flag_name(long bit_index)
	{
		char const *flag_name = "";
		scenario *scenario = global_scenario_get();

		if (IN_RANGE(bit_index, 0, scenario->structure_bsp_references.count - 1))
		{
			scenario_structure_bsp_reference const *reference = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1439, scenario)->structure_bsp_references, bit_index, scenario_structure_bsp_reference);

			flag_name = tag_name_strip_path(reference->structure_bsp.name);
		}

		return flag_name;
	}

	virtual long get_flag_count()
	{
		return global_scenario_get()->structure_bsp_references.count;
	}

	virtual unsigned long get_flags()
	{
		return tag_field_get_flags(field->field, m_address);
	}

	virtual bool can_display_flag(long bit_index)
	{
		return parent_view()->can_display_field_data(field->field, m_address);
	}

	virtual void update_flag(unsigned long flags, long bit_index, bool value)
	{
		SET_FLAG(flags, bit_index, value);

		c_flags_updater updater(flags);

		parent_view()->update_field(field->field, m_address, &updater);
		parent_view()->set_modified();
	}

public:
	virtual void reset_address(void *address)
	{
		m_address = address;
		update_buttons();

		if (parent_view()->can_edit_field_data(field->field, m_address))
		{
			set_editable_flags(FLAG_RANGE(0, get_flag_count()));
		}
		else
		{
			set_editable_flags(0);
		}

		for (long bit_index = 0; bit_index < get_flag_count(); bit_index++)
		{
			CButton btn = GetDlgItem(FIRST_FLAG_BUTTON_ID + bit_index);

			btn.Invalidate(FALSE);
		}
	}

private:
	CString m_name;
	void *m_address;
};

static custom_factory<firing_point_offset_dialog, IDD_FIRING_POINT_OFFSET> firing_point_offset_factory;
static custom_factory<decal_alignment_dialog, IDD_DECAL_ALIGNMENT> decal_alignment_factory;
static custom_factory<c_hs_string_dialog_handler, IDD_STRING> hs_string_factory;
static custom_factory<c_object_variant_string_dialog_handler, IDD_STRING> object_variant_string_factory;
static custom_factory<light_volume_editing_flags_dialog, IDD_FLAGS> light_volume_editing_flags_factory;
static custom_factory<light_volume_alpha_slider, IDD_SLIDER> light_volume_alpha_factory;
static custom_factory<c_scenery_default_pathfinding_dialog, IDD_STRING> scenery_default_pathfinding_factory;
static custom_factory<camera_point_editing_flags_dialog, IDD_FLAGS> camera_point_editing_flags_factory;
static custom_factory<c_scenario_object_editing_flags_dialog, IDD_FLAGS> scenario_object_editing_flags_factory;
static custom_factory<c_decorator_set_dialog_handler, IDD_DECORATOR_SET> decorator_set_factory;
static custom_factory<c_manual_bsp_flags_dialog, IDD_FLAGS> manual_bsp_flags_factory;

/* ---------- code */

/* Nothing in the program calls this function; its name and those of its parameters are guesses. */
void decal_get_alignment_vector(scenario_decal const *decal, real_vector3d *alignment)
{
	match_line_base(121);

	if (decal_alignment_axis)
	{
		real_point3d position;
		real_euler_angles2d angles;
		real_vector3d direction;
		s_editor_collision_result collision;

		angles.yaw = decal->yaw * DECAL_YAW_SCALE;
		angles.pitch = decal->pitch * DECAL_PITCH_SCALE;
		vector3d_from_euler_angles2d(&direction, &angles);
		point_from_line3d(&decal->position, &direction, -0.1f, &position);

		if (editor_collision_test_vector(&position, &direction, 0, NONE, &collision))
		{
			short axis = (short)((decal_alignment_axis - 1) / 2);
			short sign = (short)((decal_alignment_axis - 1) % 2);

			match_assert(THIS_FILE, __LINE__Var + 21, axis < 3 && axis >= 0);

			real_vector3d vec = { 0.0f, 0.0f, 0.0f };

			vec.n[axis] = (real)(sign ? 1 : -1);
			subtract_vectors3d(&vec, &collision.plane.n, alignment);
		}
	}
}

bool on_scenario_object_editing_flags_update(unsigned long flags, long bit_index, bool value, property_view_interface *view)
{
	switch (bit_index)
	{
	case 0:
	{
		tag_block_interface *block = view->get_block_interface();

		if (block->can_edit())
		{
			e_object_type object_type = object_type_from_block_interface(block);
			bit_vector const &selected_items = view->get_selected_items();

			for (long index = selected_items.first_set_flag(); index != NONE; index = selected_items.next_set_flag(index))
			{
				long object_index = editor_get_object_index(object_type, index);

				if (object_index != NONE && object_try_and_get(object_index))
				{
					s_scenario_object *scenario_object = (s_scenario_object *)block->get_element(index);
					real_vector3d forward;
					real_vector3d up;
					real_matrix4x3 matrix;

					object_get_origin(object_index, &scenario_object->object.position);
					object_get_orientation(object_index, &forward, &up);
					matrix4x3_from_point_and_vectors(&matrix, global_origin3d, &forward, &up);
					matrix4x3_rotation_to_angles(&matrix, &scenario_object->object.rotation);
					scenario_object->object.placement_flags.set(_scenario_object_placement_create_at_rest_bit, true);
				}
			}

			global_editor_facade->reset_views(true);
		}
		break;
	}
	}

	return true;
}

void initialize_custom_field_dialog_maps(std::map<unsigned long, field_info_dialog_factory *> *factory_map)
{
	match_line_base(1531);

	match_assert(THIS_FILE, __LINE__Var + 1, factory_map);
	match_assert(THIS_FILE, __LINE__Var + 2, !factory_map->size());

	(*factory_map)['blah'] = &decal_alignment_factory;
	(*factory_map)['hsbl'] = &hs_string_factory;
	(*factory_map)['lflg'] = &light_volume_editing_flags_factory;
	(*factory_map)['allg'] = &light_volume_alpha_factory;
	(*factory_map)['vari'] = &object_variant_string_factory;
	(*factory_map)['cmed'] = &camera_point_editing_flags_factory;
	(*factory_map)['name'] = object_name_handler_factory;
	(*factory_map)['path'] = &scenery_default_pathfinding_factory;
	(*factory_map)['obed'] = &scenario_object_editing_flags_factory;
	(*factory_map)['dset'] = &decorator_set_factory;
	(*factory_map)['mbsp'] = &manual_bsp_flags_factory;
}
