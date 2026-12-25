/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"

#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\tag_files\\tag_files.cpp"

/* ---------- globals */

long const c_single_tag_file::k_max_buffer_size = 0x40000;

/* ---------- public code */

char const *tag_name_strip_path(char const *name)
{
	char const *name_without_path;

	match_assert(THIS_FILE, 545, name);

	name_without_path = strrchr(name, '\\');
	if (name_without_path)
	{
		name_without_path++;
	}
	else
	{
		name_without_path = name;
	}

	return name_without_path;
}

bool tag_file_report_error(bool fatal, long *worst_error, long error)
{
	bool failed = false;

	if (worst_error)
	{
		*worst_error = MAX(*worst_error, error);
		failed = true;
	}

	return !failed;
}

string_id string_id_number(long index)
{
	string_id result = _string_id_empty_string;
	string_id const table[] =
	{
		_string_id_0, _string_id_1, _string_id_2, _string_id_3, _string_id_4, _string_id_5, _string_id_6, _string_id_7, _string_id_8, _string_id_9,
		_string_id_10, _string_id_11, _string_id_12, _string_id_13, _string_id_14, _string_id_15, _string_id_16, _string_id_17, _string_id_18, _string_id_19,
		_string_id_20, _string_id_21, _string_id_22, _string_id_23, _string_id_24, _string_id_25, _string_id_26, _string_id_27, _string_id_28, _string_id_29,
		_string_id_30, _string_id_31, _string_id_32, _string_id_33, _string_id_34, _string_id_35, _string_id_36, _string_id_37, _string_id_38, _string_id_39,
		_string_id_40, _string_id_41, _string_id_42, _string_id_43, _string_id_44, _string_id_45, _string_id_46, _string_id_47, _string_id_48, _string_id_49,
		_string_id_50, _string_id_51, _string_id_52, _string_id_53, _string_id_54, _string_id_55, _string_id_56, _string_id_57, _string_id_58, _string_id_59,
		_string_id_60, _string_id_61, _string_id_62, _string_id_63, _string_id_64, _string_id_65, _string_id_66, _string_id_67, _string_id_68, _string_id_69,
		_string_id_70, _string_id_71, _string_id_72, _string_id_73, _string_id_74, _string_id_75, _string_id_76, _string_id_77, _string_id_78, _string_id_79,
		_string_id_80, _string_id_81, _string_id_82, _string_id_83, _string_id_84, _string_id_85, _string_id_86, _string_id_87, _string_id_88, _string_id_89,
		_string_id_90, _string_id_91, _string_id_92, _string_id_93, _string_id_94, _string_id_95, _string_id_96, _string_id_97, _string_id_98, _string_id_99,
		_string_id_100
	};

	/* The original has this off by one. */
	if (index >= 0 && index <= NUMBEROF(table))
	{
		result = table[index];
	}

	return result;
}
