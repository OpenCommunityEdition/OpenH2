/* ---------- headers */

#include "stdafx.h"
#include "guerilla/function_dialog.h"

#include <algorithm>

#include "guerilla/function_dc.h"
#include "guerilla/tag_field_control_helpers.h"
#include "guerilla/tolerant_data_exchange.h"
#include "math/periodic_functions.h"
#include "math/real_math.h"

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE ".\\function_dialog.cpp"

enum
{
	k_graph_width = 400,
	k_graph_height = 180,
	k_graph_border = 7,
	k_graph_visible_border = 3,

	k_spinner_width = 20,
	k_graph_grid_count = 10,
	k_graph_segment_count = 200,

	k_gradient_width = 100,
	k_gradient_height = 20,
	k_gradient_vertex_count = (k_gradient_width + 1) * (k_gradient_height + 1),
	k_gradient_triangle_count = 2 * k_gradient_width * k_gradient_height
};

/* the controls of the parameters, in the order of e_function_parameter */
static const int g_parameter_control_ids[k_function_parameter_count] =
{
	IDC_FUNCTION_INPUT,
	IDC_FUNCTION_RANGE_INPUT,
	IDC_FUNCTION_OUTPUT_MODIFIER,
	IDC_FUNCTION_OUTPUT_MODIFIER_INPUT
};

enum
{
	_value_box_list = 0,
	_value_box_editable,
	k_value_box_type_count
};

static const long g_value_box_types[c_wrapped_function_value_definition::k_number_of_types] =
{
	_value_box_list,
	_value_box_list,
	_value_box_list,
	_value_box_editable
};

static const DWORD g_value_box_styles[k_value_box_type_count] =
{
	CBS_DROPDOWNLIST,
	CBS_DROPDOWN
};

/* ---------- globals */

extern enum_definition global_periodic_functions_enum;
extern enum_definition global_transition_functions_enum;

/* ---------- code */

inline long control_id_to_parameter_type(int control_id)
{
	long parameter = std::find(g_parameter_control_ids, g_parameter_control_ids + k_function_parameter_count, control_id) - g_parameter_control_ids;

	return IN_RANGE(parameter, 0, k_function_parameter_count - 1) ? parameter : NONE;
}

inline COLORREF pixel32_to_colorref(pixel32 color)
{
	return RGB((color >> 16) & 0xff, (color >> 8) & 0xff, color & 0xff);
}

inline pixel32 colorref_to_pixel32(COLORREF color)
{
	return (((GetRValue(color) << 8) | GetGValue(color)) << 8) | GetBValue(color);
}

#define SET_GRADIENT_VERTEX_COLOR(vertex, color) \
	(vertex).Red = (((color) >> 16) & 0xff) << 8; \
	(vertex).Green = (((color) >> 8) & 0xff) << 8; \
	(vertex).Blue = ((color) & 0xff) << 8; \
	(vertex).Alpha = 0xff00

c_function_dialog::c_function_dialog(c_function_dialog_parent* parent) :
	m_parent(parent),
	m_editor_definition(NULL),
	m_default_task(new c_default_function_task),
	m_graph_dc(NULL),
	m_gradient_dc(NULL),
	m_graph_visible(true),
	m_function(NULL),
	m_controls_invalid(true),
	m_point_selected(false),
	m_point_hilighted(false)
{
	m_current_task = m_default_task;
	csmemset(&m_selected_point, NONE, sizeof(m_selected_point));
	csmemset(&m_hilighted_point, NONE, sizeof(m_hilighted_point));
}

c_function_dialog::~c_function_dialog()
{
	delete m_graph_dc;
	m_graph_dc = NULL;
	delete m_gradient_dc;
	m_gradient_dc = NULL;
}

void c_function_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	CDialog::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDC_FUNCTION_OUTPUT_TEXT, m_output_text);
	DDX_Control(data_exchange, IDC_FUNCTION_MASTER_TYPE, m_master_type);
	DDX_Control(data_exchange, IDC_FUNCTION_CONTROL_POINT_X, m_control_point_x);
	DDX_Control(data_exchange, IDC_FUNCTION_CONTROL_POINT_Y, m_control_point_y);
	DDX_Control(data_exchange, IDC_FUNCTION_CLAMP_MIN, m_clamp_min);
	DDX_Control(data_exchange, IDC_FUNCTION_CLAMP_MAX, m_clamp_max);
	DDX_Control(data_exchange, IDC_FUNCTION_CONSTANT_MIN, m_constant_min);
	DDX_Control(data_exchange, IDC_FUNCTION_CONSTANT_MAX, m_constant_max);
	DDX_Control(data_exchange, IDC_FUNCTION_INDEX1, m_function_index[0]);
	DDX_Control(data_exchange, IDC_FUNCTION_FREQUENCY1, m_frequency[0]);
	DDX_Control(data_exchange, IDC_FUNCTION_PHASE1, m_phase[0]);
	DDX_Control(data_exchange, IDC_FUNCTION_MIN1, m_amplitude_min[0]);
	DDX_Control(data_exchange, IDC_FUNCTION_MAX1, m_amplitude_max[0]);
	DDX_Control(data_exchange, IDC_FUNCTION_INDEX2, m_function_index[1]);
	DDX_Control(data_exchange, IDC_FUNCTION_FREQUENCY2, m_frequency[1]);
	DDX_Control(data_exchange, IDC_FUNCTION_PHASE2, m_phase[1]);
	DDX_Control(data_exchange, IDC_FUNCTION_MIN2, m_amplitude_min[1]);
	DDX_Control(data_exchange, IDC_FUNCTION_MAX2, m_amplitude_max[1]);
	DDX_Control(data_exchange, IDC_FUNCTION_COLOR_COUNT, m_color_count);
	DDX_Control(data_exchange, IDC_FUNCTION_INPUT, m_input);
	DDX_Control(data_exchange, IDC_FUNCTION_RANGE_INPUT, m_range_input);
	DDX_Control(data_exchange, IDC_FUNCTION_OUTPUT_MODIFIER, m_output_modifier);
	DDX_Control(data_exchange, IDC_FUNCTION_OUTPUT_MODIFIER_INPUT, m_output_modifier_input);
	DDX_Control(data_exchange, IDC_FUNCTION_EXPONENT1, m_exponent[0]);
	DDX_Control(data_exchange, IDC_FUNCTION_EXPONENT2, m_exponent[1]);

	if (m_function)
	{
		BOOL modified = data_exchange->m_bSaveAndValidate;

		if (m_point_selected
			&& m_selected_point.graph_index < m_function->get_graph_count()
			&& m_selected_point.point_index < m_function->get_control_point_count(m_selected_point.graph_index))
		{
			real_point2d control_point_copy = *m_function->get_control_point(m_selected_point.graph_index, m_selected_point.point_index);

			TolerantDDX_Text(data_exchange, IDC_FUNCTION_CONTROL_POINT_X, control_point_copy.x);
			TolerantDDX_Text(data_exchange, IDC_FUNCTION_CONTROL_POINT_Y, control_point_copy.y);
			modified = TRUE;
			TolerantDDX_Text(data_exchange, IDC_FUNCTION_CONTROL_POINT_X, control_point_copy.x);
			TolerantDDX_Text(data_exchange, IDC_FUNCTION_CONTROL_POINT_Y, control_point_copy.y);
			m_function->set_control_point_x(m_selected_point.graph_index, m_selected_point.point_index, control_point_copy.x);
			m_function->set_control_point_y(m_selected_point.graph_index, m_selected_point.point_index, control_point_copy.y);
		}

		if (m_function->get_color_graph_type() == c_function_definition::_function_color_graph_type_scalar)
		{
			bool constant = m_function->get_function_type() == c_function_definition::_function_type_constant;
			int min_control_id = constant ? IDC_FUNCTION_CONSTANT_MIN : IDC_FUNCTION_CLAMP_MIN;
			int max_control_id = constant ? IDC_FUNCTION_CONSTANT_MAX : IDC_FUNCTION_CLAMP_MAX;
			real clamp_min = m_function->get_clamp_range_min();
			real clamp_max = m_function->get_clamp_range_max();

			TolerantDDX_Text(data_exchange, min_control_id, clamp_min);
			TolerantDDX_Text(data_exchange, max_control_id, clamp_max);
			if (data_exchange->m_bSaveAndValidate)
			{
				m_function->set_clamp_range_min(clamp_min);
				m_function->set_clamp_range_max(clamp_max);
			}
		}

		{
			int is_ranged = m_function->get_ranged();

			DDX_Check(data_exchange, IDC_FUNCTION_RANGED, is_ranged);
			if (data_exchange->m_bSaveAndValidate)
			{
				m_function->set_ranged(is_ranged != 0);
			}
		}

		long function_type = m_function->get_function_type();

		switch (function_type)
		{
		case c_function_definition::_function_type_transition:
		case c_function_definition::_function_type_periodic:
		{
			long graph_count = m_function->get_graph_count();

			for (long graph_index = 0; graph_index < graph_count; graph_index++)
			{
				int new_type = m_function->get_function_index(graph_index);

				DDX_CBIndex(data_exchange, graph_index ? IDC_FUNCTION_INDEX2 : IDC_FUNCTION_INDEX1, new_type);
				new_type = PIN(new_type, 0, m_function->get_function_index_max());
				if (data_exchange->m_bSaveAndValidate)
				{
					m_function->set_function_index(graph_index, new_type);
				}

				if (function_type == c_function_definition::_function_type_periodic)
				{
					real frequency = m_function->get_frequency(graph_index);

					TolerantDDX_Text(data_exchange, graph_index ? IDC_FUNCTION_FREQUENCY2 : IDC_FUNCTION_FREQUENCY1, frequency);
					if (data_exchange->m_bSaveAndValidate)
					{
						m_function->set_frequency(graph_index, frequency);
					}

					real phase = m_function->get_phase(graph_index);

					TolerantDDX_Text(data_exchange, graph_index ? IDC_FUNCTION_PHASE2 : IDC_FUNCTION_PHASE1, phase);
					if (data_exchange->m_bSaveAndValidate)
					{
						m_function->set_phase(graph_index, phase);
					}
				}

				real min_amplitude = m_function->get_amplitude_range_min(graph_index);

				TolerantDDX_Text(data_exchange, graph_index ? IDC_FUNCTION_MIN2 : IDC_FUNCTION_MIN1, min_amplitude);
				if (data_exchange->m_bSaveAndValidate)
				{
					m_function->set_amplitude_range_min(graph_index, min_amplitude);
				}

				real max_amplitude = m_function->get_amplitude_range_max(graph_index);

				TolerantDDX_Text(data_exchange, graph_index ? IDC_FUNCTION_MAX2 : IDC_FUNCTION_MAX1, max_amplitude);
				if (data_exchange->m_bSaveAndValidate)
				{
					m_function->set_amplitude_range_max(graph_index, max_amplitude);
				}
			}
		}
			break;
		case c_function_definition::_function_type_exponent:
		{
			long graph_count = m_function->get_graph_count();

			for (long graph_index = 0; graph_index < graph_count; graph_index++)
			{
				real min_amplitude = m_function->get_amplitude_range_min(graph_index);

				TolerantDDX_Text(data_exchange, graph_index ? IDC_FUNCTION_MIN2 : IDC_FUNCTION_MIN1, min_amplitude);
				if (data_exchange->m_bSaveAndValidate)
				{
					m_function->set_amplitude_range_min(graph_index, min_amplitude);
				}

				real max_amplitude = m_function->get_amplitude_range_max(graph_index);

				TolerantDDX_Text(data_exchange, graph_index ? IDC_FUNCTION_MAX2 : IDC_FUNCTION_MAX1, max_amplitude);
				if (data_exchange->m_bSaveAndValidate)
				{
					m_function->set_amplitude_range_max(graph_index, max_amplitude);
				}

				real exponent = m_function->get_exponent(graph_index);

				TolerantDDX_Text(data_exchange, graph_index ? IDC_FUNCTION_EXPONENT2 : IDC_FUNCTION_EXPONENT1, exponent);
				if (data_exchange->m_bSaveAndValidate)
				{
					m_function->set_exponent(graph_index, exponent);
				}
			}
		}
			break;
		}

		if (data_exchange->m_bSaveAndValidate)
		{
			long new_function_type = tag_field_combo_get_enum_value(&m_master_type);

			new_function_type = PIN(new_function_type, 0, c_function_definition::k_function_type_count - 1);
			if (new_function_type != m_function->get_function_type())
			{
				m_function->set_function_type(new_function_type);
				m_function->calc_default_values();
			}
		}
		else
		{
			tag_field_combo_set_enum_value(&m_master_type, function_type);
		}

		long color_graph_type = m_function->get_color_graph_type();

		if (data_exchange->m_bSaveAndValidate)
		{
			long new_color_graph_type = tag_field_combo_get_enum_value(&m_color_count);

			new_color_graph_type = PIN(new_color_graph_type, 0, c_function_definition::k_function_color_graph_type_count - 1);
			if (new_color_graph_type != m_function->get_color_graph_type())
			{
				m_function->set_color_graph_type(new_color_graph_type);
			}
		}
		else
		{
			tag_field_combo_set_enum_value(&m_color_count, color_graph_type);
		}

		if (m_editor_definition)
		{
			for (long parameter = 0; parameter < k_function_parameter_count; parameter++)
			{
				if (m_valid_parameters & FLAG(parameter))
				{
					int control_id = g_parameter_control_ids[parameter];
					CComboBox* value_box = static_cast<CComboBox*>(GetDlgItem(control_id));
					long value_index = value_box->GetCurSel();
					CString text;

					if (value_index != CB_ERR)
					{
						m_parameter_definitions[parameter].format_element(m_tag_index, value_index, text.GetBuffer(256), 256);
						text.ReleaseBuffer();
					}
					else
					{
						value_box->GetWindowText(text);
					}

					if (data_exchange->m_bSaveAndValidate)
					{
						m_editor_definition->set_function_parameter_value_index(m_function, static_cast<e_function_parameter>(parameter), text, value_index);
					}
				}
			}
		}

		if (modified)
		{
			m_function->postprocess();
			update_function_graph();
		}

		reset_value_spinners();
	}
}

/* ---------- message map */

BEGIN_MESSAGE_MAP(c_function_dialog, CDialog)
	ON_WM_PAINT()
	ON_WM_DRAWITEM()
	ON_WM_MEASUREITEM()
	ON_WM_LBUTTONDOWN()
	ON_WM_LBUTTONDBLCLK()
	ON_WM_LBUTTONUP()
	ON_WM_RBUTTONDOWN()
	ON_WM_RBUTTONDBLCLK()
	ON_WM_RBUTTONUP()
	ON_WM_MOUSEMOVE()
	ON_CBN_DROPDOWN(IDC_FUNCTION_INPUT, reset_input_value_controls)
	ON_CBN_DROPDOWN(IDC_FUNCTION_RANGE_INPUT, reset_input_value_controls)
	ON_CBN_DROPDOWN(IDC_FUNCTION_OUTPUT_MODIFIER, reset_input_value_controls)
	ON_CBN_DROPDOWN(IDC_FUNCTION_OUTPUT_MODIFIER_INPUT, reset_input_value_controls)
	ON_CBN_SELENDOK(IDC_FUNCTION_INPUT, SetModifiedFlag)
	ON_CBN_SELENDOK(IDC_FUNCTION_RANGE_INPUT, SetModifiedFlag)
	ON_CBN_SELENDOK(IDC_FUNCTION_OUTPUT_MODIFIER, SetModifiedFlag)
	ON_CBN_SELENDOK(IDC_FUNCTION_OUTPUT_MODIFIER_INPUT, SetModifiedFlag)
	ON_CBN_SELENDOK(IDC_FUNCTION_MASTER_TYPE, OnChangeMasterType)
	ON_CBN_SELENDOK(IDC_FUNCTION_COLOR_COUNT, OnChangeColorCount)
	ON_CBN_SELENDOK(IDC_FUNCTION_INDEX1, SetModifiedFlag)
	ON_CBN_SELENDOK(IDC_FUNCTION_INDEX2, SetModifiedFlag)
	ON_EN_CHANGE(IDC_FUNCTION_CONTROL_POINT_X, SetModifiedFlag)
	ON_EN_CHANGE(IDC_FUNCTION_CONTROL_POINT_Y, SetModifiedFlag)
	ON_EN_CHANGE(IDC_FUNCTION_CLAMP_MIN, SetModifiedFlag)
	ON_EN_CHANGE(IDC_FUNCTION_CLAMP_MAX, SetModifiedFlag)
	ON_EN_CHANGE(IDC_FUNCTION_MIN1, SetModifiedFlag)
	ON_EN_CHANGE(IDC_FUNCTION_MIN2, SetModifiedFlag)
	ON_EN_CHANGE(IDC_FUNCTION_MAX1, SetModifiedFlag)
	ON_EN_CHANGE(IDC_FUNCTION_MAX2, SetModifiedFlag)
	ON_EN_CHANGE(IDC_FUNCTION_FREQUENCY1, SetModifiedFlag)
	ON_EN_CHANGE(IDC_FUNCTION_FREQUENCY2, SetModifiedFlag)
	ON_EN_CHANGE(IDC_FUNCTION_PHASE1, SetModifiedFlag)
	ON_EN_CHANGE(IDC_FUNCTION_PHASE2, SetModifiedFlag)
	ON_EN_CHANGE(IDC_FUNCTION_CONSTANT_MIN, SetModifiedFlag)
	ON_EN_CHANGE(IDC_FUNCTION_CONSTANT_MAX, SetModifiedFlag)
	ON_EN_CHANGE(IDC_FUNCTION_EXPONENT1, SetModifiedFlag)
	ON_EN_CHANGE(IDC_FUNCTION_EXPONENT2, SetModifiedFlag)
	ON_BN_CLICKED(IDC_FUNCTION_GRAPH_TOGGLE, OnGraphToggleClicked)
	ON_BN_CLICKED(IDC_FUNCTION_RANGED, OnChangeMasterType)
	ON_CONTROL_RANGE(CBN_EDITCHANGE, IDC_FUNCTION_INPUT, IDC_FUNCTION_INPUT, OnEditParameter)
	ON_CONTROL_RANGE(CBN_EDITCHANGE, IDC_FUNCTION_RANGE_INPUT, IDC_FUNCTION_RANGE_INPUT, OnEditParameter)
	ON_CONTROL_RANGE(CBN_EDITCHANGE, IDC_FUNCTION_OUTPUT_MODIFIER, IDC_FUNCTION_OUTPUT_MODIFIER, OnEditParameter)
	ON_CONTROL_RANGE(CBN_EDITCHANGE, IDC_FUNCTION_OUTPUT_MODIFIER_INPUT, IDC_FUNCTION_OUTPUT_MODIFIER_INPUT, OnEditParameter)
	ON_CONTROL_RANGE(BN_CLICKED, k_first_color_button_id, k_last_color_button_id, OnColorClicked)
	ON_NOTIFY_RANGE(UDN_DELTAPOS, 0, 0xffff, OnSpinnerChange)
END_MESSAGE_MAP()

/* ---------- message handlers */

void c_function_dialog::OnSpinnerChange(UINT control_id, NMHDR* header, LRESULT* result)
{
	if (IN_RANGE(control_id, k_first_spinner_id, k_last_spinner_id))
	{
		CSpinButtonCtrl* spinner = static_cast<CSpinButtonCtrl*>(GetDlgItem(control_id));
		CString new_value;
		int position = reinterpret_cast<NMUPDOWN*>(header)->iPos;

		new_value.Format("%.2f", position * 0.01f);
		spinner->GetBuddy()->SetWindowText(new_value);
	}

	*result = 0;
}

void c_function_dialog::SetModifiedFlag()
{
	UpdateData(TRUE);
	m_parent->set_modified(true);
	reset_input_value_controls();
}

void c_function_dialog::OnChangeMasterType()
{
	SetModifiedFlag();
	reset_function_context_controls();
	UpdateData(FALSE);
}

void c_function_dialog::OnChangeColorCount()
{
	SetModifiedFlag();
	reset_color_buttons();
	UpdateData(FALSE);
}

void c_function_dialog::OnGraphToggleClicked()
{
	m_graph_visible = !m_graph_visible;
	GetDlgItem(IDC_FUNCTION_GRAPH_TOGGLE)->SetWindowText(m_graph_visible ? "-" : "+");
	update_window_size();
}

void c_function_dialog::OnEditParameter(UINT control_id)
{
	long parameter = control_id_to_parameter_type(control_id);

	if (parameter != NONE)
	{
		CComboBox* value_box = static_cast<CComboBox*>(GetDlgItem(control_id));
		CString new_text;

		value_box->GetWindowText(new_text);

		DWORD selection = value_box->GetEditSel();

		m_editor_definition->set_function_parameter_value_index(m_function, static_cast<e_function_parameter>(parameter), new_text, value_box->GetCurSel());

		if (value_box->GetCurSel() != CB_ERR)
		{
			value_box->SetCurSel(CB_ERR);
		}

		SetModifiedFlag();
		value_box->SetEditSel(LOWORD(selection), HIWORD(selection));
	}
}

void c_function_dialog::OnColorClicked(UINT control_id)
{
	if (IN_RANGE(control_id, k_first_color_button_id, k_last_color_button_id))
	{
		long color_index = control_id - k_first_color_button_id;
		pixel32 color = m_function->get_color(color_index);
		CColorDialog picker;

		picker.m_cc.Flags |= CC_RGBINIT | CC_FULLOPEN;
		picker.m_cc.rgbResult = pixel32_to_colorref(color);
		if (picker.DoModal() == IDOK)
		{
			pixel32 new_color = colorref_to_pixel32(picker.GetColor());

			m_function->set_color(color_index, new_color);
			m_color_buttons[color_index].Invalidate();
			update_function_graph();
			SetModifiedFlag();
		}
	}
}

/* ---------- code */

bool c_function_dialog::create(long tag_index, c_function_editor_definition* editor_definition, const char* name, CWnd* parent)
{
	m_tag_index = tag_index;
	m_editor_definition = editor_definition;
	if (m_editor_definition)
	{
		m_editor_definition->initialize();
	}

	return CDialog::Create(IDD, parent) != 0;
}

void c_function_dialog::set_function(c_function_definition* function, bool enable)
{
	m_function = function;
	m_controls_invalid = true;
	Invalidate(FALSE);
	EnableWindow(enable);
}

void c_function_dialog::reset_function_type_controls()
{
	unsigned long color_flags;

	if (!m_editor_definition || !m_function || !m_editor_definition->get_valid_color_types(m_tag_index, m_function, &color_flags))
	{
		color_flags = MASK(c_function_definition::k_function_color_graph_type_count + 1);
	}

	tag_field_fill_combo_box(&m_master_type, &function_type_enum_definition);
	tag_field_fill_combo_box_filtered(&m_color_count, &color_graph_type_enum_definition, &color_flags);
}

void c_function_dialog::reset_input_value_controls()
{
	static const c_dialog_control_list* parameter_id_lists[k_function_parameter_count] =
	{
		&k_input_value_id_list,
		&k_input_value_range_id_list,
		&k_output_op_id_list,
		&k_output_modifier_id_list
	};

	if (m_editor_definition && m_function)
	{
		if (!m_editor_definition->get_valid_parameters(m_function, &m_valid_parameters))
		{
			m_valid_parameters = 0;
		}
	}

	if (m_editor_definition)
	{
		for (long parameter = 0; parameter < k_function_parameter_count; parameter++)
		{
			if (m_valid_parameters & FLAG(parameter))
			{
				c_wrapped_function_value_definition* definition = &m_parameter_definitions[parameter];

				if (m_function && m_editor_definition->get_parameter_definition(m_tag_index, m_function, static_cast<e_function_parameter>(parameter), reinterpret_cast<s_function_value_definition*>(definition)))
				{
					int control_id = g_parameter_control_ids[parameter];
					CComboBox* value_box = static_cast<CComboBox*>(GetDlgItem(control_id));
					long value_box_type = g_value_box_types[definition->m_type];

					if ((value_box->GetStyle() & CBS_DROPDOWNLIST) != g_value_box_styles[value_box_type])
					{
						DWORD style = (value_box->GetStyle() & ~CBS_DROPDOWNLIST) | g_value_box_styles[value_box_type];
						CRect rect;

						value_box->GetDroppedControlRect(&rect);
						ScreenToClient(&rect);

						CFont* font = value_box->GetFont();

						value_box->DestroyWindow();
						value_box->Create(style, rect, this, control_id);
						value_box->SetFont(font);
					}

					match_assert(THIS_FILE, 608, value_box);

					long count = definition->count();

					if (value_box->GetCount() == 0)
					{
						value_box->InitStorage(count, 0);
					}

					for (long delete_index = value_box->GetCount(); delete_index >= count; delete_index--)
					{
						value_box->DeleteString(delete_index);
					}

					for (long add_index = value_box->GetCount(); add_index < count; add_index++)
					{
						value_box->AddString(NULL);
					}

					{
						char value_text[256];
						long value_box_index;

						if (m_editor_definition->get_function_parameter_value_index(m_tag_index, m_function, static_cast<e_function_parameter>(parameter), value_text, sizeof(value_text), &value_box_index))
						{
							if (m_controls_invalid || value_box_index != value_box->GetCurSel())
							{
								if (value_box_index == NONE)
								{
									value_box->SelectString(value_box_index, value_text);
									value_box->SetWindowText(value_text);
								}
								else
								{
									value_box->SetCurSel(value_box_index);
								}
							}
						}
						else
						{
							value_box->SetCurSel(NONE);
						}
					}

					parameter_id_lists[parameter]->show(this);
					parameter_id_lists[parameter]->enable(this);
				}
				else
				{
					m_valid_parameters &= ~FLAG(parameter);
					parameter_id_lists[parameter]->disable(this);
				}
			}
			else
			{
				parameter_id_lists[parameter]->hide(this);
			}
		}

		if (m_valid_parameters & FLAG(_function_parameter_range))
		{
			CWnd* range_box = GetDlgItem(IDC_FUNCTION_RANGE_INPUT);

			range_box->EnableWindow(m_function->get_ranged());
		}
	}
	else
	{
		for (long parameter = 0; parameter < k_function_parameter_count; parameter++)
		{
			parameter_id_lists[parameter]->hide(this);
		}
	}
}

void c_function_dialog::reset_function_context_controls()
{
	if (m_function)
	{
		long function_type = m_function->get_function_type();
		bool ranged = m_function->get_ranged();

		switch (function_type)
		{
		case c_function_definition::_function_type_transition:
			k_function_id_list1.show(this);
			if (ranged)
			{
				k_function_id_list2.show(this);
			}
			else
			{
				k_function_id_list2.hide(this);
			}
			k_periodic_id_list1.hide(this);
			k_periodic_id_list2.hide(this);
			k_exponent_id_list1.hide(this);
			k_exponent_id_list2.hide(this);
			tag_field_fill_combo_box(&m_function_index[0], &global_transition_functions_enum);
			tag_field_fill_combo_box(&m_function_index[1], &global_transition_functions_enum);
			break;
		case c_function_definition::_function_type_periodic:
			k_function_id_list1.show(this);
			if (ranged)
			{
				k_function_id_list2.show(this);
			}
			else
			{
				k_function_id_list2.hide(this);
			}
			k_periodic_id_list1.show(this);
			if (ranged)
			{
				k_periodic_id_list2.show(this);
			}
			else
			{
				k_periodic_id_list2.hide(this);
			}
			k_exponent_id_list1.hide(this);
			k_exponent_id_list2.hide(this);
			tag_field_fill_combo_box(&m_function_index[0], &global_periodic_functions_enum);
			tag_field_fill_combo_box(&m_function_index[1], &global_periodic_functions_enum);
			break;
		case c_function_definition::_function_type_exponent:
			k_function_id_list1.show(this);
			if (ranged)
			{
				k_function_id_list2.show(this);
			}
			else
			{
				k_function_id_list2.hide(this);
			}
			k_periodic_id_list1.hide(this);
			k_periodic_id_list2.hide(this);
			k_function_index_id_list.hide(this);
			k_exponent_id_list1.show(this);
			if (ranged)
			{
				k_exponent_id_list2.show(this);
			}
			else
			{
				k_exponent_id_list2.hide(this);
			}
			break;
		default:
			k_function_id_list1.hide(this);
			k_function_id_list2.hide(this);
			k_periodic_id_list1.hide(this);
			k_periodic_id_list2.hide(this);
			k_exponent_id_list1.hide(this);
			k_exponent_id_list2.hide(this);
			break;
		}

		switch (function_type)
		{
		case c_function_definition::_function_type_constant:
			k_constant_id_list.show(this);
			k_control_point_id_list.hide(this);
			k_clamp_id_list.hide(this);
			break;
		case c_function_definition::_function_type_identity:
		case c_function_definition::_function_type_transition:
		case c_function_definition::_function_type_periodic:
		case c_function_definition::_function_type_exponent:
			k_constant_id_list.hide(this);
			k_control_point_id_list.hide(this);
			k_clamp_id_list.show(this);
			break;
		default:
			k_constant_id_list.hide(this);
			k_control_point_id_list.show(this);
			k_clamp_id_list.show(this);
			break;
		}

		reset_value_spinners();
		reset_layout_rects();
		update_window_size();
	}
}

void c_function_dialog::update_window_size()
{
	m_old_size = m_size;

	if (m_graph_visible)
	{
		if (m_function && m_function->get_function_type() == c_function_definition::_function_type_constant)
		{
			m_size = m_constant_size;
		}
		else
		{
			m_size = m_expanded_size;
		}
	}
	else
	{
		m_size = m_collapsed_size;
	}

	SetWindowPos(NULL, 0, 0, m_size.cx, m_size.cy, SWP_NOMOVE | SWP_NOZORDER | SWP_NOOWNERZORDER);

	if (m_parent)
	{
		m_parent->on_child_size_change(this, m_old_size, m_size);
	}
}

void c_function_dialog::reset_layout_rects()
{
	if (m_function)
	{
		long function_type = m_function->get_function_type();

		switch (function_type)
		{
		case c_function_definition::_function_type_transition:
		case c_function_definition::_function_type_periodic:
		case c_function_definition::_function_type_exponent:
			m_graph_frame_rect = m_small_graph_frame_rect;
			m_graph_rect = m_small_graph_rect;
			break;
		default:
			m_graph_frame_rect = m_large_graph_frame_rect;
			m_graph_rect = m_large_graph_rect;
			break;
		}

		m_colors_rect.top = m_graph_frame_rect.top;
		update_function_graph();
		Invalidate(FALSE);
		reset_color_buttons();
	}
}

void c_function_dialog::reset_color_buttons()
{
	if (m_function)
	{
		bool scalar = m_function->get_color_graph_type() == c_function_definition::_function_color_graph_type_scalar;

		if (m_function->get_function_type() == c_function_definition::_function_type_constant && m_function->get_color_count() <= 2)
		{
			long color_count = MIN(m_function->get_color_count(), 2);
			CRect rects[2];

			m_constant_min.GetWindowRect(&rects[0]);
			m_constant_max.GetWindowRect(&rects[1]);
			ScreenToClient(&rects[0]);
			ScreenToClient(&rects[1]);

			for (long color_index = 0; color_index < color_count; color_index++)
			{
				m_color_buttons[color_index].SetWindowPos(NULL, rects[color_index].left, rects[color_index].top, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_SHOWWINDOW | SWP_NOOWNERZORDER);
				m_color_buttons[color_index].Invalidate(FALSE);
			}

			for (unsigned long hidden_index = color_count; hidden_index < NUMBEROF(m_color_buttons); hidden_index++)
			{
				m_color_buttons[hidden_index].ShowWindow(SW_HIDE);
			}

			if (scalar)
			{
				k_constant_id_list.show(this);
			}
			else
			{
				k_constant_id_list.hide(this);
			}
		}
		else
		{
			long color_count = m_function->get_color_count();
			long offset = m_graph_frame_rect.Height() - m_colors_rect.Width();

			for (long color_index = 0; color_index < color_count; color_index++)
			{
				m_color_buttons[color_index].SetWindowPos(NULL, m_colors_rect.left, m_colors_rect.top + offset - color_index * offset / MAX(color_count - 1, 1), 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_SHOWWINDOW | SWP_NOOWNERZORDER);
				m_color_buttons[color_index].Invalidate(FALSE);
			}

			CRect old_min_rect;
			CRect old_max_rect;

			m_clamp_min.GetWindowRect(&old_min_rect);
			ScreenToClient(&old_min_rect);
			m_clamp_max.GetWindowRect(&old_max_rect);
			ScreenToClient(&old_max_rect);
			m_clamp_min.SetWindowPos(NULL, m_colors_rect.left, m_colors_rect.top + m_graph_frame_rect.Height() - old_min_rect.Height(), 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER);
			m_clamp_max.SetWindowPos(NULL, m_colors_rect.left, m_colors_rect.top, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER);

			CRect new_min_rect;
			CRect new_max_rect;
			CRect min_spinner_rect;
			CRect max_spinner_rect;

			m_clamp_min.GetWindowRect(&new_min_rect);
			ScreenToClient(&new_min_rect);
			m_clamp_max.GetWindowRect(&new_max_rect);
			ScreenToClient(&new_max_rect);
			m_value_spinners[2].GetWindowRect(&min_spinner_rect);
			ScreenToClient(&min_spinner_rect);
			m_value_spinners[3].GetWindowRect(&max_spinner_rect);
			ScreenToClient(&max_spinner_rect);
			m_value_spinners[2].SetWindowPos(NULL, min_spinner_rect.left, min_spinner_rect.top + new_min_rect.top - old_min_rect.top, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER);
			m_value_spinners[3].SetWindowPos(NULL, max_spinner_rect.left, max_spinner_rect.top + new_max_rect.top - old_max_rect.top, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER);

			for (unsigned long hidden_index = color_count; hidden_index < NUMBEROF(m_color_buttons); hidden_index++)
			{
				m_color_buttons[hidden_index].ShowWindow(SW_HIDE);
			}

			k_constant_id_list.hide(this);

			if (scalar)
			{
				k_clamp_id_list.show(this);
			}
			else
			{
				k_clamp_id_list.hide(this);
			}
		}
	}
}

void c_function_dialog::reset_value_spinners()
{
	for (unsigned long spinner_index = 0; spinner_index < NUMBEROF(m_value_spinners); spinner_index++)
	{
		CWnd* buddy = m_value_spinners[spinner_index].GetBuddy();

		if (buddy)
		{
			bool visible = TEST_FLAG(buddy->GetStyle(), 28);

			m_value_spinners[spinner_index].ShowWindow(visible ? SW_SHOW : SW_HIDE);

			CString value_string;
			char* end;

			buddy->GetWindowText(value_string);
			m_value_spinners[spinner_index].SetPos32(real_to_long_round(strtod(value_string, &end) * 100.0));
			__asm fwait
		}
	}
}

BOOL c_function_dialog::OnInitDialog()
{
	CDialog::OnInitDialog();

	CWnd* small_graph = GetDlgItem(IDC_FUNCTION_SMALL_GRAPH);
	CWnd* large_graph = GetDlgItem(IDC_FUNCTION_LARGE_GRAPH);
	CWnd* gradient = GetDlgItem(IDC_FUNCTION_GRADIENT);
	CWnd* colors = GetDlgItem(IDC_FUNCTION_COLORS);
	CWnd* graph_toggle = GetDlgItem(IDC_FUNCTION_GRAPH_TOGGLE);
	CWnd* constant_min = GetDlgItem(IDC_FUNCTION_CONSTANT_MIN);

	small_graph->GetWindowRect(&m_small_graph_frame_rect);
	ScreenToClient(&m_small_graph_frame_rect);
	small_graph->DestroyWindow();
	large_graph->GetWindowRect(&m_large_graph_frame_rect);
	ScreenToClient(&m_large_graph_frame_rect);
	large_graph->DestroyWindow();
	gradient->GetWindowRect(&m_gradient_rect);
	ScreenToClient(&m_gradient_rect);
	gradient->DestroyWindow();
	m_large_graph_frame_rect.left = m_gradient_rect.left;
	m_large_graph_frame_rect.right = m_gradient_rect.right;
	m_small_graph_frame_rect.left = m_gradient_rect.left;
	m_small_graph_frame_rect.right = m_gradient_rect.right;
	colors->GetWindowRect(&m_colors_rect);
	ScreenToClient(&m_colors_rect);
	colors->DestroyWindow();

	m_small_graph_rect = calc_graph_rect(m_small_graph_frame_rect);
	m_large_graph_rect = calc_graph_rect(m_large_graph_frame_rect);
	m_gradient_rect.left = m_large_graph_rect.left;
	m_gradient_rect.right = m_large_graph_rect.right;

	{
		CClientDC dc(this);

		m_graph_dc = new c_function_dc(&dc, m_large_graph_rect.Size(), CSize(k_graph_border, k_graph_border));
		m_gradient_dc = new c_function_dc(&dc, m_gradient_rect.Size(), CSize(0, 0));
	}

	{
		CRect rect;

		GetWindowRect(&rect);
		m_expanded_size = rect.Size();
		graph_toggle->GetWindowRect(&rect);
		ScreenToClient(&rect);
		m_collapsed_size.cx = m_expanded_size.cx;
		m_collapsed_size.cy = rect.bottom + 2;
		constant_min->GetWindowRect(&rect);
		ScreenToClient(&rect);
		m_constant_size.cx = m_expanded_size.cx;
		m_constant_size.cy = rect.bottom + 2;
		m_old_size = m_expanded_size;
		m_size = m_expanded_size;
	}

	UpdateData(FALSE);
	reset_function_type_controls();

	struct
	{
		CWnd* buddy;
		bool normalized;
	} buddy_window_configs[k_spinner_count] =
	{
		{ &m_control_point_x, true },
		{ &m_control_point_y, true },
		{ &m_clamp_min, false },
		{ &m_clamp_max, false },
		{ &m_constant_min, false },
		{ &m_constant_max, false },
		{ &m_frequency[0], false },
		{ &m_phase[0], false },
		{ &m_amplitude_min[0], false },
		{ &m_amplitude_max[0], false },
		{ &m_frequency[1], false },
		{ &m_phase[1], false },
		{ &m_amplitude_min[1], false },
		{ &m_amplitude_max[1], false },
		{ &m_exponent[0], false },
		{ &m_exponent[1], false }
	};

	for (unsigned long spinner_index = 0; spinner_index < NUMBEROF(m_value_spinners); spinner_index++)
	{
		CRect rect;

		buddy_window_configs[spinner_index].buddy->GetWindowRect(&rect);
		ScreenToClient(&rect);
		rect.left = rect.right - k_spinner_width;
		m_value_spinners[spinner_index].Create(WS_CHILD | UDS_ALIGNRIGHT | UDS_ARROWKEYS, rect, this, k_first_spinner_id + spinner_index);

		if (buddy_window_configs[spinner_index].normalized)
		{
			m_value_spinners[spinner_index].SetRange(0, 100);
		}
		else
		{
			UDACCEL accelerations[] =
			{
				{ 0, 1 },
				{ 2, 5 },
				{ 5, 20 },
				{ 10, 100 },
				{ 15, 500 },
				{ 20, 1000 }
			};

			m_value_spinners[spinner_index].SetAccel(NUMBEROF(accelerations), accelerations);
			m_value_spinners[spinner_index].SetRange32(LONG_MIN, LONG_MAX);
		}

		m_value_spinners[spinner_index].SetBuddy(buddy_window_configs[spinner_index].buddy);
	}

	for (unsigned long color_index = 0; color_index < NUMBEROF(m_color_buttons); color_index++)
	{
		CRect rect(CPoint(0, 0), CSize(m_colors_rect.Width(), m_colors_rect.Width()));

		m_color_buttons[color_index].Create(NULL, WS_CHILD | BS_OWNERDRAW, rect, this, k_first_color_button_id + color_index);
	}

	reset_input_value_controls();
	reset_function_context_controls();
	reset_color_buttons();
	UpdateData(FALSE);

	return TRUE;
}

BOOL c_function_dialog::PreTranslateMessage(MSG* message)
{
	CWnd* parent = GetParent();

	return parent ? parent->PreTranslateMessage(message) : FALSE;
}

void c_function_dialog::OnDrawItem(int control_id, DRAWITEMSTRUCT* draw_item)
{
	if (IN_RANGE(control_id, k_first_color_button_id, k_last_color_button_id))
	{
		if (m_function)
		{
			CDC* dc = CDC::FromHandle(draw_item->hDC);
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

			dc->FillSolidRect(bounds, GetSysColor(COLOR_3DFACE));
			dc->Draw3dRect(bounds, outer_top_left, outer_bottom_right);
			bounds.DeflateRect(1, 1);
			dc->Draw3dRect(bounds, inner_top_left, inner_bottom_right);
			bounds.DeflateRect(1, 1);
			dc->FillSolidRect(bounds, pixel32_to_colorref(m_function->get_color(control_id - k_first_color_button_id)));
		}
	}
	else if (control_id_to_parameter_type(control_id) != NONE)
	{
		long parameter = control_id_to_parameter_type(control_id);

		if (m_valid_parameters & FLAG(parameter))
		{
			char value_name[256];

			if (!m_parameter_definitions[parameter].format_element(m_tag_index, draw_item->itemID, value_name, sizeof(value_name)))
			{
				csstrnzcpy(value_name, "", sizeof(value_name));
			}
			draw_combo_box_item(draw_item, value_name);
		}
	}
	else
	{
		CDialog::OnDrawItem(control_id, draw_item);
	}
}

void c_function_dialog::OnMeasureItem(int control_id, MEASUREITEMSTRUCT* measure_item)
{
	const int* control_ids_end = g_parameter_control_ids + k_function_parameter_count;

	if (std::find(g_parameter_control_ids, control_ids_end, control_id) != control_ids_end)
	{
		measure_item->itemHeight -= GetSystemMetrics(SM_CYFRAME);
	}
	else
	{
		CDialog::OnMeasureItem(control_id, measure_item);
	}
}

void c_function_dialog::update_output_text(const CRect& rect, const CPoint& point, e_function_graph_rect graph_rect, real_point2d* out_point)
{
	real_point2d graph_point;
	CPoint relative_point = point - rect.TopLeft();
	real y = PIN(1.0f - (real)relative_point.y / rect.Height(), 0.0f, 1.0f);
	real x = PIN((real)relative_point.x / rect.Width(), 0.0f, 1.0f);

	graph_point.x = x;
	graph_point.y = y;

	switch (graph_rect)
	{
	case _function_graph_rect_graph:
		break;
	case _function_graph_rect_gradient:
	{
		real value0 = m_function->evaluate(x, 0.0f);
		real value1 = m_function->evaluate(x, 1.0f);

		graph_point.y = (value1 - value0) * y + value0;
		break;
	}
	default:
		match_unreachable(THIS_FILE, 1439);
	}

	if (out_point)
	{
		*out_point = graph_point;
	}

	pixel32 color = m_function->evaluate_color(graph_point.y);

	if (m_function->get_color_graph_type() == c_function_definition::_function_color_graph_type_scalar)
	{
		real value = m_function->evaluate(x, graph_point.y);

		graph_point.y = m_function->map_to_output_range(value);
	}

	CString output;

	output.Format(" X: %.2f\n Y: %.2f\n\n R: %d\n G: %d\n B: %d", x, graph_point.y, (color >> 16) & 0xff, (color >> 8) & 0xff, color & 0xff);
	m_output_text.SetWindowText(output);
}

c_function_definition* c_function_dialog::get_function()
{
	return m_function;
}

void c_function_dialog::update(bool modified)
{
	if (modified)
	{
		m_parent->set_modified(true);
	}
	UpdateData(FALSE);
}

bool c_function_dialog::find_function_point(const real_point2d& point, s_function_point* out_function_point, bool find_next)
{
	match_assert(THIS_FILE, 1518, m_function);
	match_assert(THIS_FILE, 1519, out_function_point);

	bool found = false;
	long graph_count = m_function->get_graph_count();
	long first_graph_index = m_point_selected ? m_selected_point.graph_index + (find_next ? 1 : 0) : 0;
	long first_point_index = m_point_selected ? m_selected_point.point_index + (find_next ? 1 : 0) : 0;

	for (long graph_offset = 0; graph_offset < graph_count; graph_offset++)
	{
		long graph_index = (graph_offset + first_graph_index) % graph_count;
		long point_count = m_function->get_control_point_count(graph_index);

		for (long point_offset = 0; point_offset < point_count; point_offset++)
		{
			long point_index = (point_offset + first_point_index) % point_count;

			double distance_squared = distance_squared2d(m_function->get_control_point(graph_index, point_index), &point);

			if ((real)distance_squared <= SQR(0.05f))
			{
				s_function_point best_point;

				found = true;
				best_point.graph_index = graph_index;
				best_point.point_index = point_index;
				*out_function_point = best_point;
				goto done;
			}
		}
	}

done:
	return found;
}

void c_function_dialog::select_point(unsigned char graph_index, unsigned char point_index)
{
	m_point_selected = true;
	m_control_point_x.EnableWindow(TRUE);
	m_control_point_y.EnableWindow(TRUE);
	m_selected_point.graph_index = graph_index;
	m_selected_point.point_index = point_index;
	UpdateData(FALSE);
	update_function_graph();
}

void c_function_dialog::hilight_point(unsigned char graph_index, unsigned char point_index)
{
	m_point_hilighted = true;
	m_hilighted_point.graph_index = graph_index;
	m_hilighted_point.point_index = point_index;
	update_function_graph();
}

void c_function_dialog::unselect_point()
{
	m_point_selected = false;
	m_control_point_x.EnableWindow(FALSE);
	m_control_point_y.EnableWindow(FALSE);
	update_function_graph();
}

void c_function_dialog::unhilight_point()
{
	m_point_hilighted = false;
	update_function_graph();
}

CRect c_function_dialog::calc_graph_rect(const CRect& rect)
{
	CRect function_rect;

	if (rect.Height() > k_graph_height)
	{
		function_rect.top = rect.top + (rect.Height() - k_graph_height) / 2;
		function_rect.bottom = function_rect.top + k_graph_height;
	}
	else
	{
		function_rect.top = rect.top + k_graph_border;
		function_rect.bottom = rect.bottom - k_graph_border;
	}

	if (rect.Width() > k_graph_width)
	{
		function_rect.left = rect.left + (rect.Width() - k_graph_width) / 2;
		function_rect.right = function_rect.left + k_graph_width;
	}
	else
	{
		function_rect.left = rect.left;
		function_rect.right = rect.right;
	}

	return function_rect;
}

void c_function_dialog::update_function_graph()
{
	if (m_function)
	{
		m_graph_dc->clear();

		if (m_function->get_function_type() != c_function_definition::_function_type_constant && m_function->get_color_graph_type() != c_function_definition::_function_color_graph_type_scalar)
		{
			TRIVERTEX background_vertices[2 * (c_function_definition::k_maximum_colors_per_function_field - 1)];
			GRADIENT_RECT background_indices[c_function_definition::k_maximum_colors_per_function_field - 1];
			long vertex_count = 0;
			long rect_count = 0;

			switch (m_function->get_color_graph_type())
			{
			case 0:
			case 1:
			case 2:
			{
				pixel32 top_color = m_function->evaluate_color(1.0f);
				pixel32 bottom_color = m_function->evaluate_color(0.0f);

				vertex_count = 2;
				rect_count = 1;
				background_vertices[0].x = 0;
				background_vertices[0].y = 0;
				SET_GRADIENT_VERTEX_COLOR(background_vertices[0], top_color);
				background_vertices[1].x = m_graph_rect.Width();
				background_vertices[1].y = m_graph_rect.Height();
				SET_GRADIENT_VERTEX_COLOR(background_vertices[1], bottom_color);
				background_indices[0].UpperLeft = 0;
				background_indices[0].LowerRight = 1;
				break;
			}
			case 3:
			case 4:
			{
				long color_count = m_function->get_color_count();

				vertex_count = 2 * color_count;
				rect_count = color_count - 1;
				for (long rect_index = 0; rect_index < rect_count; rect_index++)
				{
					long upper_index = 2 * rect_index;
					long lower_index = upper_index + 1;
					pixel32 bottom_color = m_function->get_color(rect_index);
					pixel32 top_color = m_function->get_color(rect_index + 1);
					long bottom = m_graph_rect.Height() - m_graph_rect.Height() * rect_index / rect_count;
					long top = m_graph_rect.Height() - m_graph_rect.Height() * (rect_index + 1) / rect_count;

					background_vertices[upper_index].x = 0;
					background_vertices[upper_index].y = top;
					SET_GRADIENT_VERTEX_COLOR(background_vertices[upper_index], top_color);
					background_vertices[lower_index].x = m_graph_rect.Width();
					background_vertices[lower_index].y = bottom;
					SET_GRADIENT_VERTEX_COLOR(background_vertices[lower_index], bottom_color);
					background_indices[rect_index].UpperLeft = upper_index;
					background_indices[rect_index].LowerRight = lower_index;
				}
				break;
			}
			default:
				match_unreachable(THIS_FILE, 1702);
			}

			m_graph_dc->GradientFill(background_vertices, vertex_count, background_indices, rect_count, GRADIENT_FILL_RECT_V);
		}
		else
		{
			m_graph_dc->FillSolidRect(CRect(0, 0, m_graph_rect.Width(), m_graph_rect.Height()), RGB(0xc0, 0xc0, 0xc0));
		}

		{
			CPen thick_pen(PS_SOLID, 3, RGB(0xc0, 0xc0, 0xc0));
			CPen thin_pen(PS_SOLID, 1, RGB(0x80, 0x80, 0x80));
			CPen* pens[] = { &thick_pen, &thin_pen };

			for (unsigned long pen_index = 0; pen_index < NUMBEROF(pens); pen_index++)
			{
				CPen* old_pen = m_graph_dc->SelectObject(pens[pen_index]);

				for (long row = 0; row <= k_graph_grid_count; row++)
				{
					m_graph_dc->MoveTo(0, m_graph_rect.Height() * row / k_graph_grid_count);
					m_graph_dc->LineTo(m_graph_rect.Width(), m_graph_rect.Height() * row / k_graph_grid_count);
				}

				for (long column = 0; column <= k_graph_grid_count; column++)
				{
					m_graph_dc->MoveTo(m_graph_rect.Width() * column / k_graph_grid_count, 0);
					m_graph_dc->LineTo(m_graph_rect.Width() * column / k_graph_grid_count, m_graph_rect.Height());
				}

				m_graph_dc->SelectObject(old_pen);
			}
		}

		long function_type = m_function->get_function_type();

		switch (function_type)
		{
		case c_function_definition::_function_type_spline:
		case c_function_definition::_function_type_spline2:
		{
			long graph_count = m_function->get_graph_count();
			long first_graph_index = m_point_selected ? m_selected_point.graph_index + 1 : 0;

			for (long graph_offset = 0; graph_offset < graph_count; graph_offset++)
			{
				long graph_index = (first_graph_index + graph_offset) % graph_count;
				CPen thick_pen(PS_SOLID, 3, m_point_selected && m_selected_point.graph_index == graph_index ? RGB(0x80, 0x80, 0x80) : RGB(0, 0, 0));
				CPen thin_pen(PS_SOLID, 1, graph_index == 0 ? RGB(0, 0xff, 0) : RGB(0xff, 0, 0));
				CPen* pens[] = { &thick_pen, &thin_pen };

				for (unsigned long pen_index = 0; pen_index < NUMBEROF(pens); pen_index++)
				{
					CPen* old_pen = m_graph_dc->SelectObject(pens[pen_index]);
					const real_point2d* control_points[4];

					control_points[0] = m_function->get_control_point(graph_index, 0);
					control_points[1] = m_function->get_control_point(graph_index, 1);
					control_points[2] = m_function->get_control_point(graph_index, 2);
					control_points[3] = m_function->get_control_point(graph_index, 3);

					m_graph_dc->MoveTo(m_graph_rect.Width() * control_points[0]->x, real_to_long_round(m_graph_rect.Height() * (1.0f - control_points[0]->y)));
					m_graph_dc->LineTo(m_graph_rect.Width() * control_points[1]->x, real_to_long_round(m_graph_rect.Height() * (1.0f - control_points[1]->y)));
					m_graph_dc->MoveTo(m_graph_rect.Width() * control_points[3]->x, real_to_long_round(m_graph_rect.Height() * (1.0f - control_points[3]->y)));
					m_graph_dc->LineTo(m_graph_rect.Width() * control_points[2]->x, real_to_long_round(m_graph_rect.Height() * (1.0f - control_points[2]->y)));
					m_graph_dc->SelectObject(old_pen);
				}
			}
		}
			break;
		}

		{
			long graph_count = m_function->get_graph_count();
			long first_graph_index = m_point_selected ? m_selected_point.graph_index + 1 : 0;

			for (long graph_offset = 0; graph_offset < graph_count; graph_offset++)
			{
				long graph_index = (first_graph_index + graph_offset) % graph_count;
				CPen thick_pen(PS_SOLID, 3, m_point_selected && m_selected_point.graph_index == graph_index ? RGB(0xff, 0xff, 0xff) : RGB(0, 0, 0));
				CPen thin_pen(PS_SOLID, 1, graph_index == 0 ? RGB(0, 0xff, 0) : RGB(0xff, 0, 0));
				CPen* pens[] = { &thick_pen, &thin_pen };
				real range = graph_index;

				for (unsigned long pen_index = 0; pen_index < NUMBEROF(pens); pen_index++)
				{
					CPen* old_pen = m_graph_dc->SelectObject(pens[pen_index]);

					m_graph_dc->MoveTo(0, real_to_long_round((1.0f - m_function->evaluate(0.0f, range)) * m_graph_rect.Height()));
					for (long segment_index = 1; segment_index <= k_graph_segment_count; segment_index++)
					{
						real input = segment_index * (1.0f / k_graph_segment_count);
						long y = real_to_long_round((1.0f - m_function->evaluate(input, range)) * m_graph_rect.Height());
						long x = real_to_long_round(m_graph_rect.Width() * input);

						m_graph_dc->LineTo(x, y);
					}
					m_graph_dc->SelectObject(old_pen);
				}
			}
		}

		{
			long graph_count = m_function->get_graph_count();
			long first_graph_index = m_point_selected ? m_selected_point.graph_index + 1 : 0;

			for (long graph_offset = 0; graph_offset < graph_count; graph_offset++)
			{
				long graph_index = (first_graph_index + graph_offset) % graph_count;
				long point_count = m_function->get_control_point_count(graph_index);

				if (point_count)
				{
					for (long point_index = 0; point_index < point_count; point_index++)
					{
						bool selected = m_point_selected && graph_index == m_selected_point.graph_index && point_index == m_selected_point.point_index;
						bool hilighted = m_point_hilighted && graph_index == m_hilighted_point.graph_index && point_index == m_hilighted_point.point_index;
						real intensity = selected ? (hilighted ? 1.0f : 0.6f) : (hilighted ? 0.8f : 0.0f);
						const real_point2d* point = m_function->get_control_point(graph_index, point_index);
						long y = real_to_long_round(m_graph_rect.Height() * (1.0f - point->y));
						long x = real_to_long_round(m_graph_rect.Width() * point->x);

						m_graph_dc->FillSolidRect(x - 3, y - 3, 7, 7, RGB(0xff, 0xff, 0xff));

						m_graph_dc->FillSolidRect(x - 2, y - 2, 5, 5, graph_index == 0 ? RGB(0, intensity * 255.0f, 0) : RGB(intensity * 255.0f, 0, 0));
					}
				}
			}
		}

		if (m_function->get_function_type() != c_function_definition::_function_type_constant || m_function->get_color_graph_type() != c_function_definition::_function_color_graph_type_scalar)
		{
			TRIVERTEX background_vertices[k_gradient_vertex_count];
			GRADIENT_TRIANGLE background_indices[k_gradient_triangle_count];

			for (long column = 0; column <= k_gradient_width; column++)
			{
				real input = column * 0.01f;

				for (long row = 0; row <= k_gradient_height; row++)
				{
					real range = 1.0f - row * 0.05f;
					real output = m_function->evaluate(input, range);
					pixel32 color = m_function->evaluate_color(output);

					long vertex_index = column * (k_gradient_height + 1) + row;

					background_vertices[vertex_index].x = m_gradient_rect.Width() * column / k_gradient_width;
					background_vertices[vertex_index].y = m_gradient_rect.Height() * row / k_gradient_height;
					SET_GRADIENT_VERTEX_COLOR(background_vertices[vertex_index], color);
				}
			}

			for (long triangle_column = 0; triangle_column < k_gradient_width; triangle_column++)
			{
				long base_triangle_index = 2 * triangle_column * k_gradient_height;

				for (long triangle_row = 0; triangle_row < k_gradient_height; triangle_row++)
				{
					long vertex_index = triangle_column * (k_gradient_height + 1) + triangle_row;
					long upper_index = base_triangle_index + 2 * triangle_row;
					long lower_index = upper_index + 1;

					background_indices[upper_index].Vertex1 = vertex_index;
					background_indices[upper_index].Vertex2 = vertex_index + (k_gradient_height + 1);
					background_indices[upper_index].Vertex3 = vertex_index + 1;
					background_indices[lower_index].Vertex1 = vertex_index + 1;
					background_indices[lower_index].Vertex2 = vertex_index + (k_gradient_height + 1) + 1;
					background_indices[lower_index].Vertex3 = vertex_index + (k_gradient_height + 1);
				}
			}

			m_gradient_dc->GradientFill(background_vertices, k_gradient_vertex_count, background_indices, k_gradient_triangle_count, GRADIENT_FILL_TRIANGLE);
		}
		else
		{
			m_gradient_dc->FillSolidRect(m_gradient_rect, RGB(0xc0, 0xc0, 0xc0));
		}
	}
	else
	{
		m_graph_dc->FillSolidRect(0, 0, m_graph_rect.Width(), m_graph_rect.Height(), RGB(0, 0, 0));
	}

	redraw_graph();
}

void c_function_dialog::on_graph_draw(CDC* dc)
{
	if (m_function)
	{
		CRect actual_function_rect = m_graph_rect;

		actual_function_rect.InflateRect(k_graph_visible_border, k_graph_visible_border);
		dc->BitBlt(actual_function_rect.left, actual_function_rect.top, actual_function_rect.Width(), actual_function_rect.Height(), m_graph_dc, -k_graph_visible_border, -k_graph_visible_border, SRCCOPY);
		dc->ExcludeClipRect(actual_function_rect);
		dc->FillSolidRect(m_graph_frame_rect, RGB(0, 0, 0));
		dc->BitBlt(m_gradient_rect.left, m_gradient_rect.top, m_gradient_rect.Width(), m_gradient_rect.Height(), m_gradient_dc, 0, 0, SRCCOPY);
	}
}

void c_function_dialog::OnPaint()
{
	if (m_controls_invalid)
	{
		reset_input_value_controls();
		if (m_function)
		{
			reset_function_type_controls();
			reset_function_context_controls();
			reset_color_buttons();
			UpdateData(FALSE);
		}
		update_function_graph();
	}
	m_controls_invalid = false;

	CPaintDC dc(this);

	on_graph_draw(&dc);
}

void c_function_dialog::process_task_command(c_function_editor_task* (c_function_editor_task::*command)(c_function_editor_task_controller*, const real_point2d&), CPoint point)
{
	if (m_function)
	{
		if (m_graph_frame_rect.PtInRect(point) || GetCapture() == this)
		{
			real_point2d graph_point;

			update_output_text(m_graph_rect, point, _function_graph_rect_graph, &graph_point);

			c_function_editor_task* new_task = (m_current_task.get()->*command)(this, graph_point);

			if (!new_task)
			{
				ReleaseCapture();
				m_current_task = m_default_task;
			}
			else if (new_task != m_current_task.get())
			{
				SetCapture();
				m_current_task.reset(new_task);
			}
		}
		else if (m_gradient_rect.PtInRect(point))
		{
			update_output_text(m_gradient_rect, point, _function_graph_rect_gradient, NULL);
		}
		else
		{
			m_output_text.SetWindowText("");
		}
	}
	else
	{
		m_output_text.SetWindowText("");
	}
}

void c_function_dialog::OnLButtonDown(UINT flags, CPoint point)
{
	CDialog::OnLButtonDown(flags, point);
	process_task_command(&c_function_editor_task::on_left_button_down, point);
}

void c_function_dialog::OnLButtonDblClk(UINT flags, CPoint point)
{
	CDialog::OnLButtonDblClk(flags, point);
	process_task_command(&c_function_editor_task::on_left_button_double_click, point);
}

void c_function_dialog::OnLButtonUp(UINT flags, CPoint point)
{
	CDialog::OnLButtonUp(flags, point);
	process_task_command(&c_function_editor_task::on_left_button_up, point);
}

void c_function_dialog::OnRButtonDown(UINT flags, CPoint point)
{
	CDialog::OnRButtonDown(flags, point);
	process_task_command(&c_function_editor_task::on_right_button_down, point);
}

void c_function_dialog::OnRButtonDblClk(UINT flags, CPoint point)
{
	CDialog::OnRButtonDblClk(flags, point);
	process_task_command(&c_function_editor_task::on_right_button_double_click, point);
}

void c_function_dialog::OnRButtonUp(UINT flags, CPoint point)
{
	CDialog::OnRButtonUp(flags, point);
	process_task_command(&c_function_editor_task::on_right_button_up, point);
}

void c_function_dialog::OnMouseMove(UINT flags, CPoint point)
{
	CDialog::OnMouseMove(flags, point);
	process_task_command(&c_function_editor_task::on_mouse_move, point);
}
