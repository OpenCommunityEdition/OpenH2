/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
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

/* ---------- constants */

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\tag_import_options_dialog.cpp";

#define SOURCE_FILE ".\\tag_import_options_dialog.cpp"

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

		match_assert(SOURCE_FILE, 35, combo_item);

		combo_item->CreateComboBox(WS_CHILD | WS_VSCROLL | CBS_DROPDOWNLIST, selection);
		combo_item->ResetContent();

		long i = 0;
		wchar_t** t_names = match_debug_new(42) wchar_t*[option_count];
		match_assert(SOURCE_FILE, 43, t_names);

		for (i = 0; i < option_count; i++)
		{
			c_string_resource h2a_name(options[i]);
			long length = csstrnlen(h2a_name.c_str(), k_maximum_string_resource_length);

			t_names[i] = match_debug_new(48) wchar_t[length + 1];
			match_assert(SOURCE_FILE, 49, t_names[i]);
			csstrnzcpy(t_names[i], h2a_name.c_str(), length);
			t_names[i][length] = 0;
		}

		std::for_each(t_names, t_names + option_count, boost::bind(&CComboBox::AddString, combo_item, _1));

		for (i = 0; i < option_count; i++)
		{
			delete[] t_names[i];
		}
		delete[] t_names;

		combo_item->SetCurSel(selection ? *selection : 0);
	}

	virtual void set_option_label(const wchar_t* label)
	{
		CPropTreeItemStatic* static_item = dynamic_cast<CPropTreeItemStatic*>(m_item);

		match_assert(SOURCE_FILE, 71, static_item);
		static_item->SetItemStaticText(CString(label));
	}

	virtual boost::shared_ptr<import_options> add_option_group(import_option_type type, const wchar_t* name, bool* checked, bool enabled)
	{
		CPropTreeItem* option_item = NULL;

		switch (type)
		{
			case _import_option_group:
				option_item = match_debug_new(83) CPropTreeItem;
				break;
			case _import_option_label:
				option_item = match_debug_new(87) CPropTreeItemStatic;
				break;
			case _import_option_list:
				option_item = match_debug_new(91) CPropTreeItemCombo;
				break;
		}

		match_assert(SOURCE_FILE, 95, option_item);

		m_property_tree->InsertItem(option_item, m_item);
		option_item->SetLabelText(name);
		option_item->Lock(!enabled);
		option_item->Expand();
		option_item->HasCheckBox(checked, checked != NULL);

		return boost::shared_ptr<import_options>(match_debug_new(104) import_property_generator(m_property_tree, option_item));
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
	m_importer->get_options(c_string_converter(m_name).get_utf8(), m_group_tag, boost::shared_ptr<import_options>(match_debug_new(148) import_property_generator(property_tree, NULL)), false);
}

void tag_import_options_dialog::OnOK()
{
	CDialog::OnOK();
	import_command_save(c_string_converter(m_name).get_utf8(), m_group_tag, m_importer);

	import_parameter_generator generator;
	m_importer->dump_parameters(c_string_converter(m_name).get_utf8(), m_group_tag, &generator);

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
