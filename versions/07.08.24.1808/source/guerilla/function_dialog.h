#ifndef __FUNCTION_DIALOG_H__
#define __FUNCTION_DIALOG_H__
#pragma once

/* ---------- headers */

#include "boost/shared_ptr.hpp"
#include "editor/function_editor_definitions.h"
#include "guerilla/dialog_utilities.h"
#include "guerilla/function_dialog_input_value.h"
#include "guerilla/function_editor_tasks.h"
#include "guerilla/resource.h"

/* ---------- forward declarations */

class c_function_dc;
class c_function_editor_definition;

/* ---------- types */

/* the window that contains a function dialog */
class c_function_dialog_parent
{
public:
	virtual void on_child_size_change(CWnd* child, const CSize& old_size, const CSize& new_size) = 0;
	virtual void set_modified(bool modified) = 0;
};

class c_function_dialog : public CDialog, public c_function_editor_task_controller
{
public:
	enum
	{
		IDD = IDD_FUNCTION
	};

	c_function_dialog(c_function_dialog_parent* parent);
	virtual ~c_function_dialog();

	virtual bool create(long tag_index, c_function_editor_definition* editor_definition, const wchar_t* name, CWnd* parent);
	void set_function(c_function_definition* function, bool enable);

	virtual c_function_definition* get_function();
	virtual void update(bool modified);
	virtual void select_point(unsigned char graph_index, unsigned char point_index);
	virtual void hilight_point(unsigned char graph_index, unsigned char point_index);
	virtual void unselect_point();
	virtual void unhilight_point();
	virtual bool find_function_point(const real_point2d& point, s_function_point* out_function_point, bool find_next);

	virtual BOOL PreTranslateMessage(MSG* message);
	virtual BOOL OnInitDialog();

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);

	afx_msg void OnPaint();
	afx_msg void OnDrawItem(int control_id, DRAWITEMSTRUCT* draw_item);
	afx_msg void OnMeasureItem(int control_id, MEASUREITEMSTRUCT* measure_item);
	afx_msg void OnLButtonDown(UINT flags, CPoint point);
	afx_msg void OnLButtonDblClk(UINT flags, CPoint point);
	afx_msg void OnLButtonUp(UINT flags, CPoint point);
	afx_msg void OnRButtonDown(UINT flags, CPoint point);
	afx_msg void OnRButtonDblClk(UINT flags, CPoint point);
	afx_msg void OnRButtonUp(UINT flags, CPoint point);
	afx_msg void OnMouseMove(UINT flags, CPoint point);
	afx_msg void OnSpinnerChange(UINT control_id, NMHDR* header, LRESULT* result);
	afx_msg void SetModifiedFlag();
	afx_msg void OnChangeMasterType();
	afx_msg void OnChangeColorCount();
	afx_msg void OnGraphToggleClicked();
	afx_msg void OnEditParameter(UINT control_id);
	afx_msg void OnColorClicked(UINT control_id);

	DECLARE_MESSAGE_MAP()

private:
	enum e_function_graph_rect
	{
		_function_graph_rect_graph = 0,
		_function_graph_rect_gradient
	};

	enum
	{
		k_spinner_count = 16,
		k_first_spinner_id = 0xbaba,
		k_last_spinner_id = k_first_spinner_id + k_spinner_count - 1,

		k_first_color_button_id = 0xdada,
		k_last_color_button_id = k_first_color_button_id + c_function_definition::k_maximum_colors_per_function_field - 1
	};

	static CRect calc_graph_rect(const CRect& rect);

	void reset_function_type_controls();
	void reset_function_context_controls();
	void reset_input_value_controls();
	void reset_value_controls(); // the name is a guess
	void reset_controls(); // the name is a guess
	void reset_color_buttons();
	void reset_layout_rects();
	void reset_value_spinners();
	void on_graph_draw(CDC* dc);
	void update_function_graph();
	void update_window_size();
	void update_output_text(const CRect& rect, const CPoint& point, e_function_graph_rect graph_rect, real_point2d* out_point);
	void process_task_command(c_function_editor_task* (c_function_editor_task::*command)(c_function_editor_task_controller*, const real_point2d&), CPoint point);

	static const c_dialog_control_list k_function_id_list1;
	static const c_dialog_control_list k_function_id_list2;
	static const c_dialog_control_list k_periodic_id_list1;
	static const c_dialog_control_list k_periodic_id_list2;
	static const c_dialog_control_list k_control_point_id_list;
	static const c_dialog_control_list k_clamp_id_list;
	static const c_dialog_control_list k_input_value_id_list;
	static const c_dialog_control_list k_input_value_range_id_list;
	static const c_dialog_control_list k_output_op_id_list;
	static const c_dialog_control_list k_output_modifier_id_list;
	static const c_dialog_control_list k_constant_id_list;
	static const c_dialog_control_list k_function_index_id_list;
	static const c_dialog_control_list k_exponent_id_list1;
	static const c_dialog_control_list k_exponent_id_list2;

	c_function_dialog_parent* m_parent;
	c_function_editor_definition* m_editor_definition;
	boost::shared_ptr<c_default_function_task> m_default_task;
	boost::shared_ptr<c_function_editor_task> m_current_task;
	c_function_dc* m_graph_dc;
	c_function_dc* m_gradient_dc;
	bool m_graph_visible;
	unsigned long m_valid_parameters;
	long m_tag_index;
	c_function_definition* m_function;

	CStatic m_output_text;
	CRect m_small_graph_rect;
	CRect m_large_graph_rect;
	CRect m_small_graph_frame_rect;
	CRect m_large_graph_frame_rect;
	CRect m_graph_rect;
	CRect m_graph_frame_rect;
	CRect m_gradient_rect;
	CRect m_colors_rect;
	CSize m_expanded_size;
	CSize m_collapsed_size;
	CSize m_constant_size;
	CSize m_old_size;
	CSize m_size;

	CComboBox m_input;
	CComboBox m_range_input;
	CComboBox m_output_modifier;
	CComboBox m_output_modifier_input;
	CComboBox m_color_count;
	CComboBox m_function_index[c_function_definition::k_maximum_graph_count];
	CEdit m_frequency[c_function_definition::k_maximum_graph_count];
	CEdit m_phase[c_function_definition::k_maximum_graph_count];
	CEdit m_amplitude_min[c_function_definition::k_maximum_graph_count];
	CEdit m_amplitude_max[c_function_definition::k_maximum_graph_count];
	CEdit m_exponent[c_function_definition::k_maximum_graph_count];
	CEdit m_control_point_x;
	CEdit m_control_point_y;
	CEdit m_clamp_min;
	CEdit m_clamp_max;
	CEdit m_constant_min;
	CEdit m_constant_max;
	CSpinButtonCtrl m_value_spinners[k_spinner_count];
	CButton m_color_buttons[c_function_definition::k_maximum_colors_per_function_field];

	bool m_controls_invalid;
	bool m_point_selected;
	bool m_point_hilighted;
	s_function_point m_selected_point;
	s_function_point m_hilighted_point;

	CComboBox m_master_type;
	c_wrapped_function_value_definition m_parameter_definitions[k_function_parameter_count];
};

#endif // __FUNCTION_DIALOG_H__
