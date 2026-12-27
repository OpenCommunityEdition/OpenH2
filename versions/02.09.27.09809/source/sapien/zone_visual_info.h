#ifndef __ZONE_VISUAL_INFO_H__
#define __ZONE_VISUAL_INFO_H__
#pragma once

/* ---------- headers */

#include "sapien/visual_node_info.h"

/* ---------- types */

class bit_vector;
class tag_block_interface;
struct zone_definition;

/* Shows the firing points of the selected zone. */
class zone_visual_info : public visual_node_info
{
public:
	virtual void reset();
	virtual void render();

protected:
	void render_firing_points(bit_vector const &areas);

	zone_definition *m_zone;
	tag_block_interface *m_zone_interface;
};

#endif // __ZONE_VISUAL_INFO_H__
