#ifndef __AI_DIALOGUE_FRAME_H__
#define __AI_DIALOGUE_FRAME_H__
#pragma once

/* ---------- headers */

#include "guerilla/base_guerilla_child_frame.h"

/* ---------- types */

/* the window of the dialogue editor */
class c_ai_dialogue_frame : public base_guerilla_child_frame
{
	DECLARE_DYNCREATE(c_ai_dialogue_frame)

protected:
	c_ai_dialogue_frame();

public:
	virtual void save_preferences(structured_resource_node& node)
	{
	}

	virtual void load_preferences(const structured_resource_node& node)
	{
	}
};

#endif // __AI_DIALOGUE_FRAME_H__
