#ifndef __SCENARIO_INTERPOLATORS_H__
#define __SCENARIO_INTERPOLATORS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/function_definitions.h"

/* ---------- forward declarations */

enum string_id;

/* ---------- types */

struct s_scenario_interpolator
{
	string_id name;
	string_id accelerator_interpolator_name;
	string_id multiplier_interpolator_name;
	c_function_definition function;
	short runtime_accelerator_interpolator_index;
	short runtime_multiplier_interpolator_index;
};

/* ---------- prototypes */

void scenario_interpolators_initialize(void);
void scenario_interpolators_dispose(void);
void scenario_interpolators_initialize_for_new_map(void);
void scenario_interpolators_dispose_from_old_map(void);
void scenario_interpolators_frame_update(real dt);
real scenario_interpolator_get_current_value(long interpolator_index);
real scenario_interpolator_evaluate_at(long interpolator_index, real value_in);
long hs_interpolator_start(string_id name_id, real final_value, real time_to_reach_final_value);
long hs_interpolator_start_smooth(string_id name_id, real final_value, real time_to_reach_final_value);
long hs_interpolator_stop(string_id name_id);
long hs_interpolator_restart(string_id name_id);
bool hs_interpolator_is_active(string_id name_id);
bool hs_interpolator_is_finished(string_id name_id);
long hs_interpolator_set_current_value(string_id name_id, real value);
real hs_interpolator_get_current_value(string_id name_id, bool use_function);
real hs_interpolator_get_start_value(string_id name_id, bool use_function);
real hs_interpolator_get_final_value(string_id name_id, bool use_function);
real hs_interpolator_get_current_phase(string_id name_id);
real hs_interpolator_get_current_time_fraction(string_id name_id);
real hs_interpolator_get_start_time(string_id name_id);
real hs_interpolator_get_final_time(string_id name_id);
real hs_interpolator_evaluate_at(string_id name_id, real value_in, bool use_function);
real hs_interpolator_evaluate_at_time_fraction(string_id name_id, real time_fraction_in, bool use_function);
real hs_interpolator_evaluate_at_time(string_id name_id, real time_in, bool use_function);
real hs_interpolator_evaluate_at_time_delta(string_id name_id, real time_delta, bool use_function);
void hs_interpolator_stop_all(void);
void hs_interpolator_restart_all(void);
void hs_interpolator_flip_last_interpolator(void);

#endif // __SCENARIO_INTERPOLATORS_H__
