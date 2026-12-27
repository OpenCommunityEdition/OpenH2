#ifndef __PROPERTY_VIEW_INTERFACE_H__
#define __PROPERTY_VIEW_INTERFACE_H__
#pragma once

/* ---------- headers */

#include "tag_files/tag_groups.h"

/* ---------- types */

class tag_block_interface;
class bit_vector;
class c_selection_updater;

/* What the dialogs of the fields know about the view they are in. */
class property_view_interface
{
public:
	virtual long get_tag_index() = 0;
	virtual void set_modified() = 0;
	virtual void refresh_fields() = 0;
	virtual const tag_field *get_property_fields() = 0;
	virtual void force_property_fields(const tag_field *fields) = 0;
	virtual void update_field(const tag_field *field, const void *address, const c_selection_updater *updater) = 0;
	virtual bool can_display_field(const tag_field *field) = 0;
	virtual bool can_display_field_data(const tag_field *field, const void *address) = 0;
	virtual bool can_edit_field_data(const tag_field *field, const void *address) = 0;
	virtual tag_block_interface *resolve_block_reference(const tag_block_definition *definition) = 0;
	virtual tag_block_interface *get_block_interface() const = 0;
	virtual long get_selected_count() = 0;
	virtual const bit_vector &get_selected_items() = 0;
	virtual long get_single_selected_index() = 0;
};

#endif // __PROPERTY_VIEW_INTERFACE_H__
