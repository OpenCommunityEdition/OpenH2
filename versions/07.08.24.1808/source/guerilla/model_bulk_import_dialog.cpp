/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "guerilla/model_bulk_import_dialog.h"
#include "guerilla/tag_import_classes.h"
#include "guerilla/tag_import_options_dialog.h"
#include "guerilla/tag_information.h"
#include "tag_files/tag_groups.h"
#include "tool/tags_interface.h"

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\model_bulk_import_dialog.cpp";

/* ---------- message map */

#define new match_debug_new(17)
IMPLEMENT_DYNCREATE(c_model_bulk_import_dialog, field_dialog)
#undef new

BEGIN_MESSAGE_MAP(c_model_bulk_import_dialog, field_dialog)
	ON_BN_CLICKED(IDC_MODEL_BULK_IMPORT, OnImport)
END_MESSAGE_MAP()

/* ---------- code */

void c_model_bulk_import_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	CDialog::DoDataExchange(data_exchange);
}

int c_model_bulk_import_dialog::create(CWnd* parent, field_information* field_info)
{
	return field_dialog::create(parent, IDD, field_info, _field_custom);
}

void c_model_bulk_import_dialog::OnImport()
{
	bool import = true;

	if (tags_interface::tag_get_modified(field_info->tag_info->tag_index))
	{
		int answer = AfxMessageBox(c_string_resource(82).c_str(), MB_YESNOCANCEL);

		if (answer == IDYES)
		{
			if (field_info->tag_info->tag_save(NULL, NULL))
			{
				import = true;
			}
			else
			{
				AfxMessageBox(c_string_resource(83).c_str());
				import = false;
			}
		}
		else
		{
			import = answer != IDCANCEL;
		}
	}

	if (import && tag_has_import_class(field_info->tag_info->get_group_tag()))
	{
		tag_import_options_dialog dlg(field_info->tag_info->get_group_tag(), field_info->tag_info->get_name());

		if (dlg.DoModal() == IDOK)
		{
			tags_interface::tag_reload(field_info->tag_info->tag_index);
		}
	}
}
