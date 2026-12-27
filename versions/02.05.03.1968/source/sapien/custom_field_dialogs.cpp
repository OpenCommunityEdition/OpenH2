/* ---------- headers */

#include "stdafx.h"
#include "sapien/custom_field_dialogs.h"

#include "guerilla/tag_information.h"
#include "hs/hs.h"
#include "math/real_math.h"
#include "sapien/camera_point_game_view_message_handler.h"
#include "sapien/light_volume_picker.h"
#include "sapien/object_name_index_handler.h"
#include "sapien/property_view_interface.h"
#include "sapien/resource.h"
#include "sapien/scenario_environment_object_helpers.h"

/* ---------- prototypes */

/* The object has copies of these inline functions that nothing in it calls; how they were asked for is a guess. */
extern real_point3d *point_from_line3d(real_point3d const *p, real_vector3d const *v, real t, real_point3d *result);
extern real_vector3d *subtract_vectors3d(real_vector3d const *a, real_vector3d const *b, real_vector3d *result);

/* ---------- constants */

#define THIS_FILE "custom_field_dialogs.cpp"

enum
{
	/* the buttons of the flags have the numbers from here on */
	FIRST_FLAG_BUTTON_ID = 10000,

	MAXIMUM_SCRIPT_NAME_LENGTH = 31,
	SLIDER_STEP_COUNT = 10
};

/* ---------- types */

typedef bool (*custom_flags_update_proc)(unsigned long flags, long bit_index, bool value, property_view_interface *view);

/* ---------- structures */

class custom_field_dialog_handler : public field_info_dialog_handler
{
public:
	field_information *field;
	property_view_interface *view;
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

		dialog->field = field;
		dialog->view = view;

		return dialog;
	}

	virtual void dispose(field_info_dialog_handler *handler)
	{
		delete handler;
	}
};

class firing_point_offset_dialog;

/* The name of a script; it is red as long as there is no such script. */
class hs_string_bool_dialog_handler : public custom_field_dialog_handler, public CWindow, public CWinDataExchange<firing_point_offset_dialog>
{
public:
	hs_string_bool_dialog_handler() :
		updating(false),
		string(NULL)
	{
	}

	virtual void reset_address(void *address)
	{
		if (!updating)
		{
			string = (char *)address;

			const char *text = "";

			if (string)
			{
				text = string;
			}

			updating = true;
			edit.EnableWindow(string != NULL);
			edit.SetWindowText(text);
			updating = false;
		}
	}

	BEGIN_MSG_MAP(hs_string_bool_dialog_handler)
		m_hWnd = hWnd;
		if (updating)
		{
			return FALSE;
		}
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		MESSAGE_HANDLER(WM_CTLCOLOREDIT, OnColorEdit)
		COMMAND_CODE_HANDLER(EN_CHANGE, OnFieldChange)
	END_MSG_MAP()

	LRESULT OnFieldChange(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		if (string)
		{
			char new_text[MAXIMUM_SCRIPT_NAME_LENGTH + 1] = "";

			edit.GetWindowText(new_text, MAXIMUM_SCRIPT_NAME_LENGTH);

			updating = true;
			view->update_field(field->field, string, new_text);
			edit.Invalidate();
			updating = false;
		}

		return 0;
	}

	LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		edit = GetDlgItem(IDC_STRING_EDIT);
		edit.SetLimitText(MAXIMUM_SCRIPT_NAME_LENGTH);
		::SetWindowText(GetDlgItem(IDC_FIELD_NAME), "Script");

		return 0;
	}

	LRESULT OnColorEdit(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		CDCHandle dc((HDC)wParam);
		LRESULT result = ::DefWindowProc(*static_cast<CWindow *>(this), uMsg, wParam, lParam);

		if (string && ::GetDlgCtrlID((HWND)lParam) == IDC_STRING_EDIT && hs_find_script_by_name(string) == NONE)
		{
			dc.SetTextColor(RGB(255, 0, 0));
		}

		return result;
	}

private:
	bool updating;
	char *string;
	CEdit edit;
};

static custom_factory<hs_string_bool_dialog_handler, IDD_STRING> hs_string_bool_factory;

/* A slider for a value from 0 to 1. */
class custom_slider_dialog : public custom_field_dialog_handler, public CWindow
{
public:
	custom_slider_dialog(real *value, const char *name) :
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
	END_MSG_MAP()

	LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		CWindow name_static = GetDlgItem(IDC_FIELD_NAME);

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
			long maximum = slider.GetRangeMax();

			*value = (real)slider.GetPos() / maximum;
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
		custom_slider_dialog(&light_plane_alpha, "light plane alpha")
	{
	}
};

static custom_factory<light_volume_alpha_slider, IDD_SLIDER> light_volume_alpha_factory;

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
	END_MSG_MAP()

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

static custom_factory<firing_point_offset_dialog, IDD_FIRING_POINT_OFFSET> firing_point_offset_factory;

class decal_alignment_dialog : public custom_field_dialog_handler, public CWindow, public CWinDataExchange<decal_alignment_dialog>
{
public:
	virtual void reset_address(void *address)
	{
	}

	BEGIN_MSG_MAP(decal_alignment_dialog)
		m_hWnd = hWnd;
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		COMMAND_CODE_HANDLER(CBN_SELENDOK, OnSelectionChange)
	END_MSG_MAP()

	LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		axis = GetDlgItem(IDC_DECAL_ALIGNMENT_AXIS);
		axis.ResetContent();
		axis.AddString("NONE");
		axis.AddString("x-axis positive");
		axis.AddString("x-axis negative");
		axis.AddString("y-axis positive");
		axis.AddString("y-axis negative");
		axis.AddString("z-axis positive");
		axis.AddString("z-axis negative");
		axis.SetCurSel(decal_alignment_axis);

		return 0;
	}

	LRESULT OnSelectionChange(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		decal_alignment_axis = axis.GetCurSel();

		return 0;
	}

private:
	CComboBox axis;
};

static custom_factory<decal_alignment_dialog, IDD_DECAL_ALIGNMENT> decal_alignment_factory;

/* A check box for each flag of a definition; a flag with a '!' in its name gets a button. */
class custom_flags_dialog : public custom_field_dialog_handler, public CWindow
{
public:
	custom_flags_dialog(unsigned long *flags, flags_definition *definition, custom_flags_update_proc update_proc, const char *name) :
		flags(flags),
		definition(definition),
		update_proc(update_proc),
		name(name)
	{
	}

	virtual void reset_address(void *address)
	{
	}

	BEGIN_MSG_MAP(custom_flags_dialog)
		m_hWnd = hWnd;
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		MESSAGE_HANDLER(WM_CTLCOLORSTATIC, OnColorControl)
		COMMAND_CODE_HANDLER(BN_CLICKED, OnButtonClick)
	END_MSG_MAP()

	LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		CStatic box_frame;
		CRect client;
		RECT bounds;
		HFONT font = GetFont();

		match_assert(THIS_FILE, 403, definition);

		::SetWindowText(GetDlgItem(IDC_FIELD_NAME), name);

		CWindow flag_template = GetDlgItem(IDC_FLAG);

		flag_template.GetWindowRect(&client);

		long flag_height = client.Height();

		flag_template.ShowWindow(SW_HIDE);

		CWindow list_box = GetDlgItem(IDC_FLAGS_FRAME);

		if (definition->count)
		{
			list_box.GetWindowRect(&bounds);
			list_box.GetClientRect(&client);
			GetParent().ScreenToClient((POINT *)&bounds.left);
			GetParent().ScreenToClient((POINT *)&bounds.right);

			long border_height = (bounds.bottom - bounds.top) - client.Height();

			bounds.bottom = bounds.top + definition->count * flag_height + border_height;
			box_frame.Create(m_hWnd, &bounds, NULL, WS_CHILD | WS_VISIBLE, WS_EX_CLIENTEDGE);

			GetWindowRect(&bounds);
			bounds.bottom = bounds.top + definition->count * flag_height + border_height;
			GetParent().ScreenToClient((POINT *)&bounds.left);
			GetParent().ScreenToClient((POINT *)&bounds.right);
			MoveWindow(&bounds);
		}
		else
		{
			::ShowWindow(GetDlgItem(IDC_FIELD_NAME), SW_HIDE);
		}

		list_box.ShowWindow(SW_HIDE);

		if (definition->count)
		{
			box_frame.GetClientRect(&client);
			box_frame.ClientToScreen(&client);
			ScreenToClient((POINT *)&client.left);
			ScreenToClient((POINT *)&client.right);

			bounds = client;
			bounds.left += 2;
			bounds.bottom = bounds.top + flag_height;

			for (long bit_index = 0; bit_index < definition->count; bit_index++)
			{
				bool is_button = strrchr(definition->strings[bit_index], '!') != NULL;
				CButton button;

				button.Create(m_hWnd, &bounds, field->unpack_name_field(temporary, definition->strings[bit_index], sizeof(temporary), NONE), WS_CHILD | WS_VISIBLE | BS_FLAT | (is_button ? BS_PUSHBUTTON : BS_AUTOCHECKBOX) | (bit_index == 0 ? WS_GROUP | WS_TABSTOP : 0));
				button.SetWindowLong(GWL_ID, FIRST_FLAG_BUTTON_ID + bit_index);
				button.SetFont(font);
				::OffsetRect(&bounds, 0, flag_height);
				button.Invalidate();
				button.SetWindowPos(box_frame, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE);
				button.SetCheck(TEST_FLAG(*flags, bit_index));
			}
		}

		return 0;
	}

	LRESULT OnColorControl(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		if (::GetDlgCtrlID((HWND)lParam) >= FIRST_FLAG_BUTTON_ID)
		{
			if (uMsg == WM_CTLCOLORSTATIC)
			{
				::SetBkMode((HDC)wParam, TRANSPARENT);

				return (LRESULT)::GetSysColorBrush(COLOR_WINDOW);
			}
			else if (uMsg == WM_CTLCOLORBTN)
			{
				::SetBkMode((HDC)wParam, TRANSPARENT);

				return (LRESULT)::GetStockObject(WHITE_BRUSH);
			}
		}

		bHandled = FALSE;

		return 0;
	}

	LRESULT OnButtonClick(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		bool checked = CButton(GetDlgItem(wID)).GetCheck() == BST_CHECKED;

		if (!update_proc || update_proc(*flags, wID - FIRST_FLAG_BUTTON_ID, checked, view))
		{
			for (long bit_index = 0; bit_index < definition->count; bit_index++)
			{
				SET_FLAG(*flags, bit_index, CButton(GetDlgItem(FIRST_FLAG_BUTTON_ID + bit_index)).GetCheck());
			}
		}

		return 0;
	}

	void set_editable_flags(unsigned long editable_flags)
	{
		for (long bit_index = 0; bit_index < definition->count; bit_index++)
		{
			CWindow button = GetDlgItem(FIRST_FLAG_BUTTON_ID + bit_index);
			bool editable = TEST_FLAG(editable_flags, bit_index);

			if (editable != (button.IsWindowEnabled() != FALSE))
			{
				button.Invalidate();
				button.EnableWindow(editable);
			}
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
		custom_flags_dialog(&global_light_volume_editing_flags_value, &light_volume_editing_flags_definition, on_light_editing_flags_update, "light editing flags")
	{
	}
};

static custom_factory<light_volume_editing_flags_dialog, IDD_FLAGS> light_volume_editing_flags_factory;

class camera_point_editing_flags_dialog : public custom_flags_dialog
{
public:
	camera_point_editing_flags_dialog() :
		custom_flags_dialog(&global_camera_point_editing_flags_value, &camera_point_editing_flags_definition, NULL, "camera editing flags")
	{
	}
};

static custom_factory<camera_point_editing_flags_dialog, IDD_FLAGS> camera_point_editing_flags_factory;

class scenario_environment_object_editing_flags_dialog : public custom_flags_dialog
{
public:
	scenario_environment_object_editing_flags_dialog() :
		custom_flags_dialog(&global_scenario_environment_object_editing_flags, &scenario_environment_object_editing_flags_definition, on_scenario_environment_object_flags_update, "editing flags")
	{
	}

	virtual void reset_address(void *address)
	{
		set_editable_flags(valid_enviroment_object_flags(view));
	}
};

static custom_factory<scenario_environment_object_editing_flags_dialog, IDD_FLAGS> scenario_environment_object_editing_flags_factory;

/* ---------- globals */

real firing_point_height;
real firing_point_variance;
long decal_alignment_axis;

/* ---------- code */

void initialize_custom_field_dialog_maps(std::map<const void *, field_info_dialog_factory *> *factory_map)
{
	match_assert(THIS_FILE, 782, factory_map);
	match_assert(THIS_FILE, 783, !factory_map->size());

	(*factory_map)[(const void *)'cfpf'] = &firing_point_offset_factory;
	(*factory_map)[(const void *)'blah'] = &decal_alignment_factory;
	(*factory_map)[(const void *)'hsbl'] = &hs_string_bool_factory;
	(*factory_map)[(const void *)'lflg'] = &light_volume_editing_flags_factory;
	(*factory_map)[(const void *)'allg'] = &light_volume_alpha_factory;
	(*factory_map)[(const void *)'cmed'] = &camera_point_editing_flags_factory;
	(*factory_map)[(const void *)'envf'] = &scenario_environment_object_editing_flags_factory;
	(*factory_map)[(const void *)'name'] = object_name_handler_factory;
}
