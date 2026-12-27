#ifndef __EDIT_GRID_TAG_INFO_H__
#define __EDIT_GRID_TAG_INFO_H__
#pragma once

/* ---------- headers */

#include <boost/shared_ptr.hpp>
#include <boost/utility.hpp>

/* ---------- types */

class field_information;
class c_tag_template_interface;
class tag_block_path;
struct s_tag_grid_definition;

/* the rows (fields) and columns (tags or block elements) which an edit grid shows */
class edit_grid_tag_info : public boost::noncopyable
{
public:
	virtual ~edit_grid_tag_info() {}

	virtual field_information* get_row_field_info(long row) const = 0;
	virtual long get_row_from_field_info(field_information* field_info) const = 0;
	virtual long get_row_count() const = 0;

	virtual bool is_read_only(long column) const = 0;
	virtual long get_column_count() const = 0;
	virtual void* get_base_address(long column) const = 0;
	virtual void set_modified(long row, long column, bool modified) = 0;
	virtual bool is_modified(long column) const = 0;

	virtual void format_cell_data(long row, long column, CString& string, bool advanced, void* address, wchar_t separator) const = 0;
	virtual long get_tag_index(long column) const = 0;
};

class tag_grid_info : public edit_grid_tag_info
{
public:
	virtual bool open_tag(const wchar_t* path) = 0;
	virtual bool save_tag(long column) = 0;
	virtual void close_tag(long column) = 0;
	virtual void reset_fields() = 0;
};

class c_tag_with_template_grid_info : public tag_grid_info
{
public:
	virtual void set_template_block_offset(__int64 block_offset) = 0;
};

/* ---------- prototypes */

tag_grid_info* create_tag_grid_info(const s_tag_grid_definition* definition);
c_tag_with_template_grid_info* create_tag_with_template_grid_info(const s_tag_grid_definition* definition, boost::shared_ptr<c_tag_template_interface> template_interface);
edit_grid_tag_info* create_block_grid_info(const boost::shared_ptr<tag_block_path>& block_path);

#endif // __EDIT_GRID_TAG_INFO_H__
