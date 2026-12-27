/* ---------- headers */

#include "stdafx.h"
#include "sapien/property_field_factory_list.h"

#include "guerilla/tag_information.h"
#include "math/real_math.h"
#include "sapien/custom_field_dialogs.h"
#include "sapien/property_field_block_handler.h"
#include "sapien/property_field_block_index_handler.h"
#include "sapien/property_field_color_handler.h"
#include "sapien/property_field_custom_factory.h"
#include "sapien/property_field_default_dialogs.h"
#include "sapien/property_field_enum_handler.h"
#include "sapien/property_field_factory.h"
#include "sapien/property_field_tag_reference_handler.h"
#include "tag_files/tag_groups.h"

/* ---------- globals */

field_dialog_factory default_field_info_handler_class_factory(create_default_dialog, NONE);
field_dialog_factory field_tag_reference_dialog_handler_class_factory(create_tag_reference_dialog, _field_tag_reference);
field_dialog_factory field_enum_dialog_handler_class_factory(create_enum_dialog, NONE);
field_dialog_factory field_block_index_dialog_handler_class_factory(create_block_index_dialog, NONE);
field_dialog_factory field_block_index_custom_search_dialog_handler_class_factory(create_block_index_custom_search_dialog, NONE);
field_dialog_factory field_block_dialog_handler_class_factory(create_block_dialog, NONE);
field_dialog_factory field_color_dialog_handler_class_factory(create_color_dialog, NONE);
custom_dialog_factory custom_field_class_factory(initialize_custom_field_dialog_maps, _field_custom);

field_info_dialog_factory *field_class_factory[NUMBER_OF_TAG_FIELD_TYPES] =
{
	&default_field_info_handler_class_factory,                     /* _field_string */
	&default_field_info_handler_class_factory,                     /* _field_long_string */
	&default_field_info_handler_class_factory,                     /* _field_string_id */
	&default_field_info_handler_class_factory,                     /* _field_old_string_id */
	&default_field_info_handler_class_factory,                     /* _field_char_integer */
	&default_field_info_handler_class_factory,                     /* _field_short_integer */
	&default_field_info_handler_class_factory,                     /* _field_long_integer */
	&default_field_info_handler_class_factory,                     /* _field_angle */
	&default_field_info_handler_class_factory,                     /* _field_tag */
	&field_enum_dialog_handler_class_factory,                      /* _field_char_enum */
	&field_enum_dialog_handler_class_factory,                      /* _field_enum */
	&field_enum_dialog_handler_class_factory,                      /* _field_long_enum */
	&default_field_info_handler_class_factory,                     /* _field_long_flags */
	&default_field_info_handler_class_factory,                     /* _field_word_flags */
	&default_field_info_handler_class_factory,                     /* _field_byte_flags */
	&default_field_info_handler_class_factory,                     /* _field_point2d */
	&default_field_info_handler_class_factory,                     /* _field_rectangle2d */
	&field_color_dialog_handler_class_factory,                     /* _field_rgb_color */
	&field_color_dialog_handler_class_factory,                     /* _field_argb_color */
	&default_field_info_handler_class_factory,                     /* _field_real */
	&default_field_info_handler_class_factory,                     /* _field_real_fraction */
	&default_field_info_handler_class_factory,                     /* _field_real_point2d */
	&default_field_info_handler_class_factory,                     /* _field_real_point3d */
	&default_field_info_handler_class_factory,                     /* _field_real_vector2d */
	&default_field_info_handler_class_factory,                     /* _field_real_vector3d */
	&default_field_info_handler_class_factory,                     /* _field_real_quaternion */
	&default_field_info_handler_class_factory,                     /* _field_real_euler_angles2d */
	&default_field_info_handler_class_factory,                     /* _field_real_euler_angles3d */
	&default_field_info_handler_class_factory,                     /* _field_real_plane2d */
	&default_field_info_handler_class_factory,                     /* _field_real_plane3d */
	&field_color_dialog_handler_class_factory,                     /* _field_real_rgb_color */
	&field_color_dialog_handler_class_factory,                     /* _field_real_argb_color */
	&field_color_dialog_handler_class_factory,                     /* _field_real_hsv_color */
	&field_color_dialog_handler_class_factory,                     /* _field_real_ahsv_color */
	&default_field_info_handler_class_factory,                     /* _field_short_integer_bounds */
	&default_field_info_handler_class_factory,                     /* _field_angle_bounds */
	&default_field_info_handler_class_factory,                     /* _field_real_bounds */
	&default_field_info_handler_class_factory,                     /* _field_real_fraction_bounds */
	&field_tag_reference_dialog_handler_class_factory,             /* _field_tag_reference */
	&field_block_dialog_handler_class_factory,                     /* _field_block */
	&default_field_info_handler_class_factory,                     /* _field_long_block_flags */
	&default_field_info_handler_class_factory,                     /* _field_word_block_flags */
	&default_field_info_handler_class_factory,                     /* _field_byte_block_flags */
	&field_block_index_dialog_handler_class_factory,               /* _field_char_block_index */
	&field_block_index_custom_search_dialog_handler_class_factory, /* _field_char_block_index_custom_search */
	&field_block_index_dialog_handler_class_factory,               /* _field_short_block_index */
	&field_block_index_custom_search_dialog_handler_class_factory, /* _field_short_block_index_custom_search */
	&field_block_index_dialog_handler_class_factory,               /* _field_long_block_index */
	&field_block_index_custom_search_dialog_handler_class_factory, /* _field_long_block_index_custom_search */
	&default_field_info_handler_class_factory,                     /* _field_data */
	&default_field_info_handler_class_factory,                     /* _field_vertex_buffer */
	&default_field_info_handler_class_factory,                     /* _field_array_start */
	&default_field_info_handler_class_factory,                     /* _field_array_end */
	&default_field_info_handler_class_factory,                     /* _field_pad */
	&default_field_info_handler_class_factory,                     /* _field_useless_pad */
	&default_field_info_handler_class_factory,                     /* _field_skip */
	&default_field_info_handler_class_factory,                     /* _field_explanation */
	&custom_field_class_factory,                                   /* _field_custom */
	&default_field_info_handler_class_factory,                     /* _field_struct */
	&default_field_info_handler_class_factory,                     /* _field_terminator */
};

/* ---------- code */

field_info_dialog_factory *get_field_class_factory(field_information const *field)
{
	field_info_dialog_factory *factory = NULL;

	if (custom_field_class_factory.can_handle_field(field))
	{
		factory = &custom_field_class_factory;
	}
	else
	{
		factory = field_class_factory[field->field->type];
	}

	return factory;
}
