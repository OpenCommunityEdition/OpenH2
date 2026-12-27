#ifndef __CLUSTER_PALETTE_NODE_HELPER_H__
#define __CLUSTER_PALETTE_NODE_HELPER_H__
#pragma once

/* ---------- headers */

#include "sapien/node_information_helper.h"

/* ---------- types */

class cluster_palette_index_helper;

/* Reconstructed, see cluster_palette_node_helper.cpp. Gives the palette of a node to the tool that paints clusters. */
class cluster_palette_node_helper : public node_information_helper
{
public:
	cluster_palette_node_helper(cluster_palette_index_helper *palette_index_helper);

	virtual void reset(node_information_facade *facade);
	virtual void activate(node_information_facade *facade);

	virtual void deactivate(node_information_facade *facade)
	{
	}

	virtual void destroy(node_information_facade *facade)
	{
	}

private:
	cluster_palette_index_helper *palette_index_helper;
};

#endif // __CLUSTER_PALETTE_NODE_HELPER_H__
