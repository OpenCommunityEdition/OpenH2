/* ---------- headers */

#include "stdafx.h"
#include "guerilla/edit_grid_tag_header.h"
#include "cseries/cseries.h"
#include "memory/array.h"

#include <algorithm>
#include <map>
#include <boost/shared_ptr.hpp>

/* ---------- constants */

#define THIS_FILE ".\\edit_grid_tag_header.cpp"

/* ---------- types */

struct tag_header_buttons
{
	tag_header_buttons(CImageList& image_list, const button_initializer* first_button, const button_initializer* last_button) :
		image_list(&image_list)
	{
		commands.resize(MIN(last_button - first_button, this->image_list->GetImageCount()));
		std::fill(commands.begin(), commands.end(), NONE);

		for (const button_initializer* iter = first_button; iter != last_button; ++iter)
		{
			match_assert(THIS_FILE, 43, commands.is_valid_index(iter->button));

			commands.element(iter->button) = iter->command;
		}
	}

	RECT bounding_rect_from_button(int button) const
	{
		CRect rc;

		if (commands.is_valid_index(button))
		{
			IMAGEINFO img_info;

			image_list->GetImageInfo(button, &img_info);
			rc = img_info.rcImage;
		}

		return rc;
	}

	int command_from_button(int button) const
	{
		int command = NONE;

		if (commands.is_valid_index(button))
		{
			command = commands.element(button);
		}

		return command;
	}

	HICON icon_from_button(int button) const
	{
		return commands.is_valid_index(button) ? image_list->ExtractIcon(button) : NULL;
	}

	CImageList* image_list;
	array_template<int> commands;
};

struct tag_header_button_parameters
{
	static tag_header_button_parameters default_header_button_params;

	POINT upper_left;
	POINT offset;
	POINT pressed_offset;
	SIZE border;
	int spacing;
};

struct tag_header_button_render_info
{
	tag_header_button_render_info(const tag_header_buttons& buttons, const tag_header_button_parameters& parameters) :
		buttons(buttons),
		parameters(parameters)
	{
	}

	/* returns the rectangle of a button, and advances to the next one */
	bool get_next_button_rect(int* button, CPoint* upper_left, CRect* bounding_rect) const
	{
		match_assert(THIS_FILE, 159, button);
		match_assert(THIS_FILE, 160, upper_left);
		match_assert(THIS_FILE, 161, bounding_rect);

		bool valid = buttons.commands.is_valid_index(*button);

		if (valid)
		{
			CRect button_icon_rect = buttons.bounding_rect_from_button(*button);

			*bounding_rect = CRect(*upper_left, button_icon_rect.Size() + parameters.border);
			upper_left->x += bounding_rect->Width() + parameters.spacing;
			++*button;
		}

		return valid;
	}

	int button_from_point(const CPoint& point) const
	{
		CPoint upper_left = parameters.upper_left;
		int result = NONE;

		if (point.x >= upper_left.x && point.y >= upper_left.y)
		{
			CRect button_rect;
			int next_button = 0;

			while (get_next_button_rect(&next_button, &upper_left, &button_rect))
			{
				if (button_rect.PtInRect(point))
				{
					result = next_button - 1;
					break;
				}
			}
		}

		return result;
	}

	const tag_header_buttons& buttons;
	tag_header_button_parameters parameters;
};

struct tag_header_button_renderer : public tag_header_button_render_info
{
	tag_header_button_renderer(const tag_header_buttons& buttons, const tag_header_button_parameters& parameters, CDC* dc, const CRect& bounds) :
		tag_header_button_render_info(buttons, parameters),
		dc(dc),
		bounds(bounds)
	{
	}

	void render(unsigned long enabled_buttons, int selected_button, bool pressed) const
	{
		int saved_dc = dc->SaveDC();
		CPoint pt = parameters.upper_left;
		int next_button = 0;
		CBrush top_brush(RGB(0, 0, 0));
		CBrush bottom_brush(RGB(255, 255, 255));
		CRect button_rect;

		while (get_next_button_rect(&next_button, &pt, &button_rect))
		{
			bool selected = next_button == selected_button + 1;
			bool enabled = TEST_FLAG(enabled_buttons, next_button - 1);

			if (selected && enabled)
			{
				dc->FrameRect(button_rect + bounds.TopLeft(), pressed ? &bottom_brush : &top_brush);
			}

			const POINT& offset = selected && pressed ? parameters.pressed_offset : parameters.offset;
			CPoint icon_pt = button_rect.TopLeft() + offset + bounds.TopLeft();

			button_rect.BottomRight() -= parameters.border;

			HICON icon = buttons.icon_from_button(next_button - 1);

			if (icon)
			{
				DrawIconEx(dc->GetSafeHdc(), icon_pt.x, icon_pt.y, icon, button_rect.Width(), button_rect.Height(), 0, NULL, enabled ? DI_NORMAL : DI_MASK);
				DestroyIcon(icon);
			}
		}

		dc->RestoreDC(saved_dc);
	}

	CDC* dc;
	const CRect& bounds;
};

/* ---------- prototypes */

static boost::shared_ptr<tag_header_buttons> get_header_button(CImageList& image_list, const button_initializer* first_button, const button_initializer* last_button);

/* ---------- globals */

tag_header_button_parameters tag_header_button_parameters::default_header_button_params =
{
	{ 1, 0 },
	{ 1, 1 },
	{ 2, 2 },
	{ 3, 3 },
	2
};

/* ---------- types */

struct edit_grid_tag_header::impl
{
	impl(CImageList& image_list, const button_initializer* first_button, const button_initializer* last_button, int minimum_width) :
		buttons(get_header_button(image_list, first_button, last_button))
	{
		tag_header_button_render_info render_info(*buttons, tag_header_button_parameters::default_header_button_params);
		CPoint upper_left = render_info.parameters.upper_left;
		CRect button_rect;
		int next_button = 0;

		while (render_info.get_next_button_rect(&next_button, &upper_left, &button_rect))
		{
		}

		header_size = CSize(MAX(button_rect.right, minimum_width), button_rect.bottom);
	}

	boost::shared_ptr<tag_header_buttons> buttons;
	CSize header_size;
};

/* ---------- code */

edit_grid_tag_header::edit_grid_tag_header(CImageList& image_list, const button_initializer* first_button, const button_initializer* last_button, int minimum_width) :
	m_impl(new impl(image_list, first_button, last_button, minimum_width))
{
}

edit_grid_tag_header::~edit_grid_tag_header()
{
}

CSize edit_grid_tag_header::get_header_size() const
{
	return m_impl->header_size;
}

int edit_grid_tag_header::button_from_point(int x, int y) const
{
	tag_header_button_render_info render_info(*m_impl->buttons, tag_header_button_parameters::default_header_button_params);

	return render_info.button_from_point(CPoint(x, y));
}

int edit_grid_tag_header::command_from_button(int button) const
{
	return m_impl->buttons->command_from_button(button);
}

void edit_grid_tag_header::render_buttons(CDC* dc, const CRect& bounds, unsigned long enabled_buttons, long selected_button, bool pressed) const
{
	tag_header_button_renderer renderer(*m_impl->buttons, tag_header_button_parameters::default_header_button_params, dc, bounds);

	renderer.render(enabled_buttons, selected_button, pressed);
}

static boost::shared_ptr<tag_header_buttons> get_header_button(CImageList& image_list, const button_initializer* first_button, const button_initializer* last_button)
{
	std::map<const CImageList*, boost::shared_ptr<tag_header_buttons> > image_to_button_map;
	boost::shared_ptr<tag_header_buttons>& buttons = image_to_button_map[&image_list];

	if (!buttons)
	{
		buttons.reset(new tag_header_buttons(image_list, first_button, last_button));
	}

	return buttons;
}
