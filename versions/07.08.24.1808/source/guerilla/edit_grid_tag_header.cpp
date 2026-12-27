/* ---------- headers */

#include "stdafx.h"
#include "guerilla/edit_grid_tag_header.h"
#include "cseries/cseries.h"
#include "memory/array.h"

#include <algorithm>
#include <map>
#include <boost/shared_ptr.hpp>

/* ---------- constants */

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\edit_grid_tag_header.cpp";

#define SOURCE_FILE ".\\edit_grid_tag_header.cpp"

/* ---------- types */

struct tag_header_buttons
{
	tag_header_buttons(CImageList& image_list, const button_initializer* first_button, const button_initializer* last_button) :
		image_list(&image_list)
	{
		commands.resize(MIN(last_button - first_button, this->image_list->GetImageCount()));
		std::fill(commands.begin(), commands.end(), NONE);

		const button_initializer* iter = first_button;

		while (iter != last_button)
		{
			match_assert(SOURCE_FILE, 43, commands.is_valid_index(iter->button));

			*commands.get_element(iter->button) = iter->command;
			++iter;
		}
	}

	int get_button_count() const
	{
		return commands.size();
	}

	RECT bounding_rect_from_button(int button) const
	{
		CRect rc(0, 10, 10, 0);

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
		HICON icon = NULL;

		if (commands.is_valid_index(button))
		{
			icon = image_list->ExtractIcon(button);
		}

		return icon;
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
		match_assert(SOURCE_FILE, 159, button);
		match_assert(SOURCE_FILE, 160, upper_left);
		match_assert(SOURCE_FILE, 161, bounding_rect);

		bool valid = *button >= 0 && *button < buttons.get_button_count();

		if (valid)
		{
			CRect button_icon_rect = buttons.bounding_rect_from_button(*button);

			*bounding_rect = CRect(*upper_left, CSize(parameters.border) + button_icon_rect.Size());
			upper_left->x += bounding_rect->Width() + parameters.spacing;
			++*button;
		}

		return valid;
	}

	int button_from_point(const CPoint& point) const
	{
		int result = NONE;
		CPoint upper_left = parameters.upper_left;

		if (point.x >= upper_left.x && point.y >= upper_left.y)
		{
			int next_button = 0;
			int button_count = buttons.get_button_count();
			CRect button_rect;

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
	tag_header_button_renderer(CDC* dc, const CRect& bounds, const tag_header_buttons& buttons, const tag_header_button_parameters& parameters) :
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
		CRect button_rect;
		CBrush top_brush(RGB(0, 0, 0));
		CBrush bottom_brush(RGB(255, 255, 255));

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
		int next_button = 0;
		int button_count = render_info.buttons.get_button_count();
		CRect button_rect;

		while (render_info.get_next_button_rect(&next_button, &upper_left, &button_rect))
		{
		}

		header_size = CSize(MAX(button_rect.right, minimum_width), button_rect.bottom);
	}

	int command_from_button(int button) const
	{
		return buttons->command_from_button(button);
	}

	int button_from_point(int x, int y) const
	{
		tag_header_button_render_info render_info(*buttons, tag_header_button_parameters::default_header_button_params);

		return render_info.button_from_point(CPoint(x, y));
	}

	CSize get_header_size() const
	{
		return header_size;
	}

	void render_buttons(CDC* dc, const CRect& bounds, unsigned long enabled_buttons, long selected_button, bool pressed) const
	{
		tag_header_button_renderer renderer(dc, bounds, *buttons, tag_header_button_parameters::default_header_button_params);

		renderer.render(enabled_buttons, selected_button, pressed);
	}

	boost::shared_ptr<tag_header_buttons> buttons;
	CSize header_size;
};

/* ---------- code */

edit_grid_tag_header::edit_grid_tag_header(CImageList& image_list, const button_initializer* first_button, const button_initializer* last_button, int minimum_width) :
	m_impl(match_debug_new(384) impl(image_list, first_button, last_button, minimum_width))
{
}

edit_grid_tag_header::~edit_grid_tag_header()
{
}

int edit_grid_tag_header::command_from_button(int button) const
{
	return m_impl->command_from_button(button);
}

int edit_grid_tag_header::button_from_point(int x, int y) const
{
	return m_impl->button_from_point(x, y);
}

CSize edit_grid_tag_header::get_header_size() const
{
	return m_impl->get_header_size();
}

void edit_grid_tag_header::render_buttons(CDC* dc, const CRect& bounds, unsigned long enabled_buttons, long selected_button, bool pressed) const
{
	m_impl->render_buttons(dc, bounds, enabled_buttons, selected_button, pressed);
}

static boost::shared_ptr<tag_header_buttons> get_header_button(CImageList& image_list, const button_initializer* first_button, const button_initializer* last_button)
{
	std::map<const CImageList*, boost::shared_ptr<tag_header_buttons> > image_to_button_map;
	boost::shared_ptr<tag_header_buttons>& buttons = image_to_button_map[&image_list];

	if (!buttons.get())
	{
		buttons.reset(match_debug_new(262) tag_header_buttons(image_list, first_button, last_button));
	}

	return buttons;
}
