#ifndef __SQUAD_VISUAL_INFO_H__
#define __SQUAD_VISUAL_INFO_H__
#pragma once

/* ---------- headers */

#include "sapien/visual_node_info.h"

/* ---------- types */

struct squad_definition;

/* Draws the starting locations of the selected squad. */
class squad_visual_info : public visual_node_info
{
public:
	virtual void reset();
	virtual void render();

private:
	squad_definition *m_squad;
};

#endif // __SQUAD_VISUAL_INFO_H__
