#ifndef __CLUSTERPAINT_TOOL_HANDLER_H__
#define __CLUSTERPAINT_TOOL_HANDLER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

class tag_block_interface;

struct clusterpaint_options_definition
{
	long portal_transparency;
	bool render_planes;
	bool render_unpainted_clusters;
};

/* ---------- globals */

extern clusterpaint_options_definition clusterpaint_options;
extern long hack_palette_index;

/* ---------- prototypes */

void clusterpaint_tool_initialize();
void clusterpaint_tool_dispose();
void update_clusterpaint_options(bool save);
void reset_cluster_palette_box(long palette_index, tag_block_interface *palette);

#endif // __CLUSTERPAINT_TOOL_HANDLER_H__
