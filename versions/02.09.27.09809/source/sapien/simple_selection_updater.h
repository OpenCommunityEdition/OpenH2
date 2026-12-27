#ifndef __SIMPLE_SELECTION_UPDATER_H__
#define __SIMPLE_SELECTION_UPDATER_H__
#pragma once

/* ---------- headers */

#include "sapien/selection_updater.h"
#include "tag_files/tag_groups.h"

/* ---------- types */

/* Copies one value to the field of every selected item. */
class c_simple_selection_updater : public c_selection_updater
{
public:
	c_simple_selection_updater(tag_field const *field, void const *data) :
		m_field(field),
		m_data(data)
	{
	}

	virtual void update(tag_field const *field, void *data) const
	{
		if (data != m_data)
		{
			tag_field_copy(field, data, m_data);
		}
	}

private:
	tag_field const *m_field;
	void const *m_data;
};

#endif // __SIMPLE_SELECTION_UPDATER_H__
