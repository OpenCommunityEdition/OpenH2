#ifndef __WIDGETS_H__
#define __WIDGETS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	_widget_type_flag = 0,
	_widget_type_antenna,
	_widget_type_glow,
	_widget_type_light_volume,
	_widget_type_lightning,
	NUMBER_OF_WIDGET_TYPES,
	_widget_type_internal_sprite = NUMBER_OF_WIDGET_TYPES,
	_widget_type_internal_occlusion_test
};

/* The flags of rasterizer_widget_begin. */
enum
{
	_widget_internal_zbuffer_bit = 0,
	_widget_internal_zbuffer_write_bit
};

enum
{
	MAXIMUM_WIDGETS_PER_MAP = 64
};

/* ---------- forward declarations */

struct render_animation;
struct render_lighting;
struct s_data_array;

/* ---------- prototypes */

void widgets_initialize(void);
void widgets_initialize_for_new_map(void);
void widgets_dispose_from_old_map(void);
void widgets_dispose(void);
void widgets_delete(long object_index);
bool widgets_need_lighting(long widget_index);
void widgets_render(long object_index, render_lighting const *lighting, render_animation const *animation);
void widgets_update(real dt);
void widgets_new(long object_index);

/* ---------- globals */

extern s_data_array *widget_data;

#endif // __WIDGETS_H__
