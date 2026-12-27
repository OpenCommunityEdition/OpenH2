#ifndef __CUSTOM_FIELD_DIALOGS_H__
#define __CUSTOM_FIELD_DIALOGS_H__
#pragma once

/* ---------- headers */

#include <map>

#include "sapien/field_info_dialog_handler.h"

/* ---------- prototypes */

void initialize_custom_field_dialog_maps(std::map<unsigned long, field_info_dialog_factory *> *factory_map);

/* ---------- globals */

extern real firing_point_height;
extern real firing_point_variance;
extern long decal_alignment_axis;

#endif // __CUSTOM_FIELD_DIALOGS_H__
