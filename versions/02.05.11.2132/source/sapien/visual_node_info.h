#ifndef __VISUAL_NODE_INFO_H__
#define __VISUAL_NODE_INFO_H__
#pragma once

/* ---------- types */

/* What a node of the hierarchy draws in the game view while it is active. */
class __declspec(novtable) visual_node_info
{
public:
	virtual void reset() = 0;
	virtual void render() = 0;
};

#endif // __VISUAL_NODE_INFO_H__
