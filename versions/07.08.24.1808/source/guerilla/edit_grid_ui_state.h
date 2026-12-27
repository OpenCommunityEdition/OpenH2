#ifndef __EDIT_GRID_UI_STATE_H__
#define __EDIT_GRID_UI_STATE_H__
#pragma once

/* ---------- headers */

#include <boost/shared_ptr.hpp>
#include <boost/utility.hpp>

/* ---------- types */

enum field_address_type;

class c_tag_template_interface;
class field_information;
class structured_resource_node;
class tag_block_path;
struct s_tag_grid_definition;

/* what an edit grid needs to know about the cells which it shows */
class edit_grid_ui_state : public boost::noncopyable
{
public:
	virtual ~edit_grid_ui_state() {}

	virtual bool is_cell_read_only(long row, long column) const = 0;
	virtual void set_cell_modified(long row, long column, bool modified) = 0;
	virtual field_information* get_field_info(long row) const = 0;
	virtual long get_row_count() const = 0;
	virtual void* get_cell_data(long row, long column, field_address_type address_type) const = 0;
	virtual void format_cell_data(long row, long column, CString& string, bool advanced, void* address, char separator) const = 0;
	virtual long get_tag_index_from_column(long column) const = 0;
};

class tag_edit_grid_ui_state : public edit_grid_ui_state
{
public:
	virtual long get_tag_count() const = 0;
	virtual bool open_tag(const wchar_t* path) = 0;
	virtual bool save_tag(long column) = 0;
	virtual void close_tag(long column) = 0;
	virtual void set_template_block_offset(__int64 block_offset) = 0;
	virtual void reset() = 0;

	virtual void save_preferences(structured_resource_node& node) const = 0;
	virtual void load_preferences(const structured_resource_node& node) = 0;
};

/* ---------- prototypes */

edit_grid_ui_state* create_block_ui_state(const boost::shared_ptr<tag_block_path>& block_path);
tag_edit_grid_ui_state* create_tag_ui_state(const s_tag_grid_definition* definition);
tag_edit_grid_ui_state* create_tag_with_template_ui_state(const s_tag_grid_definition* definition, boost::shared_ptr<c_tag_template_interface> template_interface);

#endif // __EDIT_GRID_UI_STATE_H__
