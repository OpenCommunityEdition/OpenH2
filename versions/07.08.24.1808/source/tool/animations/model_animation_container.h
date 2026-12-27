#ifndef __MODEL_ANIMATION_CONTAINER_H__
#define __MODEL_ANIMATION_CONTAINER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_definitions.h"

/* ---------- types */

/* the tag of an animation graph while tool works on it */
class c_model_animation_container
{
public:
	c_model_animation_container()
		: m_tag_index(NONE),
		m_flags(0)
	{
	}

	~c_model_animation_container()
	{
		match_assert("e:\\h2v\\main\\source\\h2tool\\animations\\model_animation_container.h", 55, m_tag_index==NONE);
	}

	bool open_for_reading(wchar_t const *name);
	bool open_for_writing(wchar_t const *name);
	bool exists(wchar_t const *name) const;
	bool save() const;
	void use_tag(long tag_index, unsigned long flags);
	void close();

	bool tag_is_open() const
	{
		return TEST_BIT(m_flags, _open_for_reading) || TEST_BIT(m_flags, _open_for_writing);
	}

	long get_tag_index() const
	{
		return m_tag_index;
	}

	c_model_animation_graph const *get_graph_for_reading() const
	{
		if (tag_is_open())
		{
			return c_model_animation_graph::get(m_tag_index);
		}

		return NULL;
	}

	c_model_animation_graph *get_graph() const
	{
		if (tag_is_open())
		{
			match_assert("e:\\h2v\\main\\source\\h2tool\\animations\\model_animation_container.h", 83, TEST_BIT(m_flags, _open_for_writing));

			return c_model_animation_graph::get_writable(m_tag_index);
		}

		return NULL;
	}

private:
	enum
	{
		_open_for_reading = 0,
		_open_for_writing,
		_keep_loaded
	};

	long m_tag_index;
	unsigned long m_flags;
};

#endif // __MODEL_ANIMATION_CONTAINER_H__
