#ifndef __GUERILLA_VIEW_H__
#define __GUERILLA_VIEW_H__
#pragma once

/* ---------- headers */

#include "guerilla/tag_information.h"
#include "sapien/bit_vector.h"
#include "sapien/property_field_dialog.h"
#include "sapien/property_view_interface.h"

/* ---------- types */

class CDialogScrollView;

/* Shows the fields of one block element, each in a dialog of its own. */
class CGuerillaView : public property_view_interface, public CScrollWindowImpl<CDialogScrollView>, public CMessageFilter
{
public:
	CGuerillaView();

	virtual long get_tag_index();
	virtual void set_modified();
	virtual const tag_field *get_property_fields();
	virtual void force_property_fields(const tag_field *fields);

	virtual BOOL PreTranslateMessage(MSG *pMsg);

	void activate();
	void DoPaint(CDCHandle dc);

	BEGIN_MSG_MAP(CGuerillaView)
		MESSAGE_HANDLER(WM_CREATE, OnCreate)
		MESSAGE_HANDLER(WM_DESTROY, OnDestroy)
		MESSAGE_HANDLER(WM_ERASEBKGND, OnEraseBackground)
		CHAIN_MSG_MAP(CScrollWindowImpl<CDialogScrollView>)
	END_MSG_MAP()

	LRESULT OnCreate(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);
	LRESULT OnDestroy(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);
	LRESULT OnEraseBackground(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);

protected:
	virtual void reset_tag_field_data(long tag_index, const tag_field *fields, void *data, bool include_blocks);
	virtual void reset_addresses();

	const tag_field *get_master_tag_field(const tag_field *field);
	void validate_custom_fields(const tag_field *fields);
	void UpdateLayout();

	CSize m_size;

private:
	virtual void ResetPropertyDialogs(long tag_index, const tag_field *fields, void *data, bool include_blocks);

	CSimpleArray<CFieldDialog> m_dlg;
	tag_information tag_info;
	long tag_index;
	const tag_field *property_fields;
	void *field_data;
	bool include_blocks;
	const tag_field *master_fields;
	long custom_field_count;
};

/* The fields of a block inside of another view. */
class CEmbeddedGuerillaView : public CGuerillaView
{
public:
	CEmbeddedGuerillaView() :
		m_selected_items(0)
	{
	}

	virtual void update_field(const tag_field *field, const void *address, void *data);
	virtual bool can_display_field_data(const tag_field *field, const void *address);
	virtual bool can_edit_field_data(const tag_field *field, const void *address);
	virtual tag_block_interface *resolve_block_reference(const tag_block_definition *definition);
	virtual tag_block_interface *get_block_interface() const;
	virtual long get_selected_count();
	virtual const bit_vector &get_selected_items();
	virtual long get_single_selected_index();

	void ResetView(long tag_index, const tag_field *fields, tag_block_interface *block_interface, long element_index, void *data, bool include_blocks);

private:
	tag_block_interface *m_block_interface;
	bit_vector m_selected_items;
	long m_selected_index;
};

#endif // __GUERILLA_VIEW_H__
