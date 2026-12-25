#ifndef __HS_LIBRARY_INTERNAL_H__
#define __HS_LIBRARY_INTERNAL_H__
#pragma once

/* ---------- constants */

enum
{
	_hs_function_begin = 0,
	_hs_function_begin_random,
	_hs_function_if,
	_hs_function_cond,
	_hs_function_set,
	_hs_function_and,
	_hs_function_or,
	_hs_function_plus,
	_hs_function_minus,
	_hs_function_times,
	_hs_function_divide,
	_hs_function_min,
	_hs_function_max,
	_hs_function_equal,
	_hs_function_not_equal,
	_hs_function_gt,
	_hs_function_lt,
	_hs_function_gte,
	_hs_function_lte,
	_hs_function_sleep,
	_hs_function_sleep_forever,
	_hs_function_sleep_until,
	_hs_function_wake,
	_hs_function_inspect,
	_hs_function_object_to_unit,
	_hs_function_debug_string__ai_debug_communication_suppress,
	_hs_function_debug_string__ai_debug_communication_ignore,
	_hs_function_debug_string__ai_debug_communication_focus,
	_hs_function_debug_string__first = _hs_function_debug_string__ai_debug_communication_suppress,
	_hs_function_debug_string__last = _hs_function_debug_string__ai_debug_communication_focus
};

#endif // __HS_LIBRARY_INTERNAL_H__
