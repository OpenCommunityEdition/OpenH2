/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
#include "tool/serialize.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <windows.h>

/* ---------- constants */

#define THIS_FILE ".\\serialize.cpp"

/* ---------- code */

void __cdecl c_serializer::report_error(char const *format, ...)
{
	char textbuf[k_serializer_value_length];
	va_list arguments;

	va_start(arguments, format);
	cvsnzprintf(textbuf, sizeof(textbuf), format, arguments);
	va_end(arguments);

	error(_error_silent, c_string_resource(2869).c_str(), textbuf);
	m_error_occurred = true;
}

void __cdecl c_serializer::report_error(wchar_t const *format, ...)
{
	wchar_t textbuf[k_serializer_value_length];
	va_list arguments;

	va_start(arguments, format);
	cvsnzprintf(textbuf, NUMBEROF(textbuf), format, arguments);
	va_end(arguments);

	error(_error_silent, c_string_converter(c_string_resource(2869).c_str()).get_wide(), textbuf);
	m_error_occurred = true;
}

void c_serializer::begin_block(wchar_t const *name)
{
	if (writing())
	{
		write_value(L"begin-block", name, NULL);
	}
	else
	{
		read_value(L"begin-block", name, NULL, 0);
	}

	m_block_level++;
}

void c_serializer::end_block(wchar_t const *name)
{
	m_block_level--;

	if (writing())
	{
		write_value(L"end-block", name, NULL);
	}
	else
	{
		read_value(L"end-block", name, NULL, 0);
	}
}

void c_serializer::serialize_string(wchar_t const *name, wchar_t *string, long string_length)
{
	match_assert(THIS_FILE, 96, name);
	match_assert(THIS_FILE, 97, string);
	match_assert(THIS_FILE, 98, string_length>0);

	if (writing())
	{
		write_value(L"string", name, string);
	}
	else
	{
		csstrnzcpy(string, L"", string_length);
		read_value(L"string", name, string, string_length);
	}
}

void c_serializer::serialize_bool(wchar_t const *name, bool *value)
{
	wchar_t textbuf[k_serializer_value_length];

	match_assert(THIS_FILE, 120, name);
	match_assert(THIS_FILE, 121, value);

	if (writing())
	{
		write_value(L"bool", name, *value ? L"true" : L"false");
	}
	else
	{
		*value = false;
		read_value(L"bool", name, textbuf, NUMBEROF(textbuf));

		if (!error_occurred())
		{
			if (!wcscmp(textbuf, L"true"))
			{
				*value = true;
			}
			else if (!wcscmp(textbuf, L"false"))
			{
				*value = false;
			}
			else
			{
				report_error(c_string_resource(3217).c_str(), c_string_converter(name).get_wide(), c_string_converter(textbuf).get_wide());
			}
		}
	}
}

void c_serializer::serialize_short(wchar_t const *name, short *value)
{
	wchar_t textbuf[k_serializer_value_length];

	match_assert(THIS_FILE, 159, name);
	match_assert(THIS_FILE, 160, value);

	if (writing())
	{
		write_value(L"short", name, csnzprintf(textbuf, NUMBEROF(textbuf), L"%d", *value));
	}
	else
	{
		*value = 0;
		read_value(L"short", name, textbuf, NUMBEROF(textbuf));

		if (!error_occurred())
		{
			if (swscanf_s(textbuf, L"%d", value) == 1)
			{
			}
			else
			{
				report_error(c_string_resource(3218).c_str(), c_string_converter(name).get_wide(), c_string_converter(textbuf).get_wide());
			}
		}
	}
}

void c_serializer::serialize_long(wchar_t const *name, long *value)
{
	wchar_t textbuf[k_serializer_value_length];

	match_assert(THIS_FILE, 194, name);
	match_assert(THIS_FILE, 195, value);

	if (writing())
	{
		write_value(L"long", name, csnzprintf(textbuf, NUMBEROF(textbuf), L"%d", *value));
	}
	else
	{
		*value = 0;
		read_value(L"long", name, textbuf, NUMBEROF(textbuf));

		if (!error_occurred())
		{
			if (swscanf_s(textbuf, L"%d", value) == 1)
			{
			}
			else
			{
				report_error(c_string_resource(3219).c_str(), c_string_converter(name).get_wide(), c_string_converter(textbuf).get_wide());
			}
		}
	}
}

void c_serializer::serialize_word(wchar_t const *name, word *value)
{
	wchar_t textbuf[k_serializer_value_length];

	match_assert(THIS_FILE, 229, name);
	match_assert(THIS_FILE, 230, value);

	if (writing())
	{
		write_value(L"word", name, csnzprintf(textbuf, NUMBEROF(textbuf), L"0x%04X", *value));
	}
	else
	{
		*value = 0;
		read_value(L"word", name, textbuf, NUMBEROF(textbuf));

		if (!error_occurred())
		{
			if (swscanf_s(textbuf, L"0x%04X", value) == 1)
			{
			}
			else
			{
				report_error(c_string_resource(3220).c_str(), c_string_converter(name).get_wide(), c_string_converter(textbuf).get_wide());
			}
		}
	}
}

void c_serializer::serialize_dword(wchar_t const *name, dword *value)
{
	wchar_t textbuf[k_serializer_value_length];

	match_assert(THIS_FILE, 264, name);
	match_assert(THIS_FILE, 265, value);

	if (writing())
	{
		write_value(L"dword", name, csnzprintf(textbuf, NUMBEROF(textbuf), L"0x%08X", *value));
	}
	else
	{
		*value = 0;
		read_value(L"dword", name, textbuf, NUMBEROF(textbuf));

		if (!error_occurred())
		{
			if (swscanf_s(textbuf, L"0x%08X", value) == 1)
			{
			}
			else
			{
				report_error(c_string_resource(3221).c_str(), c_string_converter(name).get_wide(), c_string_converter(textbuf).get_wide());
			}
		}
	}
}

/* The bits behind a real give back exactly the same number. */
void c_serializer::serialize_real(wchar_t const *name, real *value)
{
	wchar_t textbuf[k_serializer_value_length];

	match_assert(THIS_FILE, 299, name);
	match_assert(THIS_FILE, 300, value);

	if (writing())
	{
		write_value(L"real", name, csnzprintf(textbuf, NUMBEROF(textbuf), L"%.10f 0x%08X", *value, *(dword *)value));
	}
	else
	{
		*value = 0.f;
		read_value(L"real", name, textbuf, NUMBEROF(textbuf));

		if (!error_occurred())
		{
			real dummy_real;
			dword hex_value;

			if (swscanf_s(textbuf, L"%f 0x%X", &dummy_real, &hex_value) == 2)
			{
				*(dword *)value = hex_value;
			}
			else
			{
				report_error(c_string_resource(3222).c_str(), c_string_converter(name).get_wide(), c_string_converter(textbuf).get_wide());
			}
		}
	}
}

void c_serializer::serialize_real_point2d(wchar_t const *name, real_point2d *value)
{
	wchar_t textbuf[k_serializer_value_length];

	match_assert(THIS_FILE, 337, name);
	match_assert(THIS_FILE, 338, value);

	if (writing())
	{
		write_value(L"real_point2d", name, csnzprintf(textbuf, NUMBEROF(textbuf), L"%.10f %.10f 0x%08X 0x%08X",
			value->x, value->y,
			*(dword *)&value->x, *(dword *)&value->y));
	}
	else
	{
		csmemset(value, 0, sizeof(*value));
		read_value(L"real_point2d", name, textbuf, NUMBEROF(textbuf));

		if (!error_occurred())
		{
			real_point2d dummy_real_point2d;
			dword hex_values[2];

			if (swscanf_s(textbuf, L"%f %f 0x%X 0x%X",
				&dummy_real_point2d.x, &dummy_real_point2d.y,
				&hex_values[0], &hex_values[1]) == 4)
			{
				*(dword *)&value->x = hex_values[0];
				*(dword *)&value->y = hex_values[1];
			}
			else
			{
				report_error(c_string_resource(3223).c_str(), c_string_converter(name).get_wide(), c_string_converter(textbuf).get_wide());
			}
		}
	}
}

void c_serializer::serialize_real_point3d(wchar_t const *name, real_point3d *value)
{
	wchar_t textbuf[k_serializer_value_length];

	match_assert(THIS_FILE, 381, name);
	match_assert(THIS_FILE, 382, value);

	if (writing())
	{
		write_value(L"real_point3d", name, csnzprintf(textbuf, NUMBEROF(textbuf), L"%.10f %.10f %.10f 0x%08X 0x%08X 0x%08X",
			value->x, value->y, value->z,
			*(dword *)&value->x, *(dword *)&value->y, *(dword *)&value->z));
	}
	else
	{
		csmemset(value, 0, sizeof(*value));
		read_value(L"real_point3d", name, textbuf, NUMBEROF(textbuf));

		if (!error_occurred())
		{
			real_point3d dummy_real_point3d;
			dword hex_values[3];

			if (swscanf_s(textbuf, L"%f %f %f 0x%X 0x%X 0x%X",
				&dummy_real_point3d.x, &dummy_real_point3d.y, &dummy_real_point3d.z,
				&hex_values[0], &hex_values[1], &hex_values[2]) == 6)
			{
				*(dword *)&value->x = hex_values[0];
				*(dword *)&value->y = hex_values[1];
				*(dword *)&value->z = hex_values[2];
			}
			else
			{
				report_error(c_string_resource(3224).c_str(), c_string_converter(name).get_wide(), c_string_converter(textbuf).get_wide());
			}
		}
	}
}

void c_serializer::serialize_real_vector3d(wchar_t const *name, real_vector3d *value)
{
	wchar_t textbuf[k_serializer_value_length];

	match_assert(THIS_FILE, 426, name);
	match_assert(THIS_FILE, 427, value);

	if (writing())
	{
		write_value(L"real_vector3d", name, csnzprintf(textbuf, NUMBEROF(textbuf), L"%.10f %.10f %.10f 0x%08X 0x%08X 0x%08X",
			value->i, value->j, value->k,
			*(dword *)&value->i, *(dword *)&value->j, *(dword *)&value->k));
	}
	else
	{
		csmemset(value, 0, sizeof(*value));
		read_value(L"real_vector3d", name, textbuf, NUMBEROF(textbuf));

		if (!error_occurred())
		{
			real_vector3d dummy_real_vector3d;
			dword hex_values[3];

			if (swscanf_s(textbuf, L"%f %f %f 0x%X 0x%X 0x%X",
				&dummy_real_vector3d.i, &dummy_real_vector3d.j, &dummy_real_vector3d.k,
				&hex_values[0], &hex_values[1], &hex_values[2]) == 6)
			{
				*(dword *)&value->i = hex_values[0];
				*(dword *)&value->j = hex_values[1];
				*(dword *)&value->k = hex_values[2];
			}
			else
			{
				report_error(c_string_resource(3225).c_str(), c_string_converter(name).get_wide(), c_string_converter(textbuf).get_wide());
			}
		}
	}
}

void c_serializer::serialize_real_quaternion(wchar_t const *name, real_quaternion *value)
{
	wchar_t textbuf[k_serializer_value_length];

	match_assert(THIS_FILE, 471, name);
	match_assert(THIS_FILE, 472, value);

	if (writing())
	{
		write_value(L"real_quaternion", name, csnzprintf(textbuf, NUMBEROF(textbuf), L"%.10f %.10f %.10f %.10f 0x%08X 0x%08X 0x%08X 0x%08X",
			value->v.i, value->v.j, value->v.k, value->w,
			*(dword *)&value->v.i, *(dword *)&value->v.j, *(dword *)&value->v.k, *(dword *)&value->w));
	}
	else
	{
		csmemset(value, 0, sizeof(*value));
		read_value(L"real_quaternion", name, textbuf, NUMBEROF(textbuf));

		if (!error_occurred())
		{
			real_quaternion dummy_real_quaternion;
			dword hex_values[4];

			if (swscanf_s(textbuf, L"%f %f %f %f 0x%X 0x%X 0x%X 0x%X",
				&dummy_real_quaternion.v.i, &dummy_real_quaternion.v.j, &dummy_real_quaternion.v.k, &dummy_real_quaternion.w,
				&hex_values[0], &hex_values[1], &hex_values[2], &hex_values[3]) == 8)
			{
				*(dword *)&value->v.i = hex_values[0];
				*(dword *)&value->v.j = hex_values[1];
				*(dword *)&value->v.k = hex_values[2];
				*(dword *)&value->w = hex_values[3];
			}
			else
			{
				report_error(c_string_resource(3226).c_str(), c_string_converter(name).get_wide(), c_string_converter(textbuf).get_wide());
			}
		}
	}
}

void c_serializer::serialize_real_rectangle3d(wchar_t const *name, real_rectangle3d *value)
{
	wchar_t textbuf[k_serializer_value_length];

	match_assert(THIS_FILE, 517, name);
	match_assert(THIS_FILE, 518, value);

	if (writing())
	{
		write_value(L"real_rectangle3d", name, csnzprintf(textbuf, NUMBEROF(textbuf), L"%.10f %.10f %.10f / %.10f %.10f %.10f 0x%08X 0x%08X 0x%08X / 0x%08X 0x%08X 0x%08X",
			value->x0, value->y0, value->z0, value->x1, value->y1, value->z1,
			*(dword *)&value->x0, *(dword *)&value->y0, *(dword *)&value->z0, *(dword *)&value->x1, *(dword *)&value->y1, *(dword *)&value->z1));
	}
	else
	{
		csmemset(value, 0, sizeof(*value));
		read_value(L"real_rectangle3d", name, textbuf, NUMBEROF(textbuf));

		if (!error_occurred())
		{
			real_rectangle3d dummy_real_rectangle3d;
			dword hex_values[6];

			if (swscanf_s(textbuf, L"%f %f %f / %f %f %f 0x%X 0x%X 0x%X / 0x%X 0x%X 0x%X",
				&dummy_real_rectangle3d.x0, &dummy_real_rectangle3d.y0, &dummy_real_rectangle3d.z0, &dummy_real_rectangle3d.x1, &dummy_real_rectangle3d.y1, &dummy_real_rectangle3d.z1,
				&hex_values[0], &hex_values[1], &hex_values[2], &hex_values[3], &hex_values[4], &hex_values[5]) == 12)
			{
				*(dword *)&value->x0 = hex_values[0];
				*(dword *)&value->y0 = hex_values[1];
				*(dword *)&value->z0 = hex_values[2];
				*(dword *)&value->x1 = hex_values[3];
				*(dword *)&value->y1 = hex_values[4];
				*(dword *)&value->z1 = hex_values[5];
			}
			else
			{
				report_error(c_string_resource(3227).c_str(), c_string_converter(name).get_wide(), c_string_converter(textbuf).get_wide());
			}
		}
	}
}

void c_serializer::serialize_real_plane3d(wchar_t const *name, real_plane3d *value)
{
	wchar_t textbuf[k_serializer_value_length];

	match_assert(THIS_FILE, 567, name);
	match_assert(THIS_FILE, 568, value);

	csnzprintf(textbuf, NUMBEROF(textbuf), L"plane3d %s", name);
	begin_block(textbuf);
	serialize_real_vector3d(L"normal", &value->n);
	serialize_real(L"distance", &value->d);
	end_block(textbuf);
}

void c_serializer::serialize_real_orientation(wchar_t const *name, real_orientation *value)
{
	wchar_t textbuf[k_serializer_value_length];

	match_assert(THIS_FILE, 587, name);
	match_assert(THIS_FILE, 588, value);

	csnzprintf(textbuf, NUMBEROF(textbuf), L"orientation %s", name);
	begin_block(textbuf);
	serialize_real_quaternion(L"rotation", &value->rotation);
	serialize_real_point3d(L"translation", &value->translation);
	serialize_real(L"scale", &value->scale);
	end_block(textbuf);
}

void c_serializer::serialize_real_matrix4x3(wchar_t const *name, real_matrix4x3 *value)
{
	wchar_t textbuf[k_serializer_value_length];

	match_assert(THIS_FILE, 608, name);
	match_assert(THIS_FILE, 609, value);

	csnzprintf(textbuf, NUMBEROF(textbuf), L"matrix4x3 %s", name);
	begin_block(textbuf);
	serialize_real(L"scale", &value->scale);
	serialize_real_vector3d(L"forward", &value->forward);
	serialize_real_vector3d(L"left", &value->left);
	serialize_real_vector3d(L"up", &value->up);
	serialize_real_point3d(L"position", &value->position);
	end_block(textbuf);
}

void c_serializer::serialize_file_reference(wchar_t const *name, s_file_reference *value)
{
	match_assert(THIS_FILE, 629, name);
	match_assert(THIS_FILE, 630, value);

	if (writing())
	{
		char path[k_maximum_filename_length];
		wchar_t path_wide[k_maximum_filename_length];

		file_reference_get_path(value, path);
		write_value(L"file_reference_type", name, file_is_directory(value) ? L"directory" : L"file");
		if (!MultiByteToWideChar(CP_UTF8, 0, path, -1, path_wide, NUMBEROF(path_wide)))
		{
			match_assert(THIS_FILE, 642, false);
		}
		write_value(L"file_reference_path", name, path_wide);
	}
	else
	{
		wchar_t path[k_maximum_filename_length];
		wchar_t typebuf[k_maximum_filename_length];

		csstrnzcpy(path, L"", NUMBEROF(path));
		read_value(L"file_reference_type", name, typebuf, NUMBEROF(typebuf));
		read_value(L"file_reference_path", name, path, NUMBEROF(path));

		if (!error_occurred())
		{
			char path_char[MAX_PATH];

			if (!WideCharToMultiByte(CP_UTF8, 0, path, -1, path_char, NUMBEROF(path_char), NULL, NULL))
			{
				match_assert(THIS_FILE, 660, false);
			}

			// both comparisons are the wrong way round, so a file reference never comes back as it was written
			if (wcscmp(typebuf, L"file"))
			{
				file_reference_create_from_path(value, path_char, false);
			}
			else if (wcscmp(typebuf, L"directory"))
			{
				file_reference_create_from_path(value, path_char, true);
			}
			else
			{
				report_error(c_string_resource(3228).c_str(), c_string_converter(name).get_wide(), c_string_converter(typebuf).get_wide());
			}
		}
	}
}

c_file_serializer::c_file_serializer(wchar_t const *name, s_file_reference const *file, long version, bool writing) :
	c_serializer(version, writing)
{
	match_assert(THIS_FILE, 688, name);
	match_assert(THIS_FILE, 689, file);

	csstrnzcpy(m_name, name, NUMBEROF(m_name));
	file_reference_copy(&m_file, file);
	m_file_open = false;
	m_file_data = NULL;
	m_file_size = 0;
}

c_file_serializer::~c_file_serializer(void)
{
}

void c_file_serializer::begin(void)
{
	if (writing())
	{
		unsigned long file_error;

		if (file_create(&m_file) && file_open(&m_file, FLAG(_permission_write_bit), &file_error))
		{
			time_t time_value;
			char date_string[32];

			if (time(&time_value))
			{
				ctime_s(date_string, sizeof(date_string), &time_value);
			}

			m_file_open = true;
			file_printf(&m_file, "; %s - serialized version %d at %s\n", m_name, get_version(), date_string);
		}
		else
		{
			char filename[k_maximum_filename_length];

			report_error(c_string_resource(3229).c_str(), c_string_converter(file_reference_get_fullpath(&m_file, filename)).get_wide());
		}
	}
	else
	{
		m_file_data = (wchar_t *)file_read_into_memory(&m_file, &m_file_size);

		if (m_file_data)
		{
			m_file_data[m_file_size - 1] = L'\0';
			m_parser.set_text(m_file_data);
		}
		else
		{
			char filename[k_maximum_filename_length];

			report_error(c_string_resource(3230).c_str(), c_string_converter(file_reference_get_fullpath(&m_file, filename)).get_wide());
		}
	}
}

void c_file_serializer::read_value(wchar_t const *type, wchar_t const *name, wchar_t *value, unsigned long value_size)
{
	match_assert(THIS_FILE, 763, !writing());

	if (!error_occurred())
	{
		wchar_t textbuf[k_serializer_line_length];

		if (m_parser.get_string(textbuf, NUMBEROF(textbuf)))
		{
			wchar_t parsebuf[k_serializer_line_length];
			wchar_t *found_type = NULL;
			wchar_t *found_name = NULL;
			wchar_t *found_value = NULL;
			wchar_t *string;
			wchar_t *separator;

			csstrnzcpy(parsebuf, textbuf, NUMBEROF(parsebuf));

			string = parsebuf;
			while (*string && iswspace(*string))
			{
				string++;
			}

			found_type = string;
			separator = (wchar_t *)wcschr((wchar_t const *)found_type, L':');
			if (separator)
			{
				*separator = L'\0';
				string = separator + 1;
				while (*string && iswspace(*string))
				{
					string++;
				}

				found_name = string;
				separator = (wchar_t *)wcschr((wchar_t const *)found_name, L':');
				if (separator)
				{
					*separator = L'\0';
					string = separator + 1;
					while (*string && iswspace(*string))
					{
						string++;
					}

					found_value = string;
				}
			}

			if (found_name && found_type && found_value)
			{
				if (!wcscmp(found_type, type))
				{
					if (!wcscmp(found_name, name))
					{
						if (value)
						{
							csstrnzcpy(value, found_value, value_size);
						}
						else if (wcscmp(found_value, L""))
						{
							report_error(c_string_resource(3231).c_str(), c_string_converter(type).get_wide(), c_string_converter(name).get_wide(), c_string_converter(textbuf).get_wide());
						}
					}
					else
					{
						report_error(c_string_resource(3232).c_str(), c_string_converter(type).get_wide(), c_string_converter(name).get_wide(), c_string_converter(found_name).get_wide(), c_string_converter(textbuf).get_wide());
					}
				}
				else
				{
					report_error(c_string_resource(3233).c_str(), c_string_converter(type).get_wide(), c_string_converter(found_type).get_wide(), c_string_converter(textbuf).get_wide());
				}
			}
			else
			{
				report_error(c_string_resource(3234).c_str(), c_string_converter(type).get_wide(), c_string_converter(name).get_wide(), c_string_converter(textbuf).get_wide());
			}
		}
	}
}

void c_file_serializer::write_value(wchar_t const *type, wchar_t const *name, wchar_t const *value)
{
	match_assert(THIS_FILE, 867, type);
	match_assert(THIS_FILE, 868, name);
	match_assert(THIS_FILE, 869, writing());

	if (!error_occurred())
	{
		file_printf(&m_file, "%*s%s%c %s%c %s\n", 2 * get_block_level(), "", type, L':', name, L':', value ? value : L"");
	}
}

void c_file_serializer::end(void)
{
	match_assert(THIS_FILE, 883, get_block_level()==0);

	if (m_file_open)
	{
		if (writing())
		{
			file_printf(&m_file, "\n; EOF\n");
		}

		file_close(&m_file);
		m_file_open = false;
	}

	if (m_file_data)
	{
		debug_free(m_file_data, THIS_FILE, 898);
		m_file_data = NULL;
	}

	m_file_size = 0;
}
