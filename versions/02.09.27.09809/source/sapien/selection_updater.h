#ifndef __SELECTION_UPDATER_H__
#define __SELECTION_UPDATER_H__
#pragma once

/* ---------- types */

struct tag_field;

/* What a dialog did to its field, so that it can be done to the same field of every selected item. */
class c_selection_updater
{
public:
	virtual void update(tag_field const *field, void *data) const = 0;
};

#endif // __SELECTION_UPDATER_H__
