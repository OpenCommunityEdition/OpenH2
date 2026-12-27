/* ---------- headers */

#include "stdafx.h"
#include <new>
#include "guerilla/multi_tag_interface.h"
#include "guerilla/tag_information.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE "multi_tag_interface.cpp"

enum
{
	MAXIMUM_INDENT_LENGTH = 32,
	MAXIMUM_FIELD_NAME_LENGTH = 32,
	MAXIMUM_FIELD_VALUE_LENGTH = 128
};

/* ---------- globals */

static const char* field_type_names[NUMBER_OF_TAG_FIELD_TYPES] =
{
	"string",
	"long string",
	"string id",
	"old string id",
	"char integer",
	"short integer",
	"long integer",
	"angle",
	"tag",
	"enum",
	"long flags",
	"word flags",
	"byte flags",
	"point 2d",
	"rectangle 2d",
	"rgb color",
	"argb color",
	"real",
	"real fraction",
	"real point 2d",
	"real point 3d",
	"real vector 2d",
	"real vector 3d",
	"real quaternion",
	"real euler angles 2d",
	"real euler angles 3d",
	"real plane 2d",
	"real plane 3d",
	"real rgb color",
	"real argb color",
	"real hsv color",
	"real ahsv color",
	"short integer bounds",
	"angle bounds",
	"real bounds",
	"fraction bounds",
	"tag reference",
	"block",
	"short block index",
	"short block index",
	"long block index",
	"long block index",
	"data",
	"vertex buffer",
	"array start",
	"array end",
	"pad",
	"useless pad",
	"skip",
	"explanation",
	"custom",
	"struct",
	"terminator X"
};

/* ---------- types */

/* the same field of several tags */
class multi_field_information
{
public:
	multi_field_information(const CArray<tag_information*, tag_information*>& tags)
	{
		int count = tags.GetSize();

		fields.SetSize(count);
		for (int i = 0; i < count; i++)
		{
			fields[i] = tags[i]->get_first_printable_field();
		}
		check_fields();
	}

	field_information* get_first()
	{
		return fields[0];
	}

	bool valid()
	{
		check_fields();
		return get_first() != NULL;
	}

	void next()
	{
		int count = fields.GetSize();

		for (int i = 0; i < count; i++)
		{
			fields[i] = fields[i]->get_next_printable_field();
		}
		check_fields();
	}

	void print(file_reference* file, char* indent, const CArray<long, long>& element_counts, long element_index)
	{
		if (fields[0]->field->type != _field_block)
		{
			int count = fields.GetSize();
			char name[MAXIMUM_FIELD_NAME_LENGTH + 1];

			check_fields();
			fields[0]->get_visible_name(name, MAXIMUM_FIELD_NAME_LENGTH);
			file_printf(file, "%s%s\t%s", indent, name, field_type_names[fields[0]->field->type]);

			for (int i = 0; i < count; i++)
			{
				if (has_element(element_counts, element_index, i))
				{
					char value[MAXIMUM_FIELD_VALUE_LENGTH + 1];

					match_assert(THIS_FILE, 200, fields[i]->field->type>=0 && fields[i]->field->type<NUMBER_OF_TAG_FIELD_TYPES);
					fields[i]->to_string(value, MAXIMUM_FIELD_VALUE_LENGTH, ',', NULL, true);
					file_printf(file, "\t%s", value);
				}
				else
				{
					file_printf(file, "\t");
				}
			}
			file_printf(file, "\r\n");
		}
		else
		{
			print_blocks(file, indent);
		}
	}

private:
	multi_field_information(const CArray<field_information*, field_information*>& block_fields)
	{
		int count = block_fields.GetSize();

		fields.SetSize(count);
		for (int i = 0; i < count; i++)
		{
			match_assert(THIS_FILE, 228, block_fields[i]->field->type==_field_block);
			fields[i] = ((block_information*)block_fields[i])->get_first_printable_child_field();
		}
		check_fields();
	}

	void check_fields()
	{
		int count = fields.GetSize();

		for (int i = 1; i < count; i++)
		{
			match_assert(THIS_FILE, 240, (fields[i]==NULL && fields[0]==NULL) || fields[i]->field==fields[0]->field);
		}
	}

	static bool has_element(const CArray<long, long>& element_counts, long element_index, int index)
	{
		return (element_counts.GetSize() == 0 || element_index == NONE) ? true : element_index < element_counts[index];
	}

	void print_blocks(file_reference* file, char* indent, const CArray<long, long>& element_counts = CArray<long, long>(), long element_index = NONE)
	{
		CArray<long, long> child_counts;
		CArray<long, long> old_elements;
		int count = fields.GetSize();
		long maximum_count = 0;
		CArray<field_information*, field_information*> blocks;
		char child_indent[MAXIMUM_INDENT_LENGTH + 1];
		int i;

		csstrnzcpy(child_indent, indent, sizeof(child_indent));
		csstrnzcat(child_indent, "    ", sizeof(child_indent));

		blocks.Copy(fields);
		child_counts.SetSize(count);
		old_elements.SetSize(count);

		{
			char name[MAXIMUM_FIELD_NAME_LENGTH + 1];

			fields[0]->get_visible_name(name, MAXIMUM_FIELD_NAME_LENGTH);
			file_printf(file, "%s%s\t%s", indent, name, field_type_names[fields[0]->field->type]);
		}

		for (i = 0; i < count; i++)
		{
			if (has_element(element_counts, element_index, i))
			{
				child_counts[i] = ((block_information*)blocks[i])->get_block()->count;
				file_printf(file, "\t%d", child_counts[i]);
				old_elements[i] = ((block_information*)blocks[i])->get_element();
			}
			else
			{
				child_counts[i] = 0;
				file_printf(file, "\t");
			}

			if (child_counts[i] > maximum_count)
			{
				maximum_count = child_counts[i];
			}
		}
		file_printf(file, "\r\n");

		for (long child_element = 0; child_element < maximum_count; child_element++)
		{
			multi_field_information children(blocks);

			block_information::print_text_header(file, indent, child_element);
			for (i = 0; i < child_counts.GetSize(); i++)
			{
				if (child_element < child_counts[i])
				{
					((block_information*)blocks[i])->set_element(child_element);
				}
			}
			for (; children.valid(); children.next())
			{
				children.print(file, child_indent, child_counts, child_element);
			}
			block_information::print_text_footer(file, indent, child_element);
		}

		for (i = 0; i < count; i++)
		{
			if (has_element(element_counts, element_index, i))
			{
				((block_information*)blocks[i])->set_element(old_elements[i]);
			}
		}
	}

	CArray<field_information*, field_information*> fields;
};

/* ---------- code */

int multi_tag_interface::export(const char* path)
{
	file_reference file;
	unsigned long error = 0;

	file_reference_create_from_path(&file, path, false);
	group = tags[0]->get_group();

	if ((file_exists(&file) || file_create(&file)) && file_open(&file, FLAG(_permission_write_bit), &error))
	{
		int count = tags.GetSize();
		int i;

		file_printf(&file, "%s%s\t%d", "", group->name, count);
		for (i = 0; i < count; i++)
		{
			file_printf(&file, "\t%s", tags[i]->get_name());
		}
		file_printf(&file, "\r\n");

		file_printf(&file, "\tshort name");
		for (i = 0; i < count; i++)
		{
			file_printf(&file, "\t%s", tag_name_strip_path(tags[i]->get_name()));
		}
		file_printf(&file, "\r\n%d\r\n", group->version);

		for (multi_field_information fields(tags); fields.valid(); fields.next())
		{
			fields.print(&file, "    ", CArray<long, long>(), NONE);
		}

		file_close(&file);
	}

	return TRUE;
}
