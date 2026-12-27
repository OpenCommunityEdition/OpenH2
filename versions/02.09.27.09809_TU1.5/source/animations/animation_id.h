#ifndef __ANIMATION_ID_H__
#define __ANIMATION_ID_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

class c_animation_id
{
public:
	c_animation_id()
	{
		m_subgraph = NONE;
		m_index = NONE;
	}

	~c_animation_id()
	{
	}

	void clear()
	{
		m_subgraph = NONE;
		m_index = NONE;
	}

	bool valid() const
	{
		return m_index != NONE;
	}

	short subgraph() const
	{
		return m_subgraph;
	}

	short index() const
	{
		return m_index;
	}

	void set_subgraph(short subgraph)
	{
		m_subgraph = subgraph;
	}

	void set_index(short index)
	{
		m_index = index;
	}

	bool operator==(c_animation_id const &other)
	{
		return m_subgraph == other.m_subgraph && m_index == other.m_index;
	}

	bool operator!=(c_animation_id const &other)
	{
		return m_subgraph != other.m_subgraph || m_index != other.m_index;
	}

private:
	short m_subgraph;
	short m_index;
};

#endif // __ANIMATION_ID_H__
