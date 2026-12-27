#ifndef __TAG_EDIT_GRID_H__
#define __TAG_EDIT_GRID_H__
#pragma once

/* ---------- headers */

#include <boost/shared_ptr.hpp>

/* ---------- types */

class structured_resource_node;
class tag_block_path;

struct s_tag_grid_definition
{
	unsigned long group_tag;
	unsigned long template_group_tag; // NONE: the template of group_tag
	bool force_template;
};

// what a grid can ask of the frame that contains it
class tag_grid_frame_facade
{
public:
	virtual void initialize_everything() = 0;
	virtual void open_block(boost::shared_ptr<tag_block_path> path, bool new_window) = 0;
	virtual void refresh() = 0;
	virtual void set_document_name(const wchar_t* name) = 0;
	virtual bool on_x_button_down(long button) = 0;
	virtual void close() = 0;
};

class edit_grid
{
public:
	virtual ~edit_grid() {}

	virtual bool on_command_message(UINT id, int code, void* extra, AFX_CMDHANDLERINFO* handler_info) = 0;
	virtual void copy_to_clipboard() = 0;
	virtual void paste_from_clipboard() = 0;
	virtual void set_template_block_offset(__int64 block_offset) = 0;
	virtual void update_ui() = 0;
	virtual void set_size(int width, int height) = 0;
	virtual void set_focus() = 0;
	virtual void show_window(int show_command) = 0;
	virtual CString get_title() const = 0;
	virtual CWnd* get_window() = 0;
	virtual long get_height() const = 0;
	virtual boost::shared_ptr<tag_block_path> get_parent_path() const = 0;
	virtual boost::shared_ptr<const tag_block_path> get_current_path() const = 0;
};

class tag_edit_grid
{
public:
	virtual ~tag_edit_grid() {}

	virtual void save_preferences(structured_resource_node& node) const = 0;
	virtual void load_preferences(const structured_resource_node& node) = 0;
	virtual void open_tag(const wchar_t* name) = 0;
	virtual void try_save_modified_tags() = 0;
	virtual bool try_to_close() = 0;
};

/* ---------- prototypes */

tag_edit_grid* create_tag_edit_grid(tag_grid_frame_facade* frame, const CRect& rect, CWnd* parent, int id, unsigned long style, unsigned long extended_style, const s_tag_grid_definition* definition);
edit_grid* create_block_edit_grid(tag_grid_frame_facade* frame, const CRect& rect, CWnd* parent, int id, unsigned long style, unsigned long extended_style, boost::shared_ptr<tag_block_path> path);

#endif // __TAG_EDIT_GRID_H__
