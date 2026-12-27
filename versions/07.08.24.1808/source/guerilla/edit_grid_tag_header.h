#ifndef __EDIT_GRID_TAG_HEADER_H__
#define __EDIT_GRID_TAG_HEADER_H__
#pragma once

/* ---------- headers */

#include <boost/scoped_ptr.hpp>
#include <boost/utility.hpp>

/* ---------- types */

struct button_initializer
{
	int button;
	int command;
};

/* the row of buttons in the header cell of a tag */
class edit_grid_tag_header : public boost::noncopyable
{
public:
	edit_grid_tag_header(CImageList& image_list, const button_initializer* first_button, const button_initializer* last_button, int minimum_width);
	~edit_grid_tag_header();

	CSize get_header_size() const;
	int button_from_point(int x, int y) const;
	int command_from_button(int button) const;
	void render_buttons(CDC* dc, const CRect& bounds, unsigned long enabled_buttons, long selected_button, bool pressed) const;

private:
	struct impl;

	boost::scoped_ptr<impl> m_impl;
};

#endif // __EDIT_GRID_TAG_HEADER_H__
