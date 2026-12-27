#ifndef __CLUSTERPAINT_TOOL_INTERFACE_H__
#define __CLUSTERPAINT_TOOL_INTERFACE_H__
#pragma once

/* ---------- headers */

#include "sapien/selection_user_interface.h"

/* ---------- forward declarations */

class cluster_palette_index_helper;
class tag_block_interface;

/* ---------- classes */

/* The tool that paints the entries of a palette of the scenario onto the clusters of the structure. */
class __declspec(novtable) clusterpaint_tool_interface :
	public selection_user_interface
{
public:
	virtual void set_data(long palette_index, tag_block_interface *palette, cluster_palette_index_helper *palette_index_helper) = 0;
};

#endif // __CLUSTERPAINT_TOOL_INTERFACE_H__
