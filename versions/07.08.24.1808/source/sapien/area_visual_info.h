#ifndef __AREA_VISUAL_INFO_H__
#define __AREA_VISUAL_INFO_H__
#pragma once

/* ---------- headers */

#include "sapien/zone_visual_info.h"

/* ---------- types */

/* Draws the firing points of the selected areas of a zone. */
class area_visual_info : public zone_visual_info
{
public:
	virtual void render();
};

#endif // __AREA_VISUAL_INFO_H__
