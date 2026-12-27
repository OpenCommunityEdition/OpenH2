/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/function_dialog.h"

/* ---------- constants */

static const long function_ids1[] =
{
	IDC_FUNCTION_MIN1,
	IDC_FUNCTION_MIN1_LABEL,
	IDC_FUNCTION_MAX1,
	IDC_FUNCTION_MAX1_LABEL,
	IDC_FUNCTION_INDEX1,
	IDC_FUNCTION_INDEX1_LABEL
};

static const long function_ids2[] =
{
	IDC_FUNCTION_MIN2,
	IDC_FUNCTION_MIN2_LABEL,
	IDC_FUNCTION_MAX2,
	IDC_FUNCTION_MAX2_LABEL,
	IDC_FUNCTION_INDEX2,
	IDC_FUNCTION_INDEX2_LABEL
};

static const long periodic_ids1[] =
{
	IDC_FUNCTION_FREQUENCY1,
	IDC_FUNCTION_FREQUENCY1_LABEL,
	IDC_FUNCTION_PHASE1,
	IDC_FUNCTION_PHASE1_LABEL
};

static const long periodic_ids2[] =
{
	IDC_FUNCTION_FREQUENCY2,
	IDC_FUNCTION_FREQUENCY2_LABEL,
	IDC_FUNCTION_PHASE2,
	IDC_FUNCTION_PHASE2_LABEL
};

static const long control_point_ids[] =
{
	IDC_FUNCTION_CONTROL_POINT_X,
	IDC_FUNCTION_CONTROL_POINT_X_LABEL,
	IDC_FUNCTION_CONTROL_POINT_Y,
	IDC_FUNCTION_CONTROL_POINT_Y_LABEL
};

static const long clamp_ids[] =
{
	IDC_FUNCTION_CLAMP_MIN,
	IDC_FUNCTION_CLAMP_MAX
};

static const long input_value_ids[] =
{
	IDC_FUNCTION_INPUT_LABEL,
	IDC_FUNCTION_INPUT
};

static const long input_value_range_ids[] =
{
	IDC_FUNCTION_RANGED,
	IDC_FUNCTION_RANGE_INPUT
};

static const long output_op_ids[] =
{
	IDC_FUNCTION_OUTPUT_MODIFIER,
	IDC_FUNCTION_OUTPUT_MODIFIER_LABEL
};

static const long output_modifier_ids[] =
{
	IDC_FUNCTION_OUTPUT_MODIFIER_INPUT
};

/* ---------- globals */

const c_dialog_control_list c_function_dialog::k_function_id_list1 = { function_ids1, NUMBEROF(function_ids1) };
const c_dialog_control_list c_function_dialog::k_function_id_list2 = { function_ids2, NUMBEROF(function_ids2) };
const c_dialog_control_list c_function_dialog::k_periodic_id_list1 = { periodic_ids1, NUMBEROF(periodic_ids1) };
const c_dialog_control_list c_function_dialog::k_periodic_id_list2 = { periodic_ids2, NUMBEROF(periodic_ids2) };
const c_dialog_control_list c_function_dialog::k_control_point_id_list = { control_point_ids, NUMBEROF(control_point_ids) };
const c_dialog_control_list c_function_dialog::k_clamp_id_list = { clamp_ids, NUMBEROF(clamp_ids) };
const c_dialog_control_list c_function_dialog::k_input_value_id_list = { input_value_ids, NUMBEROF(input_value_ids) };
const c_dialog_control_list c_function_dialog::k_input_value_range_id_list = { input_value_range_ids, NUMBEROF(input_value_range_ids) };
const c_dialog_control_list c_function_dialog::k_output_op_id_list = { output_op_ids, NUMBEROF(output_op_ids) };
const c_dialog_control_list c_function_dialog::k_output_modifier_id_list = { output_modifier_ids, NUMBEROF(output_modifier_ids) };
