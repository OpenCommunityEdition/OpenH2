#ifndef __CSERIES_ERRORS_H__
#define __CSERIES_ERRORS_H__
#pragma once

/* ---------- headers */

#include "math/color_math.h"

/* ---------- constants */

/* The names are those of Halo 1, but the values rise with importance here: 0 leaves out the date, 1 only goes to the
   files, 2 is displayed and kept in the message buffer, 3 is displayed in red and written to disk at once. */
enum e_error_priority
{
	_error_immediate = 0,
	_error_delayed,
	_error_silent,
	_error_log,
	k_error_priority_count
};

enum e_error_category
{
	_error_category_generic = 0,
	_error_category_internal_full,
	_error_category_internal_subfolder,
	_error_category_animation,
	_error_category_ai,
	_error_category_shaders,
	_error_category_geometry,
	_error_category_environment,
	_error_category_objects,
	_error_category_networking,
	_error_category_tags,
	_error_category_ui,
	_error_category_sound,
	_error_category_multiplayer,
	_error_category_effects,
	_error_category_animation_audio_content,
	_error_category_environment_materials,
	_error_category_object_materials,
	_error_category_design,
	_error_category_localization,
	k_error_category_count
};

/* ---------- types */

struct s_file_reference;

/* ---------- forward declarations */

union real_rgb_color;

/* ---------- prototypes */

s_file_reference *create_report_file_reference(s_file_reference *reference, char const *name);
s_file_reference *acquire_report_file_reference(e_error_category category);
void release_report_file_reference(e_error_category category, bool close_reference);
void error_specificy_subfolder(char const *subfolder);
void errors_initialize(void);
void errors_dispose(void);
void errors_flush(void);
bool errors_add_fatal_error_callback(void (*proc)(void));
void call_fatal_error_callbacks(void);
void error(e_error_priority priority, char const *format, ...);
void error(e_error_category category, e_error_priority priority, char const *format, ...);
void error(e_error_priority priority, wchar_t const *format, ...);
void error(e_error_category category, e_error_priority priority, wchar_t const *format, ...);
real_rgb_color error_color(e_error_category category);
void error_enable_display(e_error_category category, bool enable);
void error_enable_output_to_generic_file(e_error_category category, bool enable);
e_error_category error_category_from_string(char const *name);
void error_enable_display_by_string(char const *name, bool enable);
void __cdecl error_va(e_error_category category, e_error_priority priority, char const *format, char *arguments);
void __cdecl error_va(e_error_category category, e_error_priority priority, wchar_t const *format, char *arguments);
void errors_output_to_debug_file(bool output_to_debug_file);
void errors_overflow_suppression_enable(bool overflow_suppression);
#ifdef TAG_BUILD
void errors_suppress_dialogs(bool suppress);
bool errors_dialogs_suppressed(void);
#endif
char const *error_get(void);
wchar_t const *error_get_wide(void);
void errors_clear(void);
void errors_idle(void);
void write_to_error_file(e_error_category category, e_error_priority priority, char const *string, bool date);
void errors_close_and_restrict_streaming(void);
void errors_allow_streaming(void);
long upload_error_file_start(long maximum_file_count, s_file_reference *out_file_list);
void upload_error_file_complete(void);

/* ---------- globals */

extern char const *k_debug_output_filename;
extern char const *k_full_debug_output_filename;

#endif // __CSERIES_ERRORS_H__
