#ifndef __CSERIES_ERRORS_H__
#define __CSERIES_ERRORS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

/* The higher the priority, the less is shown: _error_log only goes to the file. */
enum error_priority
{
	_error_immediate = 0,
	_error_delayed,
	_error_silent,
	_error_log,
	NUMBER_OF_ERROR_MESSAGE_PRIORITIES
};

/* ---------- types */

struct file_reference;

/* ---------- prototypes */

void errors_initialize(void);
void errors_dispose(void);
bool errors_add_fatal_error_callback(void (*proc)(void));
void call_fatal_error_callbacks(void);
void error(error_priority priority, char const *format, ...);
void __cdecl error_va(error_priority priority, char const *format, char *arglist);
void errors_output_to_debug_file(bool output_to_debug_file);
void errors_overflow_suppression_enable(bool overflow_suppression);
char const *error_get(void);
void errors_clear(void);
void write_to_error_file(char *string, bool date);
bool upload_error_file_start(file_reference *reference);
bool upload_error_file_query(file_reference *reference);
void upload_error_file_complete(void);

#endif // __CSERIES_ERRORS_H__
