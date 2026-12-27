#ifndef __ZONE_VISUAL_INFO_H__
#define __ZONE_VISUAL_INFO_H__
#pragma once

/* ---------- headers */

#include "sapien/visual_node_info.h"

/* ---------- types */

class bit_vector;
struct zone_definition;

/* Shows the firing points of the selected zone. */
class zone_visual_info : public visual_node_info
{
public:
	virtual void reset();
	virtual void render();

protected:
	void render_firing_points(bit_vector const &areas, bit_vector const *highlighted_areas);

	zone_definition *m_zone;
};

#endif // __ZONE_VISUAL_INFO_H__
