/* ---------- headers */

#define _ATL_USE_DDX_FLOAT
#include "stdafx.h"
#include "property_field_defs.h"
#include "editor.h"
#include "resource.h"
#include "architect/h2alang/h2alang.h"
#include "math/real_math.h"
#include "tag_files/tag_field_values.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\property_field_defs.cpp"

/* In two steps: the text of the assertion contains the number of the control, not its name. */
#define assert_control_present(line, window, control_id) assert_control_present_expanded(line, window, control_id)
#define assert_control_present_expanded(line, window, control_id) match_vassert(THIS_FILE, line, ::GetDlgItem(window, control_id), #control_id " not present in dialog")

#define MAXIMUM_CONTROL_TEXT_LENGTH 260

/* ---------- globals */

static real const k_radians_to_degrees = 57.29578f;

/* ---------- types */

struct angle_bounds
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
		CWindow ctrl(::GetDlgItem(window, control_id));

		if (parent_win)
		{
			if (address)
			{
				if (editor_globals.hexadecimal_integers)
				{
					CString hex_string;

					hex_string.Format(_T("%x"), *(T *)address);
					parent_win.DDX_Text(control_id, hex_string, 0, save);
					if (save)
					{
						TCHAR *end;

						*(T *)address = (T)_tcstol(hex_string, &end, 16);
					}
				}
				else
				{
					parent_win.DDX_Int(control_id, *(T *)address, TRUE, save);
				}
			}
			else
			{
				parent_win.DDX_Text(control_id, _T(""), 32, save);
			}
		}
	}
};

template<typename T> struct field_exchange_traits
{
	static void field_numeric_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
	{
		T *data = (T *)address;

		assert_control_present(191, window, field_IDC<T>::val);
		field_traits<T>::handler(data ? address : NULL, save, field, window, field_IDC<T>::val);
	}
};

/* ---------- code */

inline void field_short_handler(void *address, bool save, tag_field const *field, HWND window, int control_id)
{
	field_traits<short>::handler(address, save, field, window, control_id);
}

/* nothing uses it; the name is made up */
void field_pad_handler(void *address, bool save, tag_field const *field, HWND window, int control_id)
{
}

void field_real_handler(void *address, bool save, tag_field const *field, HWND window, int control_id)
{
	CDialogHelper parent_win(window);
	CWindow ctrl(::GetDlgItem(window, control_id));

	if (parent_win)
	{
		TCHAR value_in_field[MAXIMUM_CONTROL_TEXT_LENGTH + 1];
		double d;

		::GetDlgItemText(window, control_id, value_in_field, MAXIMUM_CONTROL_TEXT_LENGTH);
		d = 0.0;
		if (!_tcsicmp(_T(""), value_in_field) || !CDialogHelper::_AtlSimpleFloatParse(value_in_field, d))
		{
			_stprintf_s(value_in_field, MAXIMUM_CONTROL_TEXT_LENGTH, _T("%.6f"), *(real *)address);
			::SetDlgItemText(window, control_id, value_in_field);
		}
		else if (*(real *)address == 0.0f && value_in_field == NULL)
		{
			_stprintf_s(value_in_field, MAXIMUM_CONTROL_TEXT_LENGTH, _T("%.1f"), *(real *)address);
			::SetDlgItemText(window, control_id, value_in_field);
		}
		else if (address && _tcsicmp(_T(""), value_in_field))
		{
			parent_win.DDX_Float(control_id, *(real *)address, save);
		}
		else
		{
			parent_win.DDX_Text(control_id, _T(""), 32, save);
		}
	}
}

void field_angle_handler(void *address, bool save, tag_field const *field, HWND window, int control_id)
{
	TCHAR value_in_field[MAXIMUM_CONTROL_TEXT_LENGTH + 1];

	::GetDlgItemText(window, control_id, value_in_field, MAXIMUM_CONTROL_TEXT_LENGTH);
	if (!_tcsicmp(_T(""), value_in_field))
	{
		_stprintf_s(value_in_field, MAXIMUM_CONTROL_TEXT_LENGTH, _T("%.4f"), *(real *)address * k_radians_to_degrees);
		::SetDlgItemText(window, control_id, value_in_field);
	}
	else if (save)
	{
		if (*(real *)address == 0.0f)
		{
			*(real *)address = 0.0f;
		}
		field_real_handler(address, save, field, window, control_id);
		if (address)
		{
			*(real *)address *= k_degrees_to_radians;
		}
	}
	else if (address)
	{
		real temp = *(real *)address * k_radians_to_degrees;

		if (temp == 0.0f)
		{
			temp = 0.0f;
		}
		field_real_handler(&temp, save, field, window, control_id);
	}
	else
	{
		field_real_handler(address, save, field, window, control_id);
	}
}

void field_string_handler(void *address, bool save, tag_field const *field, HWND window, int control_id)
{
	CDialogHelper parent_win(window);
	CWindow ctrl(::GetDlgItem(window, control_id));

	if (parent_win)
	{
		long string_size = tag_field_max_string_size(field);

		if (address)
		{
			CStringA tag_stringA;
			CString tag_string;

			tag_field_get_string(field, address, tag_stringA.GetBuffer(string_size + 1), string_size);
			tag_stringA.ReleaseBuffer();
			tag_string = c_string_converter(tag_stringA).get_wide();
			parent_win.DDX_Text(control_id, tag_string, string_size + 1, save);
			if (save)
			{
				tag_field_set_string(field, address, c_string_converter(tag_string).get_utf8());
			}
		}
		else
		{
			parent_win.DDX_Text(control_id, _T(""), string_size + 1, save);
		}
	}
}

void field_pad_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
}

void field_string_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	match_line_base(178);
	char *string = (char *)address;

	assert_control_present(__LINE__Var + 2, window, IDC_STRING);
	field_string_handler(string ? address : NULL, save, field, window, IDC_STRING);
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
	match_line_base(226);

	if (address)
	{
		bool valid = true;
		real temp_real_data = tag_field_get_real(field, address, 0);

		assert_control_present(__LINE__Var + 6, window, IDC_REAL);
		field_real_handler(valid ? &temp_real_data : NULL, save, field, window, IDC_REAL);
		if (save)
		{
			tag_field_set_real(field, address, 0, temp_real_data);
		}
	}
}

void field_real_fraction_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	match_line_base(242);
	bool valid = true;
	real data_actual = address ? *(real *)address : 0.0f;

	assert_control_present(__LINE__Var + 4, window, IDC_REAL_FRACTION);
	field_real_handler(valid ? &data_actual : NULL, save, field, window, IDC_REAL_FRACTION);
	if (save && address && IN_RANGE(data_actual, 0.0f, 1.0f))
	{
		*(real *)address = data_actual;
	}
}

void field_angle_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	match_line_base(257);
	real *angle = (real *)address;

	assert_control_present(__LINE__Var + 2, window, IDC_ANGLE);
	field_angle_handler(angle ? address : NULL, save, field, window, IDC_ANGLE);
}

void field_point2d_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	match_line_base(268);
	point2d *point = (point2d *)address;

	assert_control_present(__LINE__Var + 2, window, IDC_POINT2D_X);
	field_short_handler(point ? &point->x : NULL, save, field, window, IDC_POINT2D_X);
	assert_control_present(__LINE__Var + 3, window, IDC_POINT2D_Y);
	field_short_handler(point ? &point->y : NULL, save, field, window, IDC_POINT2D_Y);
}

void field_rectangle2d_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	match_line_base(275);
	rectangle2d *rectangle = (rectangle2d *)address;

	assert_control_present(__LINE__Var + 2, window, IDC_RECTANGLE2D_Y0);
	field_short_handler(rectangle ? &rectangle->y0 : NULL, save, field, window, IDC_RECTANGLE2D_Y0);
	assert_control_present(__LINE__Var + 3, window, IDC_RECTANGLE2D_X0);
	field_short_handler(rectangle ? &rectangle->x0 : NULL, save, field, window, IDC_RECTANGLE2D_X0);
	assert_control_present(__LINE__Var + 4, window, IDC_RECTANGLE2D_Y1);
	field_short_handler(rectangle ? &rectangle->y1 : NULL, save, field, window, IDC_RECTANGLE2D_Y1);
	assert_control_present(__LINE__Var + 5, window, IDC_RECTANGLE2D_X1);
	field_short_handler(rectangle ? &rectangle->x1 : NULL, save, field, window, IDC_RECTANGLE2D_X1);
}

void field_real_point2d_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	match_line_base(284);
	real_point2d *point = (real_point2d *)address;

	assert_control_present(__LINE__Var + 2, window, IDC_REAL_POINT2D_X);
	field_real_handler(point ? &point->x : NULL, save, field, window, IDC_REAL_POINT2D_X);
	assert_control_present(__LINE__Var + 3, window, IDC_REAL_POINT2D_Y);
	field_real_handler(point ? &point->y : NULL, save, field, window, IDC_REAL_POINT2D_Y);
}

void field_real_point3d_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	match_line_base(291);
	real_point3d *point = (real_point3d *)address;

	assert_control_present(__LINE__Var + 2, window, IDC_REAL_POINT3D_X);
	field_real_handler(point ? &point->x : NULL, save, field, window, IDC_REAL_POINT3D_X);
	assert_control_present(__LINE__Var + 3, window, IDC_REAL_POINT3D_Y);
	field_real_handler(point ? &point->y : NULL, save, field, window, IDC_REAL_POINT3D_Y);
	assert_control_present(__LINE__Var + 4, window, IDC_REAL_POINT3D_Z);
	field_real_handler(point ? &point->z : NULL, save, field, window, IDC_REAL_POINT3D_Z);
}

void field_real_vector2d_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	match_line_base(299);
	real_vector2d *vector = (real_vector2d *)address;

	assert_control_present(__LINE__Var + 2, window, IDC_REAL_VECTOR2D_I);
	field_real_handler(vector ? &vector->i : NULL, save, field, window, IDC_REAL_VECTOR2D_I);
	assert_control_present(__LINE__Var + 3, window, IDC_REAL_VECTOR2D_J);
	field_real_handler(vector ? &vector->j : NULL, save, field, window, IDC_REAL_VECTOR2D_J);
}

void field_real_vector3d_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	match_line_base(306);
	real_vector3d *vector = (real_vector3d *)address;

	assert_control_present(__LINE__Var + 2, window, IDC_REAL_VECTOR3D_I);
	field_real_handler(vector ? &vector->i : NULL, save, field, window, IDC_REAL_VECTOR3D_I);
	assert_control_present(__LINE__Var + 3, window, IDC_REAL_VECTOR3D_J);
	field_real_handler(vector ? &vector->j : NULL, save, field, window, IDC_REAL_VECTOR3D_J);
	assert_control_present(__LINE__Var + 4, window, IDC_REAL_VECTOR3D_K);
	field_real_handler(vector ? &vector->k : NULL, save, field, window, IDC_REAL_VECTOR3D_K);
}

void field_real_euler_angles2d_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	match_line_base(314);
	real_euler_angles2d *angles = (real_euler_angles2d *)address;

	assert_control_present(__LINE__Var + 2, window, IDC_EULER_ANGLES2D_YAW);
	field_angle_handler(angles ? &angles->yaw : NULL, save, field, window, IDC_EULER_ANGLES2D_YAW);
	assert_control_present(__LINE__Var + 3, window, IDC_EULER_ANGLES2D_PITCH);
	field_angle_handler(angles ? &angles->pitch : NULL, save, field, window, IDC_EULER_ANGLES2D_PITCH);
}

void field_real_euler_angles3d_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	match_line_base(321);
	real_euler_angles3d *angles = (real_euler_angles3d *)address;

	assert_control_present(__LINE__Var + 2, window, IDC_YAW);
	field_angle_handler(angles ? &angles->yaw : NULL, save, field, window, IDC_YAW);
	assert_control_present(__LINE__Var + 3, window, IDC_PITCH);
	field_angle_handler(angles ? &angles->pitch : NULL, save, field, window, IDC_PITCH);
	assert_control_present(__LINE__Var + 4, window, IDC_ROLL);
	field_angle_handler(angles ? &angles->roll : NULL, save, field, window, IDC_ROLL);
}

void field_angle_bounds_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	match_line_base(329);
	angle_bounds *bounds = (angle_bounds *)address;

	assert_control_present(__LINE__Var + 2, window, IDC_ANGLE_LOWER_BOUND);
	field_angle_handler(bounds ? &bounds->lower : NULL, save, field, window, IDC_ANGLE_LOWER_BOUND);
	assert_control_present(__LINE__Var + 3, window, IDC_ANGLE_UPPER_BOUND);
	field_angle_handler(bounds ? &bounds->upper : NULL, save, field, window, IDC_ANGLE_UPPER_BOUND);
}

void field_real_bounds_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	match_line_base(336);

	if (address)
	{
		bool valid = address != NULL;
		real lower_bound = tag_field_get_real(field, address, 0);
		real upper_bound = tag_field_get_real(field, address, 1);

		assert_control_present(__LINE__Var + 8, window, IDC_REAL_LOWER_BOUND);
		field_real_handler(valid ? &lower_bound : NULL, save, field, window, IDC_REAL_LOWER_BOUND);
		assert_control_present(__LINE__Var + 9, window, IDC_REAL_UPPER_BOUND);
		field_real_handler(valid ? &upper_bound : NULL, save, field, window, IDC_REAL_UPPER_BOUND);
		if (save)
		{
			tag_field_set_real(field, address, 0, lower_bound);
			tag_field_set_real(field, address, 1, upper_bound);
		}
	}
}

void field_real_fraction_bounds_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	match_line_base(356);
	real data[2];

	data[0] = address ? ((real *)address)[0] : 0.0f;
	data[1] = address ? ((real *)address)[1] : 0.0f;

	assert_control_present(__LINE__Var + 2, window, IDC_REAL_FRACTION_LOWER_BOUND);
	field_real_handler(data ? &data[0] : NULL, save, field, window, IDC_REAL_FRACTION_LOWER_BOUND);
	assert_control_present(__LINE__Var + 3, window, IDC_REAL_FRACTION_UPPER_BOUND);
	field_real_handler(data ? &data[1] : NULL, save, field, window, IDC_REAL_FRACTION_UPPER_BOUND);
	if (address && IN_RANGE(data[0], 0.0f, 1.0f) && IN_RANGE(data[1], 0.0f, 1.0f))
	{
		((real *)address)[0] = data[0];
		((real *)address)[1] = data[1];
	}
}

void field_short_integer_bounds_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	match_line_base(371);
	short_bounds *bounds = (short_bounds *)address;

	assert_control_present(__LINE__Var + 2, window, IDC_SHORT_INTEGER_LOWER_BOUND);
	field_short_handler(bounds ? &bounds->lower : NULL, save, field, window, IDC_SHORT_INTEGER_LOWER_BOUND);
	assert_control_present(__LINE__Var + 3, window, IDC_SHORT_INTEGER_UPPER_BOUND);
	field_short_handler(bounds ? &bounds->upper : NULL, save, field, window, IDC_SHORT_INTEGER_UPPER_BOUND);
}
