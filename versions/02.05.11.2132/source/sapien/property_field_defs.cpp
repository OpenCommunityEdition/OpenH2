/* ---------- headers */

#define _ATL_USE_DDX_FLOAT
#include "stdafx.h"
#include "property_field_defs.h"
#include "resource.h"
#include "math/real_math.h"
#include "tag_files/tag_field_values.h"

/* ---------- constants */

#define THIS_FILE "property_field_defs.cpp"

/* In two steps: the text of the assertion contains the number of the control, not its name. */
#define assert_control_present(line, window, control_id) assert_control_present_expanded(line, window, control_id)
#define assert_control_present_expanded(line, window, control_id) match_vassert(THIS_FILE, line, ::GetDlgItem(window, control_id), #control_id " not present in dialog")

#define DEGREES_TO_RADIANS 0.017453292f
#define RADIANS_TO_DEGREES 57.29578f

/* ---------- types */

struct angle_bounds
{
	real lower;
	real upper;
};

struct real_bounds
{
	real lower;
	real upper;
};

struct short_bounds
{
	short lower;
	short upper;
};

class CDialogHelper : public CWindow, public CWinDataExchange<CDialogHelper>
{
public:
	CDialogHelper(HWND window) :
		CWindow(window)
	{
	}
};

template<typename T> struct field_IDC;

template<> struct field_IDC<char>
{
	enum { val = IDC_CHAR_INTEGER };
};

template<> struct field_IDC<short>
{
	enum { val = IDC_SHORT_INTEGER };
};

template<> struct field_IDC<long>
{
	enum { val = IDC_LONG_INTEGER };
};

template<typename T> struct field_traits
{
	static void handler(void *address, bool save, tag_field const *field, HWND window, int control_id)
	{
		CDialogHelper parent_win(window);

		parent_win.GetDlgItem(control_id);
		if (window)
		{
			if (address)
			{
				parent_win.DDX_Int(control_id, *(T *)address, TRUE, save);
			}
			else
			{
				parent_win.DDX_Text(control_id, (char *)NULL, 32, save);
			}
		}
	}
};

template<typename T> struct field_exchange_traits
{
	static void field_numeric_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
	{
		assert_control_present(141, window, field_IDC<T>::val);
		field_traits<T>::handler(address, save, field, window, field_IDC<T>::val);
	}
};

/* ---------- prototypes */

long tag_field_max_string_size(tag_field const *field);

/* ---------- code */

void field_real_handler(void *address, bool save, tag_field const *field, HWND window, int control_id)
{
	CDialogHelper parent_win(window);

	parent_win.GetDlgItem(control_id);
	if (window)
	{
		if (address)
		{
			parent_win.DDX_Float(control_id, *(real *)address, save);
		}
		else
		{
			parent_win.DDX_Text(control_id, (char *)NULL, 32, save);
		}
	}
}

void field_angle_handler(void *address, bool save, tag_field const *field, HWND window, int control_id)
{
	if (save)
	{
		field_real_handler(address, save, field, window, control_id);
		if (address)
		{
			*(real *)address *= DEGREES_TO_RADIANS;
		}
	}
	else if (address)
	{
		real degrees = *(real *)address * RADIANS_TO_DEGREES;

		field_real_handler(&degrees, false, field, window, control_id);
	}
	else
	{
		field_real_handler(address, save, field, window, control_id);
	}
}

void field_string_handler(void *address, bool save, tag_field const *field, HWND window, int control_id)
{
	CDialogHelper parent_win(window);

	parent_win.GetDlgItem(control_id);
	if (window)
	{
		CString tag_string;
		long string_size = tag_field_max_string_size(field);

		tag_field_get_string(field, address, tag_string.GetBuffer(string_size + 1), string_size, true);
		tag_string.ReleaseBuffer();
		parent_win.DDX_Text(control_id, tag_string, string_size + 1, save);
		if (save)
		{
			tag_field_set_string(field, address, tag_string, true);
		}
	}
}

void field_string_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	assert_control_present(130, window, IDC_STRING);
	field_string_handler(address, save, field, window, IDC_STRING);
}

void field_char_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	field_exchange_traits<char>::field_numeric_exchange(save, field, address, window, message, wparam, lparam);
}

void field_short_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	field_exchange_traits<short>::field_numeric_exchange(save, field, address, window, message, wparam, lparam);
}

void field_long_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	field_exchange_traits<long>::field_numeric_exchange(save, field, address, window, message, wparam, lparam);
}

void field_real_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	if (address)
	{
		real temp_real_data = tag_field_get_real(field, address, 0, true);

		assert_control_present(182, window, IDC_REAL);
		field_real_handler(&temp_real_data, save, field, window, IDC_REAL);
		if (save)
		{
			tag_field_set_real(field, address, 0, temp_real_data, true);
		}
	}
}

void field_real_fraction_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	real data_actual;

	if (address)
	{
		data_actual = *(real *)address;
	}
	else
	{
		data_actual = 0.0f;
	}

	assert_control_present(196, window, IDC_REAL_FRACTION);
	field_real_handler(&data_actual, save, field, window, IDC_REAL_FRACTION);
	if (save && address && IN_RANGE(data_actual, 0.0f, 1.0f))
	{
		*(real *)address = data_actual;
	}
}

void field_angle_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	assert_control_present(209, window, IDC_ANGLE);
	field_angle_handler(address, save, field, window, IDC_ANGLE);
}

void field_pad_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
}

void field_point2d_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	point2d *point = (point2d *)address;

	assert_control_present(220, window, IDC_POINT2D_X);
	field_traits<short>::handler(point ? &point->x : NULL, save, field, window, IDC_POINT2D_X);
	assert_control_present(221, window, IDC_POINT2D_Y);
	field_traits<short>::handler(point ? &point->y : NULL, save, field, window, IDC_POINT2D_Y);
}

void field_rectangle2d_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	rectangle2d *rectangle = (rectangle2d *)address;

	assert_control_present(227, window, IDC_RECTANGLE2D_Y0);
	field_traits<short>::handler(rectangle ? &rectangle->y0 : NULL, save, field, window, IDC_RECTANGLE2D_Y0);
	assert_control_present(228, window, IDC_RECTANGLE2D_X0);
	field_traits<short>::handler(rectangle ? &rectangle->x0 : NULL, save, field, window, IDC_RECTANGLE2D_X0);
	assert_control_present(229, window, IDC_RECTANGLE2D_Y1);
	field_traits<short>::handler(rectangle ? &rectangle->y1 : NULL, save, field, window, IDC_RECTANGLE2D_Y1);
	assert_control_present(230, window, IDC_RECTANGLE2D_X1);
	field_traits<short>::handler(rectangle ? &rectangle->x1 : NULL, save, field, window, IDC_RECTANGLE2D_X1);
}

void field_real_point2d_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	real_point2d *point = (real_point2d *)address;

	assert_control_present(236, window, IDC_REAL_POINT2D_X);
	field_real_handler(point ? &point->x : NULL, save, field, window, IDC_REAL_POINT2D_X);
	assert_control_present(237, window, IDC_REAL_POINT2D_Y);
	field_real_handler(point ? &point->y : NULL, save, field, window, IDC_REAL_POINT2D_Y);
}

void field_real_point3d_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	real_point3d *point = (real_point3d *)address;

	assert_control_present(243, window, IDC_REAL_POINT3D_X);
	field_real_handler(point ? &point->x : NULL, save, field, window, IDC_REAL_POINT3D_X);
	assert_control_present(244, window, IDC_REAL_POINT3D_Y);
	field_real_handler(point ? &point->y : NULL, save, field, window, IDC_REAL_POINT3D_Y);
	assert_control_present(245, window, IDC_REAL_POINT3D_Z);
	field_real_handler(point ? &point->z : NULL, save, field, window, IDC_REAL_POINT3D_Z);
}

void field_real_vector2d_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	real_vector2d *vector = (real_vector2d *)address;

	assert_control_present(251, window, IDC_REAL_VECTOR2D_I);
	field_real_handler(vector ? &vector->i : NULL, save, field, window, IDC_REAL_VECTOR2D_I);
	assert_control_present(252, window, IDC_REAL_VECTOR2D_J);
	field_real_handler(vector ? &vector->j : NULL, save, field, window, IDC_REAL_VECTOR2D_J);
}

void field_real_vector3d_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	real_vector3d *vector = (real_vector3d *)address;

	assert_control_present(258, window, IDC_REAL_VECTOR3D_I);
	field_real_handler(vector ? &vector->i : NULL, save, field, window, IDC_REAL_VECTOR3D_I);
	assert_control_present(259, window, IDC_REAL_VECTOR3D_J);
	field_real_handler(vector ? &vector->j : NULL, save, field, window, IDC_REAL_VECTOR3D_J);
	assert_control_present(260, window, IDC_REAL_VECTOR3D_K);
	field_real_handler(vector ? &vector->k : NULL, save, field, window, IDC_REAL_VECTOR3D_K);
}

void field_real_euler_angles2d_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	real_euler_angles2d *angles = (real_euler_angles2d *)address;

	assert_control_present(266, window, IDC_EULER_ANGLES2D_YAW);
	field_angle_handler(angles ? &angles->yaw : NULL, save, field, window, IDC_EULER_ANGLES2D_YAW);
	assert_control_present(267, window, IDC_EULER_ANGLES2D_PITCH);
	field_angle_handler(angles ? &angles->pitch : NULL, save, field, window, IDC_EULER_ANGLES2D_PITCH);
}

void field_real_euler_angles3d_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	real_euler_angles3d *angles = (real_euler_angles3d *)address;

	assert_control_present(273, window, IDC_YAW);
	field_angle_handler(angles ? &angles->yaw : NULL, save, field, window, IDC_YAW);
	assert_control_present(274, window, IDC_PITCH);
	field_angle_handler(angles ? &angles->pitch : NULL, save, field, window, IDC_PITCH);
	assert_control_present(275, window, IDC_ROLL);
	field_angle_handler(angles ? &angles->roll : NULL, save, field, window, IDC_ROLL);
}

void field_angle_bounds_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	angle_bounds *bounds = (angle_bounds *)address;

	assert_control_present(281, window, IDC_ANGLE_LOWER_BOUND);
	field_angle_handler(bounds ? &bounds->lower : NULL, save, field, window, IDC_ANGLE_LOWER_BOUND);
	assert_control_present(282, window, IDC_ANGLE_UPPER_BOUND);
	field_angle_handler(bounds ? &bounds->upper : NULL, save, field, window, IDC_ANGLE_UPPER_BOUND);
}

void field_real_bounds_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	if (address)
	{
		/* Both values are the first one of the field, and the flag has no value, in the original, too. */
		real lower_bound = tag_field_get_real(field, address, 0, true);
		real upper_bound = tag_field_get_real(field, address, 0, true);
		bool valid;

		assert_control_present(294, window, IDC_REAL_LOWER_BOUND);
		field_real_handler(valid ? &lower_bound : NULL, save, field, window, IDC_REAL_LOWER_BOUND);
		assert_control_present(295, window, IDC_REAL_UPPER_BOUND);
		field_real_handler(valid ? &upper_bound : NULL, save, field, window, IDC_REAL_UPPER_BOUND);
		if (save)
		{
			tag_field_set_real(field, address, 0, lower_bound, true);
			tag_field_set_real(field, address, 1, upper_bound, true);
		}
	}
}

void field_real_fraction_bounds_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	real_bounds *bounds = (real_bounds *)address;
	real_bounds data;

	if (bounds)
	{
		data = *bounds;
	}
	else
	{
		data.lower = 0.0f;
		data.upper = 0.0f;
	}

	assert_control_present(308, window, IDC_REAL_FRACTION_LOWER_BOUND);
	field_real_handler(&data.lower, save, field, window, IDC_REAL_FRACTION_LOWER_BOUND);
	assert_control_present(309, window, IDC_REAL_FRACTION_UPPER_BOUND);
	field_real_handler(&data.upper, save, field, window, IDC_REAL_FRACTION_UPPER_BOUND);
	if (bounds && IN_RANGE(data.lower, 0.0f, 1.0f) && IN_RANGE(data.upper, 0.0f, 1.0f))
	{
		/* The upper bound gets the value of the lower one, in the original, too. */
		bounds->lower = data.lower;
		bounds->upper = data.lower;
	}
}

void field_short_integer_bounds_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	short_bounds *bounds = (short_bounds *)address;

	assert_control_present(323, window, IDC_SHORT_INTEGER_LOWER_BOUND);
	field_real_handler(bounds ? &bounds->lower : NULL, save, field, window, IDC_SHORT_INTEGER_LOWER_BOUND);
	assert_control_present(324, window, IDC_SHORT_INTEGER_UPPER_BOUND);
	field_real_handler(bounds ? &bounds->upper : NULL, save, field, window, IDC_SHORT_INTEGER_UPPER_BOUND);
}
