#ifndef __EDITOR_FLAGS_H__
#define __EDITOR_FLAGS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

union real_argb_color;
union real_point3d;

/* ---------- prototypes */

void editor_set_default_flag_name(char const *new_name);
void editor_set_default_flag_description(char const *new_description);
void editor_set_flag_filter_string(char const *new_filter_string);
void editor_flags_clear(void);
void editor_flag_new_at_camera(void);
long editor_flag_find_next_camera_flag(long index, real_point3d *point);
void editor_flag_new_at_look_at_point(void);
void editor_scripted_flag_new_at_camera(char const *name, char const *description);
void editor_scripted_flag_new_at_look_at_point(char const *name, char const *description);
void editor_flag_render(char const *name, char const *description, real_point3d const *point, real_argb_color const *name_color, real_argb_color const *text_color);
void editor_flag_render_look_at_point(void);
void editor_flags_dump(char const *name);
void editor_flags_dump_default(void);
void editor_flags_dump_named(char const *name);
void editor_flags_dump_named_filtered(char const *filter, char const *name);
void editor_flags_export(char const *name);
void editor_flags_export_default(void);
void editor_flags_export_named(char const *name);
void editor_flags_export_named_filtered(char const *filter, char const *name);
void editor_flags_import(char const *comment_file_path);
void render_debug_scenario_comments(void);

/* ---------- globals */

extern bool enable_controller_flag_drop;
extern bool render_comment_flags;
extern bool render_comment_flags_look_at;
extern bool render_comment_flags_text;

#endif // __EDITOR_FLAGS_H__
