/* ---------- headers */

#include "stdafx.h"
#include "guerilla/field_dialog_list.h"
#include "guerilla/angle_dialog.h"
#include "guerilla/angle_bounds_dialog.h"
#include "guerilla/block_dialog.h"
#include "guerilla/block_index_dialog.h"
#include "guerilla/char_integer_dialog.h"
#include "guerilla/color_dialog.h"
#include "guerilla/data_dialog.h"
#include "guerilla/enum_dialog.h"
#include "guerilla/explanation_dialog.h"
#include "guerilla/flags_dialog.h"
#include "guerilla/long_integer_dialog.h"
#include "guerilla/long_string_dialog.h"
#include "guerilla/old_string_id_dialog.h"
#include "guerilla/point2d_dialog.h"
#include "guerilla/real_dialog.h"
#include "guerilla/real_bounds_dialog.h"
#include "guerilla/real_euler_angles2d_dialog.h"
#include "guerilla/real_euler_angles3d_dialog.h"
#include "guerilla/real_fraction_dialog.h"
#include "guerilla/real_fraction_bounds_dialog.h"
#include "guerilla/real_plane2d_dialog.h"
#include "guerilla/real_plane3d_dialog.h"
#include "guerilla/real_point2d_dialog.h"
#include "guerilla/real_point3d_dialog.h"
#include "guerilla/real_quaternion_dialog.h"
#include "guerilla/real_vector2d_dialog.h"
#include "guerilla/real_vector3d_dialog.h"
#include "guerilla/rectangle2d_dialog.h"
#include "guerilla/short_integer_dialog.h"
#include "guerilla/short_integer_bounds_dialog.h"
#include "guerilla/string_dialog.h"
#include "guerilla/string_id_dialog.h"
#include "guerilla/tag_dialog.h"
#include "guerilla/tag_reference_dialog.h"

/* ---------- globals */

CRuntimeClass* field_dialogs[NUMBER_OF_TAG_FIELD_TYPES] =
{
	RUNTIME_CLASS(string_dialog),
	RUNTIME_CLASS(long_string_dialog),
	RUNTIME_CLASS(string_id_dialog),
	RUNTIME_CLASS(old_string_id_dialog),
	RUNTIME_CLASS(char_integer_dialog),
	RUNTIME_CLASS(short_integer_dialog),
	RUNTIME_CLASS(long_integer_dialog),
	RUNTIME_CLASS(angle_dialog),
	RUNTIME_CLASS(tag_dialog),
	RUNTIME_CLASS(enum_dialog),
	RUNTIME_CLASS(flags_dialog),
	RUNTIME_CLASS(flags_dialog),
	RUNTIME_CLASS(flags_dialog),
	RUNTIME_CLASS(point2d_dialog),
	RUNTIME_CLASS(rectangle2d_dialog),
	RUNTIME_CLASS(color_dialog),
	RUNTIME_CLASS(color_dialog),
	RUNTIME_CLASS(real_dialog),
	RUNTIME_CLASS(real_fraction_dialog),
	RUNTIME_CLASS(real_point2d_dialog),
	RUNTIME_CLASS(real_point3d_dialog),
	RUNTIME_CLASS(real_vector2d_dialog),
	RUNTIME_CLASS(real_vector3d_dialog),
	RUNTIME_CLASS(real_quaternion_dialog),
	RUNTIME_CLASS(real_euler_angles2d_dialog),
	RUNTIME_CLASS(real_euler_angles3d_dialog),
	RUNTIME_CLASS(real_plane2d_dialog),
	RUNTIME_CLASS(real_plane3d_dialog),
	RUNTIME_CLASS(color_dialog),
	RUNTIME_CLASS(color_dialog),
	RUNTIME_CLASS(color_dialog),
	RUNTIME_CLASS(color_dialog),
	RUNTIME_CLASS(short_integer_bounds_dialog),
	RUNTIME_CLASS(angle_bounds_dialog),
	RUNTIME_CLASS(real_bounds_dialog),
	RUNTIME_CLASS(real_fraction_bounds_dialog),
	RUNTIME_CLASS(tag_reference_dialog),
	RUNTIME_CLASS(block_dialog),
	RUNTIME_CLASS(block_index_dialog),
	RUNTIME_CLASS(block_index_dialog),
	RUNTIME_CLASS(block_index_dialog),
	RUNTIME_CLASS(block_index_dialog),
	RUNTIME_CLASS(data_dialog),
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	RUNTIME_CLASS(explanation_dialog),
	NULL,
	NULL,
	NULL
};

const char* field_dialog_names[NUMBER_OF_TAG_FIELD_TYPES] =
{
	"IDD_STRING",
	"IDD_STRING",
	"IDD_STRING",
	"IDD_STRING",
	"IDD_CHAR_INTEGER",
	"IDD_SHORT_INTEGER",
	"IDD_LONG_INTEGER",
	"IDD_ANGLE",
	"IDD_TAG",
	"IDD_ENUM",
	"IDD_FLAGS",
	"IDD_FLAGS",
	"IDD_FLAGS",
	"IDD_POINT2D",
	"IDD_RECTANGLE2D",
	"IDD_COLOR",
	"IDD_COLOR",
	"IDD_REAL",
	"IDD_REAL_FRACTION",
	"IDD_REAL_POINT2D",
	"IDD_REAL_POINT3D",
	"IDD_REAL_VECTOR2D",
	"IDD_REAL_VECTOR3D",
	"IDD_REAL_QUATERNION",
	"IDD_REAL_EULER_ANGLES2D",
	"IDD_REAL_EULER_ANGLES3D",
	"IDD_REAL_PLANE2D",
	"IDD_REAL_PLANE3D",
	"IDD_COLOR",
	"IDD_COLOR",
	"IDD_COLOR",
	"IDD_COLOR",
	"IDD_SHORT_BOUNDS",
	"IDD_ANGLE_BOUNDS",
	"IDD_REAL_BOUNDS",
	"IDD_FRACTION_BOUNDS",
	"IDD_TAG_REFERENCE",
	"IDD_BLOCK",
	"IDD_BLOCK_INDEX",
	"IDD_BLOCK_INDEX",
	"IDD_BLOCK_INDEX",
	"IDD_BLOCK_INDEX",
	"IDD_DATA",
	"NONE",
	"NONE",
	"NONE",
	"IDD_PAD",
	"NONE",
	"NONE",
	"IDD_EXPLANATION",
	"NONE",
	"NONE",
	"NONE"
};
