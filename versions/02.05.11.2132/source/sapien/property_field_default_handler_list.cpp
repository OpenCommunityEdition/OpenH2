/* ---------- headers */

#include "stdafx.h"
#include "sapien/property_field_default_handler_list.h"
#include "sapien/property_field_defs.h"
#include "sapien/property_complex_field_defs.h"

/* ---------- globals */

field_notify_handler field_handlers[NUMBER_OF_TAG_FIELD_TYPES] =
{
	{ field_string_exchange, NULL },
	{ field_string_exchange, NULL },
	{ field_string_exchange, NULL },
	{ field_string_exchange, NULL },
	{ field_char_exchange, NULL },
	{ field_short_exchange, NULL },
	{ field_long_exchange, NULL },
	{ field_angle_exchange, NULL },
	{ field_pad_exchange, NULL },
	{ NULL, NULL },
	{ field_flags_exchange, field_flags_color_control },
	{ field_flags_exchange, field_flags_color_control },
	{ field_flags_exchange, field_flags_color_control },
	{ field_point2d_exchange, NULL },
	{ field_rectangle2d_exchange, NULL },
	{ field_editor_color_exchange, field_color_color_control },
	{ field_editor_color_exchange, field_color_color_control },
	{ field_real_exchange, NULL },
	{ field_real_fraction_exchange, NULL },
	{ field_real_point2d_exchange, NULL },
	{ field_real_point3d_exchange, NULL },
	{ field_real_vector2d_exchange, NULL },
	{ field_real_vector3d_exchange, NULL },
	{ field_pad_exchange, NULL },
	{ field_real_euler_angles2d_exchange, NULL },
	{ field_real_euler_angles3d_exchange, NULL },
	{ field_pad_exchange, NULL },
	{ field_pad_exchange, NULL },
	{ field_editor_color_exchange, field_color_color_control },
	{ field_editor_color_exchange, field_color_color_control },
	{ field_editor_color_exchange, field_color_color_control },
	{ field_editor_color_exchange, field_color_color_control },
	{ field_short_integer_bounds_exchange, NULL },
	{ field_angle_bounds_exchange, NULL },
	{ field_real_bounds_exchange, NULL },
	{ field_real_fraction_bounds_exchange, NULL },
	{ field_pad_exchange, NULL },
	{ field_pad_exchange, NULL },
	{ NULL, NULL },
	{ NULL, NULL },
	{ NULL, NULL },
	{ NULL, NULL },
	{ field_field_data_exchange, NULL },
	{ field_pad_exchange, NULL },
	{ field_pad_exchange, NULL },
	{ field_pad_exchange, NULL },
	{ field_pad_exchange, NULL },
	{ field_pad_exchange, NULL },
	{ field_pad_exchange, NULL },
	{ field_explanation_exchange, NULL },
	{ field_pad_exchange, NULL },
	{ field_pad_exchange, NULL },
	{ field_pad_exchange, NULL }
};
