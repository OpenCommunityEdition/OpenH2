/* ---------- headers */

#include "stdafx.h"
#include "sapien/tag_resource.h"

#include "sapien/resource.h"
#include "tag_files/tag_groups.h"

/* ---------- globals */

/* The dialog template of a field in the property view, for each type of field. */
int const field_dialog_id[NUMBER_OF_TAG_FIELD_TYPES] =
{
	IDD_STRING,               /* _field_string */
	IDD_STRING,               /* _field_long_string */
	IDD_STRING,               /* _field_string_id */
	IDD_STRING,               /* _field_old_string_id */
	IDD_CHAR_INTEGER,         /* _field_char_integer */
	IDD_SHORT_INTEGER,        /* _field_short_integer */
	IDD_LONG_INTEGER,         /* _field_long_integer */
	IDD_ANGLE,                /* _field_angle */
	IDD_TAG,                  /* _field_tag */
	IDD_ENUM,                 /* _field_enum */
	IDD_FLAGS,                /* _field_long_flags */
	IDD_FLAGS,                /* _field_word_flags */
	IDD_FLAGS,                /* _field_byte_flags */
	IDD_POINT2D,              /* _field_point2d */
	IDD_RECTANGLE2D,          /* _field_rectangle2d */
	IDD_RGB_COLOR,            /* _field_rgb_color */
	IDD_RGB_COLOR,            /* _field_argb_color */
	IDD_REAL,                 /* _field_real */
	IDD_REAL_FRACTION,        /* _field_real_fraction */
	IDD_REAL_POINT2D,         /* _field_real_point2d */
	IDD_REAL_POINT3D,         /* _field_real_point3d */
	IDD_REAL_VECTOR2D,        /* _field_real_vector2d */
	IDD_REAL_VECTOR3D,        /* _field_real_vector3d */
	IDD_REAL_QUATERNION,      /* _field_real_quaternion */
	IDD_REAL_EULER_ANGLES2D,  /* _field_real_euler_angles2d */
	IDD_REAL_EULER_ANGLES3D,  /* _field_real_euler_angles3d */
	IDD_REAL_PLANE2D,         /* _field_real_plane2d */
	IDD_REAL_PLANE3D,         /* _field_real_plane3d */
	IDD_RGB_COLOR,            /* _field_real_rgb_color */
	IDD_RGB_COLOR,            /* _field_real_argb_color */
	IDD_RGB_COLOR,            /* _field_real_hsv_color */
	IDD_RGB_COLOR,            /* _field_real_ahsv_color */
	IDD_SHORT_INTEGER_BOUNDS, /* _field_short_integer_bounds */
	IDD_ANGLE_BOUNDS,         /* _field_angle_bounds */
	IDD_REAL_BOUNDS,          /* _field_real_bounds */
	IDD_REAL_FRACTION_BOUNDS, /* _field_real_fraction_bounds */
	IDD_TAG_REFERENCE,        /* _field_tag_reference */
	IDD_BLOCK,                /* _field_block */
	IDD_BLOCK_INDEX,          /* _field_short_block_index */
	IDD_BLOCK_INDEX,          /* _field_short_block_index_custom_search */
	IDD_BLOCK_INDEX,          /* _field_long_block_index */
	IDD_BLOCK_INDEX,          /* _field_long_block_index_custom_search */
	IDD_DATA,                 /* _field_data */
	IDD_EMPTY,                /* _field_vertex_buffer */
	IDD_EMPTY,                /* _field_array_start */
	IDD_EMPTY,                /* _field_array_end */
	IDD_EMPTY,                /* _field_pad */
	IDD_EMPTY,                /* _field_useless_pad */
	IDD_EMPTY,                /* _field_skip */
	IDD_EXPLANATION,          /* _field_explanation */
	IDD_EMPTY,                /* _field_custom */
	IDD_EMPTY,                /* _field_struct */
	IDD_EMPTY,                /* _field_terminator */
};
