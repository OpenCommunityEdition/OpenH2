#ifndef __CINEMATICS_H__
#define __CINEMATICS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	MAXIMUM_ACTIVE_CINEMATIC_TITLES = 4,
	k_cinematic_dolly_marker_name_length = 32
};

/* ---------- forward declarations */

struct cinematic_globals_definition;
union real_point3d;
union real_vector3d;
union rectangle2d;

/* ---------- types */

struct cinematic_title_datum
{
	short title_index;
	short title_timer;
};

struct cinematic_globals_definition
{
	real letter_box_amount;
	long letter_box_last_game_time;
	bool letter_box;
	bool cinematic_in_progress;
	bool cinematic_skip_in_progress;
	bool cinematic_suppress_bsp_object_creation;
	cinematic_title_datum active_titles[MAXIMUM_ACTIVE_CINEMATIC_TITLES];
	char dolly_marker_name[k_cinematic_dolly_marker_name_length];
	long dolly_object_index;
	real dolly_initial_distance;
	real dolly_amount;
	real dolly_fade_velocity;
	bool dolly_starting;
};

/* ---------- prototypes */

void cinematic_initialize(void);
void cinematic_dispose(void);
void cinematic_initialize_for_new_map(void);
void cinematic_dispose_from_old_map(void);
void cinematic_start(void);
bool cinematic_can_be_skipped(void);
void cinematic_skip_start(void);
void cinematic_skip_stop(void);
void cinematic_show_letterbox(bool show);
void draw_quad(rectangle2d *rect, unsigned long color);
void cinematic_set_title(short index);
void cinematic_set_title_delayed(short index, real delay);
void cinematic_force_title(short index);
void cinematic_suppress_bsp_object_creation(bool suppress);
void cinematic_dolly_start(long object_index, char const *marker_name);
void cinematic_dolly_stop(real fade_time);
real cinematic_dolly_get_field_of_view_scale(real_point3d const *camera_position, real_vector3d const *camera_forward);
void cinematic_render(void);
void cinematic_stop(void);
bool cinematic_in_progress(void);

/* ---------- globals */

extern cinematic_globals_definition *cinematic_globals;

#endif // __CINEMATICS_H__
