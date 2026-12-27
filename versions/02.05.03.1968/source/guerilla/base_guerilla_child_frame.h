#ifndef __BASE_GUERILLA_CHILD_FRAME_H__
#define __BASE_GUERILLA_CHILD_FRAME_H__
#pragma once

/* ---------- types */

class structured_resource_node;

class base_guerilla_child_frame : public CMDIChildWnd
{
	DECLARE_DYNAMIC(base_guerilla_child_frame)

public:
	virtual void save_preferences(structured_resource_node& node) = 0;
	virtual void load_preferences(const structured_resource_node& node) = 0;
};

#endif // __BASE_GUERILLA_CHILD_FRAME_H__
