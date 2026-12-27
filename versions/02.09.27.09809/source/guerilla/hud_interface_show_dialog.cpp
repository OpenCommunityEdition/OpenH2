/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/hud_interface_show_dialog.h"
#include "guerilla/guerilla_application.h"
#include "guerilla/hud_interface_view_doc.h"
#include "guerilla/resource.h"
#include "guerilla/tag_information.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE ".\\hud_interface_show_dialog.cpp"

/* ---------- message map */

IMPLEMENT_DYNCREATE(hud_interface_show_dialog, field_dialog)

BEGIN_MESSAGE_MAP(hud_interface_show_dialog, field_dialog)
	ON_BN_CLICKED(IDC_SHOW_HUD, OnShowHud)
END_MESSAGE_MAP()

/* ---------- code */

BOOL hud_interface_show_dialog::create(CWnd* parent, field_information* field)
{
	return field_dialog::create(parent, IDD_HUD_INTERFACE_SHOW, field, _field_custom);
}

void hud_interface_show_dialog::DoDataExchange(CDataExchange* data_exchange)
{
}

void hud_interface_show_dialog::OnShowHud()
{
	match_assert(THIS_FILE, 53, guerilla.hud_interface_template);

	if (guerilla.hud_interface_template)
	{
		CString name = path_from_name_and_group(field_info->tag_info->get_name(), field_info->tag_info->get_group());

		if (hud_interface_view_doc::global_doc)
		{
			hud_interface_view_doc::global_doc->OnOpenDocument(name);

			POSITION pos = hud_interface_view_doc::global_doc->GetFirstViewPosition();

			hud_interface_view_doc::global_doc->GetNextView(pos)->SetFocus();
		}
		else
		{
			guerilla.hud_interface_template->OpenDocumentFile(name);
		}
	}
}
