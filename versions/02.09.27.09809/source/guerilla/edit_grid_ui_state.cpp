/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"
#include "guerilla/edit_grid_tag_info.h"
#include "guerilla/edit_grid_ui_state.h"
#include "guerilla/guerilla_application.h"
#include "guerilla/structured_resource.h"
#include "guerilla/structured_resource_windows.h"
#include "guerilla/tag_information.h"
#include "guerilla/tag_template_information.h"
#include <boost/scoped_ptr.hpp>

/* ---------- constants */

#define TAG_UI_STATE_NODE "TAG_UI_STATE"
#define TAG_PATH_NODE "TAG_PATH"

/* ---------- types */

template<typename t_interface>
class edit_grid_ui_state_base : public t_interface
{
public:
	virtual bool is_cell_read_only(long row, long column) const
	{
		return get_grid_info()->is_read_only(column);
	}

	virtual void set_cell_modified(long row, long column, bool modified)
	{
		get_grid_info()->set_modified(row, column, modified);
	}

	virtual field_information* get_field_info(long row) const
	{
		return get_grid_info()->get_row_field_info(row);
	}

	virtual long get_row_count() const
	{
		return get_grid_info()->get_row_count();
	}

	virtual void format_cell_data(long row, long column, CString& string, bool advanced, void* address, char separator) const
	{
		get_grid_info()->format_cell_data(row, column, string, advanced, address, separator);
	}

	virtual long get_tag_index_from_column(long column) const
	{
		return get_grid_info()->get_tag_index(column);
	}

	virtual void* get_cell_data(long row, long column, field_address_type address_type) const
	{
		const edit_grid_tag_info* grid_info = get_grid_info();
		field_information* field_info = get_field_info(row);
		void* base_address = grid_info->get_base_address(column);

		return field_info->fixup_address(base_address, address_type);
	}

protected:
	virtual const edit_grid_tag_info* get_grid_info() const = 0;
	virtual edit_grid_tag_info* get_grid_info() = 0;
};

class block_edit_grid_ui_state_impl : public edit_grid_ui_state_base<edit_grid_ui_state>
{
public:
	block_edit_grid_ui_state_impl(const boost::shared_ptr<tag_block_path>& block_path);

protected:
	virtual edit_grid_tag_info* get_grid_info()
	{
		return m_grid_info.get();
	}

	virtual const edit_grid_tag_info* get_grid_info() const
	{
		return m_grid_info.get();
	}

private:
	boost::scoped_ptr<edit_grid_tag_info> m_grid_info;
};

class tag_edit_grid_ui_state_base : public edit_grid_ui_state_base<tag_edit_grid_ui_state>
{
public:
	virtual long get_tag_count() const
	{
		return get_grid_info()->get_column_count();
	}

	virtual bool open_tag(const char* path)
	{
		return get_grid_info()->open_tag(path);
	}

	virtual bool save_tag(long column)
	{
		return get_grid_info()->save_tag(column);
	}

	virtual void close_tag(long column)
	{
		get_grid_info()->close_tag(column);
	}

	virtual void reset()
	{
		get_grid_info()->reset_fields();
	}

	virtual void load_preferences(const structured_resource_node& node)
	{
		for (structured_resource_node::const_iterator tag_path_iter = node.get_first_child(TAG_UI_STATE_NODE); tag_path_iter; ++tag_path_iter)
		{
			CString tag_name;

			(*tag_path_iter)[TAG_PATH_NODE] >> tag_name;
			open_tag(tag_name);
		}
	}

	virtual void save_preferences(structured_resource_node& node) const
	{
		long tag_count = get_grid_info()->get_column_count();

		for (long column = 0; column < tag_count; column++)
		{
			CString name;
			long tag_index = get_grid_info()->get_tag_index(column);

			if (tag_index != NONE)
			{
				name = path_from_name_and_group(tag_get_name(tag_index), tag_group_get(tag_get_group_tag(tag_index)));

				structured_resource_node::iterator ui_state_resource = node.add_child(TAG_UI_STATE_NODE);

				(*ui_state_resource)[TAG_PATH_NODE] << name;
			}
		}
	}

protected:
	virtual const tag_grid_info* get_grid_info() const = 0;
	virtual tag_grid_info* get_grid_info() = 0;
};

class c_tag_edit_grid_ui_state_impl : public tag_edit_grid_ui_state_base
{
public:
	c_tag_edit_grid_ui_state_impl(const s_tag_grid_definition* definition);

	virtual void set_template_block_offset(__int64 block_offset)
	{
	}

protected:
	virtual tag_grid_info* get_grid_info()
	{
		return m_grid_info.get();
	}

	virtual const tag_grid_info* get_grid_info() const
	{
		return m_grid_info.get();
	}

private:
	boost::scoped_ptr<tag_grid_info> m_grid_info;
};

class c_tag_with_template_edit_grid_ui_state_impl : public tag_edit_grid_ui_state_base
{
public:
	c_tag_with_template_edit_grid_ui_state_impl(const s_tag_grid_definition* definition, boost::shared_ptr<c_tag_template_interface> template_interface);

	virtual void set_template_block_offset(__int64 block_offset)
	{
		get_grid_info()->set_template_block_offset(block_offset);
	}

protected:
	virtual c_tag_with_template_grid_info* get_grid_info()
	{
		return m_grid_info.get();
	}

	virtual const c_tag_with_template_grid_info* get_grid_info() const
	{
		return m_grid_info.get();
	}

private:
	boost::scoped_ptr<c_tag_with_template_grid_info> m_grid_info;
};

/* ---------- code */

block_edit_grid_ui_state_impl::block_edit_grid_ui_state_impl(const boost::shared_ptr<tag_block_path>& block_path) :
	m_grid_info(create_block_grid_info(block_path))
{
}

edit_grid_ui_state* create_block_ui_state(const boost::shared_ptr<tag_block_path>& block_path)
{
	return new block_edit_grid_ui_state_impl(block_path);
}

c_tag_edit_grid_ui_state_impl::c_tag_edit_grid_ui_state_impl(const s_tag_grid_definition* definition) :
	m_grid_info(create_tag_grid_info(definition))
{
}

tag_edit_grid_ui_state* create_tag_ui_state(const s_tag_grid_definition* definition)
{
	return new c_tag_edit_grid_ui_state_impl(definition);
}

c_tag_with_template_edit_grid_ui_state_impl::c_tag_with_template_edit_grid_ui_state_impl(const s_tag_grid_definition* definition, boost::shared_ptr<c_tag_template_interface> template_interface) :
	m_grid_info(create_tag_with_template_grid_info(definition, template_interface))
{
}

tag_edit_grid_ui_state* create_tag_with_template_ui_state(const s_tag_grid_definition* definition, boost::shared_ptr<c_tag_template_interface> template_interface)
{
	return new c_tag_with_template_edit_grid_ui_state_impl(definition, template_interface);
}
