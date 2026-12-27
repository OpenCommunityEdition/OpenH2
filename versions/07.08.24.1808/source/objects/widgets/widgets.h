#ifndef __WIDGETS_H__
#define __WIDGETS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	_widget_type_antenna = 0,
	_widget_type_cloth,
	_widget_type_liquid,
	NUMBER_OF_WIDGET_TYPES
};

enum
{
	MAXIMUM_WIDGETS_PER_MAP = 64
};

/* ---------- forward declarations */

struct s_data_array;
struct s_rendered_geometry;

/* ---------- prototypes */

void widgets_initialize(void);
void widgets_initialize_for_new_map(void);
void widgets_dispose_from_old_map(void);
void widgets_dispose(void);
void widgets_delete(long object_index);
void widget_delete_type_datum(long object_index, long type_datum_index);
bool widgets_need_lighting(long widget_index);
bool widgets_render_build_default(long shader_index, short collection_type, long level_of_detail, long render_layer, long pass_index, long user_data, s_rendered_geometry *rendered_geometry);
void widgets_submit(short collection_type, long object_index, unsigned long flags);
void widgets_render(long object_index);
void widgets_update(real dt);
void widgets_new(long object_index);

/* ---------- globals */

extern s_data_array *widget_data;

#endif // __WIDGETS_H__
