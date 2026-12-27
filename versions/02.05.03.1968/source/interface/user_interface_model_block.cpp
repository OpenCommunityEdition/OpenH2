/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface_model_block.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\user_interface_model_block.cpp"

/* ---------- public code */

c_model_widget::c_model_widget(s_model_block_reference *tag_block) :
	c_user_interface_widget(_widget_type_model, 0),
	m_tag_block(tag_block),
	unknown70(0)
{
	match_assert(THIS_FILE, 26, tag_block != NULL);
	csmemset(&unknown74, 0, sizeof(unknown74));
}

void c_model_widget::update()
{
}

void c_model_widget::render(rectangle2d const *window_bounds)
{
}

long c_model_widget::get_intro_animation_delay_milliseconds()
{
	return c_user_interface_widget::get_intro_animation_delay_milliseconds();
}
