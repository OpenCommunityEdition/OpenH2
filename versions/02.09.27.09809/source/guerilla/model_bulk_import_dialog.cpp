/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/model_bulk_import_dialog.h"
#include "guerilla/tag_import_classes.h"
#include "guerilla/tag_import_options_dialog.h"
#include "guerilla/tag_information.h"
#include "tag_files/tag_groups.h"
#include "tool/tags_interface.h"

/* ---------- message map */

IMPLEMENT_DYNCREATE(c_model_bulk_import_dialog, field_dialog)

BEGIN_MESSAGE_MAP(c_model_bulk_import_dialog, field_dialog)
	ON_BN_CLICKED(IDC_MODEL_BULK_IMPORT, OnImport)
END_MESSAGE_MAP()

/* ---------- code */

int c_model_bulk_import_dialog::create(CWnd* parent, field_information* field_info)
{
	return field_dialog::create(parent, IDD, field_info, _field_custom);
}

void c_model_bulk_import_dialog::OnImport()
{
	bool import = true;

	if (tags_interface::tag_get_modified(field_info->tag_info->tag_index))
	{
		int answer = AfxMessageBox("This model tag has changed. Would you like to save it before bulk import?\n(not saving will revert changes before importing)", MB_YESNOCANCEL);

		if (answer == IDYES)
		{
			if (!field_info->tag_info->tag_save(NULL))
			{
				AfxMessageBox("Couldn't save tag before bulk import");
				return;
			}
		}
		else
		{
			import = answer != IDCANCEL;
		}
	}

	if (import && tag_has_import_class(field_info->tag_info->get_group_tag()))
	{
		tag_import_options_dialog dialog(field_info->tag_info->get_group_tag(), field_info->tag_info->get_name());

		if (dialog.DoModal() == IDOK)
		{
			tags_interface::tag_reload(field_info->tag_info->tag_index);
		}
	}
}
