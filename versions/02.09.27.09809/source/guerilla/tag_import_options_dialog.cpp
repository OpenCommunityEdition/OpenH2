/* ---------- headers */

#include "stdafx.h"
#include "guerilla/tag_import_options_dialog.h"

#include "guerilla/error_dialog.h"
#include "guerilla/PropTree.h"
#include "guerilla/PropTreeItemCombo.h"
#include "guerilla/PropTreeItemStatic.h"
#include "guerilla/tag_import_history.h"
#include "guerilla/tag_import_windows.h"
#include "guerilla/windows_import_output_generator.h"

#include <boost/bind.hpp>
#include <algorithm>
#include <deque>

/* ---------- types */

class import_property_generator : public import_options
{
public:
	import_property_generator(CPropTree* property_tree, CPropTreeItem* item) :
		m_property_tree(property_tree),
		m_item(item)
	{
	}

	virtual void set_option_list(const char** options, long option_count, long* selection)
	{
		CPropTreeItemCombo* combo_item = dynamic_cast<CPropTreeItemCombo*>(m_item);

		combo_item->CreateComboBox(WS_CHILD | WS_VSCROLL | CBS_DROPDOWNLIST, selection);
		combo_item->ResetContent();

		std::for_each(options, options + option_count, boost::bind(&CComboBox::AddString, combo_item, _1));

		combo_item->SetCurSel(selection ? *selection : 0);
	}

	virtual void set_option_label(const char* label)
	{
		CPropTreeItemStatic* static_item = dynamic_cast<CPropTreeItemStatic*>(m_item);

		static_item->SetItemStaticText(CString(label));
	}

	virtual boost::shared_ptr<import_options> add_option_group(import_option_type type, const char* name, bool* checked, bool enabled)
	{
		CPropTreeItem* option_item = NULL;

		switch (type)
		{
			case _import_option_group:
				option_item = new CPropTreeItem;
				break;
			case _import_option_label:
				option_item = new CPropTreeItemStatic;
				break;
			case _import_option_list:
				option_item = new CPropTreeItemCombo;
				break;
		}

		m_property_tree->InsertItem(option_item, m_item);
		option_item->SetLabelText(name);
		option_item->Lock(!enabled);
		option_item->Expand();
		option_item->HasCheckBox(checked, checked != NULL);

		return boost::shared_ptr<import_options>(new import_property_generator(m_property_tree, option_item));
	}

private:
	CPropTree* m_property_tree;
	CPropTreeItem* m_item;
};

class import_parameter_generator : public import_parameters
{
public:
	virtual void add_argument(CString argument)
	{
		m_arguments.push_back(argument);
	}

	std::deque<CString> m_arguments;
};

/* ---------- message map */

BEGIN_MESSAGE_MAP(tag_import_options_dialog, property_tree_dialog_base)
END_MESSAGE_MAP()

/* ---------- code */

tag_import_options_dialog::tag_import_options_dialog(unsigned long group_tag, const char* name, CWnd* parent) :
	property_tree_dialog_base(-1, parent),
	m_name(name),
	m_group_tag(group_tag),
	m_importer(import_command_load(name, group_tag))
{
}

tag_import_options_dialog::~tag_import_options_dialog()
{
}

void tag_import_options_dialog::initialize_property_tree(CPropTree* property_tree)
{
	m_importer->get_options(m_name, m_group_tag, boost::shared_ptr<import_options>(new import_property_generator(property_tree, NULL)), false);
}

void tag_import_options_dialog::OnOK()
{
	CDialog::OnOK();
	import_command_save(m_name, m_group_tag, m_importer);

	import_parameter_generator generator;
	m_importer->dump_parameters(m_name, m_group_tag, &generator);

	windows_import_output_generator error_output;
	import_command_begin();

	for (unsigned long argument_index = 0; argument_index < generator.m_arguments.size(); ++argument_index)
	{
		error_output.set_header(generator.m_arguments[argument_index]);
		import_command_exec(generator.m_arguments[argument_index], false, &error_output);
	}

	import_command_end();

	if (!error_output.m_output.IsEmpty())
	{
		error_dialog dlg(IDD_TOOL_OUTPUT);

		dlg.message = error_output.m_output;
		dlg.DoModal();
	}
}
