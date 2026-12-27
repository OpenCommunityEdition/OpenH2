#ifndef __CINEMATICS_H__
#define __CINEMATICS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

enum string_id;
union rectangle2d;

/* ---------- prototypes */

void cinematic_initialize(void);
void cinematic_dispose(void);
void cinematic_initialize_for_new_map(void);
void cinematic_dispose_from_old_map(void);
void cinematic_start(void);
bool cinematic_can_be_skipped(void);
bool cinematic_suppressing_bsp_object_creation(void);
void cinematic_skip_start(void);
void cinematic_skip_stop(void);
void cinematic_show_letterbox(bool show);
void cinematic_show_letterbox_immediate(bool show);
void cinematic_outro_start(void);
void draw_quad(rectangle2d *rect, unsigned long color);
void cinematic_set_title(short index);
void cinematic_set_title_delayed(short index, real delay);
void cinematic_force_title(short index);
void cinematic_scripting_suppress_bsp_object_creation(bool suppress);
void cinematic_create_and_attach_players_weapon(long owner_object_index, string_id parent_marker_label, string_id child_marker_label);
void cinematic_move_attached_objects(long object_index, string_id from_marker_label, string_id to_marker_label, string_id child_marker_label);
void cinematic_update(void);
void cinematic_render(void);
void cinematic_stop(void);
void scripted_time_code_show(bool on);
void scripted_time_code_start(bool start);
void scripted_time_code_reset(void);
void hs_subtitle(string_id subtitle_id, real duration);
bool cinematic_in_progress(void);
bool campaign_cinematic_in_progress(void);

/* ---------- globals */

extern long g_letter_box_style;

#endif // __CINEMATICS_H__
