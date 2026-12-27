/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "guerilla/edit_grid_field_format.h"
#include "guerilla/edit_grid_tag_info.h"
#include "guerilla/guerilla_application.h"
#include "guerilla/tag_block_path.h"
#include "guerilla/tag_edit_grid.h"
#include "guerilla/tag_information.h"
#include "guerilla/tag_template_information.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_template_list.h"
#include "tag_files/tag_groups.h"
#include "tool/tags_interface.h"

#include <algorithm>
#include <deque>
#include <stack>

/* ---------- constants */

#define THIS_FILE ".\\edit_grid_tag_info.cpp"

enum
{
	MAXIMUM_CELL_STRING_LENGTH = 260
};

/* ---------- prototypes */

bool edit_grid_field_filter(field_information* field_info);

/* ---------- types */

/* a tag of its own in a column; the tag stays open as long as the column exists */
class tag_column
{
public:
	tag_column(long index) :
		tag_index(index)
	{
		match_assert(THIS_FILE, 40, tag_index!=NONE);
	}

	~tag_column()
	{
		tags_interface::tag_close(tag_index);
	}

	bool is_read_only() const
	{
		return tag_index == NONE || tag_file_read_only(tag_get_group_tag(tag_index), tag_get_name(tag_index));
	}

	long tag_index;
};

/* the fields in the rows */
class edit_grid_tag_info_base
{
public:
	field_information* get_row_field_info(long row) const
	{
		return row >= 0 && row < m_fields.size() ? m_fields[row] : NULL;
	}

	long get_row_from_field_info(field_information* field_info) const
	{
		long row = std::find(m_fields.begin(), m_fields.end(), field_info) - m_fields.begin();

		return row == m_fields.size() ? NONE : row;
	}

	long get_row_count() const
	{
		return m_fields.size();
	}

protected:
	void initialize_fields(field_information* field_info)
	{
		long hidden_depth = 0;

		m_fields.clear();

		std::stack<field_information*> field_stack;

		field_stack.push(field_info);

		while (!field_stack.empty())
		{
			field_info = field_stack.top();
			field_stack.pop();

			while (field_info)
			{
				if (field_info->field->id == 'hide')
				{
					hidden_depth++;
				}
				else if (field_info->field->id == 'edih')
				{
					hidden_depth--;
				}
				else if (hidden_depth <= 0)
				{
					m_fields.push_back(field_info);
				}

				field_info = field_info->get_next_field_filtered(edit_grid_field_filter);
			}
		}
	}

private:
	std::deque<field_information*> m_fields;
};

/* each column is a tag of the same group */
class tag_grid_info_impl : public tag_grid_info, private edit_grid_tag_info_base
{
public:
	tag_grid_info_impl(unsigned long group_tag)
	{
		bool tag_info_init = m_tag_info.tag_new(group_tag, NULL);

		match_assert(THIS_FILE, 161, tag_info_init);
		initialize_fields(m_tag_info.get_first_field_filtered(edit_grid_field_filter));
	}

	virtual ~tag_grid_info_impl()
	{
		m_tag_info.tag_close();
	}

	virtual field_information* get_row_field_info(long row) const
	{
		return edit_grid_tag_info_base::get_row_field_info(row);
	}

	virtual long get_row_from_field_info(field_information* field_info) const
	{
		return edit_grid_tag_info_base::get_row_from_field_info(field_info);
	}

	virtual long get_row_count() const
	{
		return edit_grid_tag_info_base::get_row_count();
	}

	virtual bool is_read_only(long column) const
	{
		return m_columns[column]->is_read_only();
	}

	virtual long get_column_count() const
	{
		return m_columns.size();
	}

	virtual void* get_base_address(long column) const
	{
		long tag_index = m_columns[column]->tag_index;

		if (tag_index != NONE)
		{
			return tag_get(tag_get_group_tag(tag_index), tag_index);
		}

		return NULL;
	}

	virtual void set_modified(long row, long column, bool modified)
	{
		tags_interface::tag_set_modified(m_columns[column]->tag_index, modified);
	}

	virtual bool is_modified(long column) const
	{
		return tags_interface::tag_get_modified(m_columns[column]->tag_index);
	}

	virtual void format_cell_data(long row, long column, CString& string, bool advanced, void* address, char separator) const
	{
		field_information* field_info = get_row_field_info(row);

		void* data = address ? address : field_info->fixup_address(get_base_address(column), _field_address_type_1);

		format_field_with_handler(get_tag_index(column), field_info->field, data, get_base_address(column), tag_get_root_block(get_tag_index(column)), string.GetBuffer(MAXIMUM_CELL_STRING_LENGTH + 1), MAXIMUM_CELL_STRING_LENGTH, advanced, separator);
		string.ReleaseBuffer();
	}

	virtual long get_tag_index(long column) const
	{
		return m_columns[column]->tag_index;
	}

	virtual bool open_tag(const char* path)
	{
		CString name;
		const tag_group* group = NULL;

		if (path_to_name_and_group(path, name, &group))
		{
			long tag_index = tags_interface::tag_open(group->group_tag, name);

			if (tag_index != NONE)
			{
				long column_count = m_columns.size();

				for (long column = 0; column < column_count; column++)
				{
					if (m_columns[column]->tag_index == tag_index)
					{
						tags_interface::tag_close(tag_index);
						return false;
					}
				}

				if (tag_index != NONE)
				{
					m_columns.push_back(boost::shared_ptr<tag_column>(new tag_column(tag_index)));
					return true;
				}
			}
		}

		return false;
	}

	virtual bool save_tag(long column)
	{
		return tags_interface::tag_save(m_columns[column]->tag_index);
	}

	virtual void close_tag(long column)
	{
		m_columns.erase(m_columns.begin() + column);
	}

	virtual void reset_fields()
	{
		bool success = m_tag_info.tag_reset();

		match_assert(THIS_FILE, 279, success);
		initialize_fields(m_tag_info.get_first_field_filtered(edit_grid_field_filter));
	}

private:
	std::deque<boost::shared_ptr<tag_column> > m_columns;
	tag_information m_tag_info;
};

/* a tag whose fields come from its template: the template in the first column, the tag in the second */
class c_tag_with_template_grid_info_impl : public c_tag_with_template_grid_info, private edit_grid_tag_info_base
{
public:
	c_tag_with_template_grid_info_impl(unsigned long group_tag, boost::shared_ptr<c_tag_template_interface> template_interface) :
		m_tag_template_info(template_interface),
		m_group_tag(group_tag)
	{
	}

	virtual ~c_tag_with_template_grid_info_impl()
	{
		m_tag_template_info.tag_close();
	}

	virtual field_information* get_row_field_info(long row) const
	{
		return edit_grid_tag_info_base::get_row_field_info(row);
	}

	virtual long get_row_from_field_info(field_information* field_info) const
	{
		return edit_grid_tag_info_base::get_row_from_field_info(field_info);
	}

	virtual long get_row_count() const
	{
		return edit_grid_tag_info_base::get_row_count();
	}

	virtual bool is_read_only(long column) const
	{
		bool read_only = true;

		if (column == 1)
		{
			read_only = m_tag_template_info.is_read_only();
		}

		return read_only;
	}

	virtual long get_column_count() const
	{
		return 2;
	}

	virtual void* get_base_address(long column) const
	{
		if (column == 1)
		{
			return tag_get(m_tag_template_info.get_group_tag(), m_tag_template_info.tag_index);
		}

		return NULL;
	}

	virtual void set_modified(long row, long column, bool modified)
	{
		if (column == 1)
		{
			tags_interface::tag_set_modified(m_tag_template_info.tag_index, true);

			if (get_row_field_info(row)->field->id == 'rfsh')
			{
				reset_fields();
			}
		}
	}

	virtual bool is_modified(long column) const
	{
		return column == 1 && tags_interface::tag_get_modified(m_tag_template_info.tag_index);
	}

	virtual void format_cell_data(long row, long column, CString& string, bool advanced, void* address, char separator) const
	{
		field_information* field_info = get_row_field_info(row);
		long tag_index;
		tag_block* block;

		void* data = address ? address : field_info->fixup_address(get_base_address(column), _field_address_type_1);

		tag_index = get_tag_index(column);
		block = tag_index != NONE ? tag_get_root_block(tag_index) : NULL;

		format_field_with_handler(tag_index, field_info->field, data, get_base_address(column), block, string.GetBuffer(MAXIMUM_CELL_STRING_LENGTH + 1), MAXIMUM_CELL_STRING_LENGTH, advanced, separator);
		string.ReleaseBuffer();
	}

	virtual long get_tag_index(long column) const
	{
		if (column == 1)
		{
			return m_tag_template_info.tag_index;
		}

		return NONE;
	}

	virtual bool open_tag(const char* path)
	{
		CString name;
		const tag_group* group = NULL;
		bool success = false;

		if (path_to_name_and_group(path, name, &group) && m_group_tag == group->group_tag)
		{
			if (m_tag_template_info.tag_index != NONE)
			{
				long tag_index = tags_interface::tag_loaded(group->group_tag, name);

				if (m_tag_template_info.tag_index != tag_index)
				{
					error(_error_silent, "### ERROR: templated tag editor: loading '%s.%s'", (const char*)name, group->name);
					error(_error_silent, "### ERROR: templated tag editor: loading path '%s'", path);
					error(_error_silent, "### ERROR: templated tag editor: expected '0x%x', got '0x%x'", m_tag_template_info.tag_index, tag_index);
					error(_error_silent, "### ERROR: templated tag editor: expected name: '%s'", tag_get_name(m_tag_template_info.tag_index));

					if (tag_index != NONE)
					{
						error(_error_silent, "### ERROR: templated tag editor: loaded name: '%s'", tag_get_name(tag_index));
					}

					match_vassert(THIS_FILE, 386, false, "tag template editor in bad state");
				}
			}
			else if (m_tag_template_info.tag_open(group->group_tag, name))
			{
				initialize_fields(m_tag_template_info.get_first_field_filtered(edit_grid_field_filter));
				success = true;
			}
		}

		return success;
	}

	virtual bool save_tag(long column)
	{
		bool success = false;

		if (column == 1)
		{
			success = m_tag_template_info.tag_save(NULL);
		}

		return success;
	}

	virtual void close_tag(long column);

	virtual void reset_fields()
	{
		bool success = m_tag_template_info.tag_reset();

		match_assert(THIS_FILE, 447, success);
		initialize_fields(m_tag_template_info.get_first_field_filtered(edit_grid_field_filter));
	}

	virtual void set_template_block_offset(__int64 block_offset)
	{
		m_tag_template_info.set_template_block_offset(block_offset);
		reset_fields();
	}

private:
	c_tag_with_template_information m_tag_template_info;
	unsigned long m_group_tag;
};

/* each column is an element of a block */
class block_grid_info_impl : public edit_grid_tag_info, private edit_grid_tag_info_base
{
public:
	block_grid_info_impl(const boost::shared_ptr<tag_block_path>& block_path) :
		m_block_path(block_path)
	{
		initialize_fields(m_block_path->get_block_info()->get_first_child_field_filtered(edit_grid_field_filter));
	}

	virtual field_information* get_row_field_info(long row) const
	{
		return edit_grid_tag_info_base::get_row_field_info(row);
	}

	virtual long get_row_from_field_info(field_information* field_info) const
	{
		return edit_grid_tag_info_base::get_row_from_field_info(field_info);
	}

	virtual long get_row_count() const
	{
		return edit_grid_tag_info_base::get_row_count();
	}

	virtual bool is_read_only(long column) const
	{
		long tag_index = m_block_path->get_tag_index();

		return tag_file_read_only(tag_get_group_tag(tag_index), tag_get_name(tag_index));
	}

	virtual long get_column_count() const
	{
		tag_block* block = m_block_path->get_block();

		return block ? block->count : 0;
	}

	virtual void* get_base_address(long column) const
	{
		tag_block* block = m_block_path->get_block();

		return block && column < block->count ? tag_block_get_element(block, column) : NULL;
	}

	virtual void set_modified(long row, long column, bool modified)
	{
		tags_interface::tag_set_modified(m_block_path->get_tag_index(), modified);
	}

	virtual bool is_modified(long column) const
	{
		return tags_interface::tag_get_modified(m_block_path->get_tag_index());
	}

	virtual void format_cell_data(long row, long column, CString& string, bool advanced, void* address, char separator) const
	{
		field_information* field_info = get_row_field_info(row);
		char* buffer;
		tag_block* block;
		long tag_index;

		void* data = address ? address : field_info->fixup_address(get_base_address(column), _field_address_type_1);

		buffer = string.GetBuffer(MAXIMUM_CELL_STRING_LENGTH + 1);
		block = m_block_path->get_block();
		tag_index = m_block_path->get_tag_index();

		format_field_with_handler(tag_index, field_info->field, data, get_base_address(column), block, buffer, MAXIMUM_CELL_STRING_LENGTH, advanced, separator);
		string.ReleaseBuffer();
	}

	virtual long get_tag_index(long column) const
	{
		return m_block_path->get_tag_index();
	}

private:
	boost::shared_ptr<tag_block_path> m_block_path;
};

/* ---------- code */

bool edit_grid_field_filter(field_information* field_info)
{
	return (!field_info->is_invisible() && field_info->get_visible_name(temporary, sizeof(temporary) - 1)[0] != '\0') ||
		(field_info->field->type == _field_explanation && field_info->field->definition && ((char const*)field_info->field->definition)[0] != '\0') ||
		field_info->field->type == _field_custom;
}

c_tag_with_template_grid_info* create_tag_with_template_grid_info(const s_tag_grid_definition* definition, boost::shared_ptr<c_tag_template_interface> template_interface)
{
	return new c_tag_with_template_grid_info_impl(definition->group_tag, template_interface);
}

tag_grid_info* create_tag_grid_info(const s_tag_grid_definition* definition)
{
	return new tag_grid_info_impl(definition->group_tag);
}

edit_grid_tag_info* create_block_grid_info(const boost::shared_ptr<tag_block_path>& block_path)
{
	return new block_grid_info_impl(block_path);
}

void c_tag_with_template_grid_info_impl::close_tag(long column)
{
}
