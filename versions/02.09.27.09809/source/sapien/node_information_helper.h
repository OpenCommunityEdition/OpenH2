#ifndef __NODE_INFORMATION_HELPER_H__
#define __NODE_INFORMATION_HELPER_H__
#pragma once

/* ---------- types */

class node_information_facade;

/* Something that follows what happens to a node, e.g. to keep the names of the scenario's objects up to date. */
class node_information_helper
{
public:
	virtual void reset(node_information_facade *facade) = 0;
	virtual void activate(node_information_facade *facade) = 0;
	virtual void deactivate(node_information_facade *facade) = 0;
	virtual void destroy(node_information_facade *facade) = 0;
};

#endif // __NODE_INFORMATION_HELPER_H__
