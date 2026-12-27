#ifndef __HUD_INTERFACE_VIEW_DOC_H__
#define __HUD_INTERFACE_VIEW_DOC_H__
#pragma once

/* ---------- headers */

#include "interface/hud_definitions.h"

/* ---------- constants */

enum
{
	_hud_interface_weapon = 0,
	_hud_interface_grenade,
	_hud_interface_unit,
	NUMBER_OF_HUD_INTERFACES,
};

/* ---------- structures */

struct hud_interface_splat
{
	HBITMAP bitmap;
	CPoint registration_point;
	hud_placement_definition *placement;
	number_hud_element_definition *number;
};

/* ---------- classes */

class hud_interface_view_doc : public CDocument
{
protected:
	hud_interface_view_doc();
	DECLARE_DYNCREATE(hud_interface_view_doc)

public:
	virtual ~hud_interface_view_doc();
	virtual void Serialize(CArchive& archive);
	virtual void AssertValid() const;
	virtual void Dump(CDumpContext& dump_context) const;
	virtual BOOL OnOpenDocument(LPCTSTR path);

	static hud_interface_view_doc *global_doc;

	CArray<hud_interface_splat, hud_interface_splat&> splats[NUMBER_OF_HUD_INTERFACES];
	hud_absolute_placement_definition absolute_placements[NUMBER_OF_HUD_INTERFACES];
	hud_number_definition *number_definition;

protected:
	virtual BOOL OnNewDocument();

	DECLARE_MESSAGE_MAP()
};

/* ---------- prototypes */

void extract_bitmap_to_hud_splat(hud_interface_splat& splat, long bitmap_group_index);

#endif // __HUD_INTERFACE_VIEW_DOC_H__
