#ifndef __ERROR_REPORT_RENDER_H__
#define __ERROR_REPORT_RENDER_H__
#pragma once

/* ---------- types */

struct s_model_skinning;
struct tag_block;

/* ---------- prototypes */

void error_report_show_substring(char const *substring);
void error_report_hide_substring(char const *substring);
void error_report_show_all(void);
void error_report_hide_all(void);
void error_report_list(void);
bool error_report_render_active(void);
void error_report_render(tag_block const *report_categories, s_model_skinning const *skinning);

/* ---------- globals */

extern bool error_geometry_draw_names;
extern long error_geometry_tangent_space;
extern long error_geometry_lightmap_lights;

#endif // __ERROR_REPORT_RENDER_H__
