/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "cseries/progress.h"
#include "guerilla/tag_reference_fixup_dialog.h"
#include "guerilla/tag_utilities.h"
#include "guerilla/PropTree.h"
#include "guerilla/PropTreeItemStatic.h"
#include "guerilla/PropTreeItemTagList.h"
#include "guerilla/tag_database.h"
#include "guerilla/tags_source_safe.h"
#include "tag_files/tag_groups.h"

#include <set>

/* ---------- message map */

BEGIN_MESSAGE_MAP(tag_reference_fixup_dialog, property_tree_dialog_base)
	ON_BN_CLICKED(IDC_DUMP_TO_FILE, OnDumpToFile)
END_MESSAGE_MAP()

/* ---------- code */

void tag_reference_fixup_dialog::OnDumpToFile()
{
	long count = m_invalid_references.size();
	CStdioFile dump_file;

	dump_file.Open("dangling_reference_tags.txt", CFile::modeCreate | CFile::modeWrite | CFile::typeText);
	progress_new("Dumping to file");
	for (long index = 0; index < count; index++)
	{
		CPropTreeItemTagList* item = m_items[index];
		const c_tag_description& reference = m_invalid_references[index];

		progress_update_with_description(index, count, reference.name);
		fprintf(dump_file.m_pStream, "%s %s: %s\n", tag_group_get_name(reference.group_tag), reference.name, item->GetInfoText());
		progress_update_with_description(index + 1, count, reference.name);
	}
	progress_done();
}

tag_reference_fixup_dialog::tag_reference_fixup_dialog(tag_database* database, CWnd* parent) :
	property_tree_dialog_base(tag_reference_fixup_dialog::IDD, parent),
	m_database(database)
{
}

tag_reference_fixup_dialog::~tag_reference_fixup_dialog()
{
}

void tag_reference_fixup_dialog::OnOK()
{
	long checked_count = 0;
	long count = m_invalid_references.size();
	std::deque<c_tag_description> new_checkouts;
	std::set<c_tag_description> failed_checkouts;
	bool retry = false;
	bool update = true;

	do
	{
		failed_checkouts.clear();
		progress_new("Preparing references");
		for (long index = 0; index < count; index++)
		{
			CPropTreeItemTagList* item = m_items[index];

			if (item && item->IsChecked())
			{
				const c_tag_description& reference = m_invalid_references[index];

				progress_update_with_description(index, count, reference.name);
				m_database->check_out_tags_for_renaming(reference, &new_checkouts, &failed_checkouts);
				checked_count++;
				progress_update_with_description(index + 1, count, reference.name);
			}
		}
		progress_done();

		if (!failed_checkouts.empty())
		{
			CString tag_names;

			std::set<c_tag_description>::const_iterator end = failed_checkouts.end();

			for (std::set<c_tag_description>::const_iterator tag = failed_checkouts.begin(); tag != end; ++tag)
			{
				tag_names += "\t";
				tag_names += tag_group_get_name(tag->group_tag);
				tag_names += " ";
				tag_names += tag->name;
				tag_names += "\n";
			}

			retry = AfxMessageBox("These tags could not be checked out:\n\n" + tag_names + "\nWould you like to try to check them out again?", MB_RETRYCANCEL) == IDRETRY;
			if (!retry)
			{
				update = AfxMessageBox("These tags could not be checked out:\n\n" + tag_names + "\nWould you like to fix up the ones that are currently checked out?", MB_YESNO) == IDYES;
			}
		}
	}
	while (retry);

	if (update)
	{
		progress_new("Updating references");

		long progress = 0;

		for (long index = 0; index < count; index++)
		{
			CPropTreeItemTagList* item = m_items[index];

			if (item && item->IsChecked())
			{
				const c_tag_description& reference = m_invalid_references[index];

				progress_update_with_description(progress, checked_count, reference.name);
				if (item->valid_selection())
				{
					CString new_tag_name = item->GetItemText();
					c_tag_description new_tag_description(reference.group_tag, new_tag_name);

					m_database->rename_tag_reference(reference, new_tag_description);
				}
				else
				{
					m_database->remove_tag_reference(reference);
				}
				progress++;
				progress_update_with_description(progress, checked_count, reference.name);
			}
		}
		progress_done();
	}
	else
	{
		progress_new("Undoing checkouts");

		long progress = 0;
		long checked_out_count = new_checkouts.size();

		for (std::deque<c_tag_description>::iterator tag = new_checkouts.begin(), end = new_checkouts.end(); tag != end; ++tag, ++progress)
		{
			progress_update_with_description(progress, checked_out_count, tag->name);
			{
				const c_tag_description& reference = *tag;
				boost::shared_ptr<tag_source_safe_object> object = tag_source_safe_object_get_from_name_and_group(reference.name, reference.group_tag);

				object->undo_check_out();
			}
			progress_update_with_description(progress + 1, checked_out_count, tag->name);
		}
		progress_done();
	}

	property_tree_dialog_base::OnOK();
}

void tag_reference_fixup_dialog::initialize_property_tree(CPropTree* property_tree)
{
	m_root_item = new CPropTreeItemStatic();
	property_tree->InsertItem(m_root_item);
	m_root_item->SetLabelText("Invalid reference");
	m_root_item->SetItemText(CString("New reference"));
	property_tree->SetInfoHeight(100);
	property_tree->SetColumn(370);

	m_database->get_invalid_tag_references(&m_invalid_references);

	long count = m_invalid_references.size();

	m_items.resize(count);
	progress_new("Finding invalid tag dependencies");
	for (long index = 0; index < count; index++)
	{
		const c_tag_description& reference = m_invalid_references.at(index);

		progress_update_with_description(index, count, reference.name);

		std::deque<CString> possible_matching_names;

		m_database->get_possible_matching_tag_references(reference, &possible_matching_names);

		CPropTreeItemTagList* item = new CPropTreeItemTagList(reference.group_tag);

		property_tree->InsertItem(item, m_root_item);
		item->HasCheckBox(NULL, TRUE);
		item->Check(FALSE);
		item->SetLabelText(CAtlString(tag_group_get_name(reference.group_tag) + " ") + reference.name);
		item->CreateComboBox(WS_CHILD | WS_VSCROLL | CBS_DROPDOWNLIST, NULL);

		long matching_reference_count = possible_matching_names.size();

		for (long matching_reference_index = 0; matching_reference_index < matching_reference_count; matching_reference_index++)
		{
			item->AddString(possible_matching_names.at(matching_reference_index));
		}
		item->AddString("<remove reference>");
		item->AddString("<...>");
		item->SetItemValue(0);

		{
			std::deque<c_tag_description> parent_tags;

			m_database->get_referrent_tags(reference, &parent_tags);

			CString info_text;
			long referrent_count = parent_tags.size();

			for (long referrent_index = 0; referrent_index < referrent_count; referrent_index++)
			{
				const c_tag_description& referrent = parent_tags.at(referrent_index);

				info_text += "   ";
				info_text += tag_group_get_name(referrent.group_tag);
				info_text += ' ';
				info_text += referrent.name;
				info_text += '\n';
			}
			if (referrent_count)
			{
				info_text = "referenced by: \n" + info_text;
				item->SetInfoText(info_text);
			}
		}

		m_items[index] = item;
		progress_update_with_description(index + 1, count, reference.name);
	}
	progress_done();
	m_root_item->Expand();
}
