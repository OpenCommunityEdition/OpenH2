#ifndef __USER_INTERFACE_WIDGET_GROUP_H__
#define __USER_INTERFACE_WIDGET_GROUP_H__
#pragma once

/* ---------- headers */

#include "tag_files/tag_groups.h"

/* ---------- constants */

/* what the tags of the user interface can hold */
enum
{
	k_maximum_number_of_animation_keyframe_blocks = 64,
	k_maximum_number_of_bitmap_blocks = 32,
	k_maximum_number_of_button_widget_blocks = 8,
	k_maximum_number_of_callout_blocks = 16,
	k_maximum_number_of_list_item_skins = 32,
	k_maximum_number_of_model_blocks = 64,
	k_maximum_number_of_model_blocks_per_screen = 16,
	k_maximum_number_of_persisant_animations = 100,
	k_maximum_number_of_screen_widgets = 256,
	k_maximum_number_of_shape_blocks = 32,
	k_maximum_number_of_shapes_per_group = 64,
	k_maximum_number_of_single_animations = 3,
	k_maximum_number_of_table_view_list_blocks = 1,
	k_maximum_number_of_table_view_list_row_blocks = 16,
	k_maximum_number_of_text_blocks = 64,
	k_maximum_number_of_widget_animations_per_screen = 32,
	k_maximum_points_per_shape = 16
};

/* ---------- globals */

#ifdef TAG_BUILD
extern tag_reference_definition g_user_interface_widget_reference;
extern tag_reference_definition g_user_interface_list_skin_reference;
extern tag_reference_definition g_user_interface_globals_reference;
#endif

#endif // __USER_INTERFACE_WIDGET_GROUP_H__
