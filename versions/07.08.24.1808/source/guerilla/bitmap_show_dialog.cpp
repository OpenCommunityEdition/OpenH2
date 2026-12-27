/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
#include "guerilla/bitmap_show_dialog.h"
#include "bitmaps/bitmap_group.h"
#include "cseries/cseries.h"
#include "guerilla/guerilla_application.h"
#include "guerilla/tag_information.h"
#include "tag_files/tag_group_tags.h"

/* ---------- message map */

#undef THIS_FILE
static char THIS_FILE[] = ".\\bitmap_show_dialog.cpp";

#define new match_debug_new(20)
IMPLEMENT_DYNCREATE(bitmap_show_dialog, field_dialog)
#undef new

BEGIN_MESSAGE_MAP(bitmap_show_dialog, field_dialog)
	ON_BN_CLICKED(IDC_SHOW_BITMAP, OnShowBitmap)
END_MESSAGE_MAP()

/* ---------- code */

bitmap_show_dialog::bitmap_show_dialog()
{
}

int bitmap_show_dialog::create(CWnd* parent, field_information* field_info)
{
	int result = field_dialog::create(parent, IDD, field_info, _field_custom);
	bitmap_group *bitmap = bitmap_group_get(field_info->tag_info->tag_index);

	if (bitmap->bitmaps.count <= 0)
	{
		m_show_bitmap.EnableWindow(FALSE);
		guerilla_application::display_error(c_string_resource(86).c_str());
	}

	if (result)
	{
		GetDlgItem(IDC_SHOW_BITMAP)->SetWindowText(c_string_resource(22).c_str());
	}

	if (g_display_bitmap_only)
	{
		OnShowBitmap();
	}

	return result;
}

void bitmap_show_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	CDialog::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDC_SHOW_BITMAP, m_show_bitmap);
}

void bitmap_show_dialog::OnShowBitmap()
{
	match_assert(".\\bitmap_show_dialog.cpp", 75, field_info->tag_info->get_group_tag()==BITMAP_GROUP_TAG);
	match_assert(".\\bitmap_show_dialog.cpp", 76, guerilla.bitmap_template);

	if (guerilla.bitmap_template)
	{
		guerilla.bitmap_template->OpenDocumentFile(c_string_converter(field_info->tag_info->get_name()).get_wide(), TRUE);
	}
}
