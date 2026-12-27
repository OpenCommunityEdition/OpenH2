/* ---------- headers */

#include "stdafx.h"
#include "guerilla/bitmap_show_dialog.h"
#include "cseries/cseries.h"
#include "guerilla/guerilla_application.h"
#include "guerilla/tag_information.h"
#include "tag_files/tag_group_tags.h"

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE ".\\bitmap_show_dialog.cpp"

/* ---------- message map */

IMPLEMENT_DYNCREATE(bitmap_show_dialog, field_dialog)

BEGIN_MESSAGE_MAP(bitmap_show_dialog, field_dialog)
	ON_BN_CLICKED(IDC_SHOW_BITMAP, OnShowBitmap)
END_MESSAGE_MAP()

/* ---------- code */

bitmap_show_dialog::bitmap_show_dialog()
{
}

int bitmap_show_dialog::create(CWnd* parent, field_information* field_info)
{
	return field_dialog::create(parent, IDD, field_info, _field_custom);
}

void bitmap_show_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	DDX_Control(data_exchange, IDC_SHOW_BITMAP, m_show_bitmap);
}

void bitmap_show_dialog::OnShowBitmap()
{
	match_assert(THIS_FILE, 52, field_info->tag_info->get_group_tag()==BITMAP_GROUP_TAG);
	match_assert(THIS_FILE, 53, guerilla.bitmap_template);

	if (guerilla.bitmap_template)
	{
		guerilla.bitmap_template->OpenDocumentFile(field_info->tag_info->get_name(), TRUE);
	}
}
