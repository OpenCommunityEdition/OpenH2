/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/ansi_string.h"
#include "guerilla/tag_import_history.h"
#include <algorithm>
#include <deque>
#include <boost/bind.hpp>
#include <boost/ref.hpp>
#include "guerilla/guerilla_application.h"
#include "guerilla/structured_resource_windows.h"
#include "guerilla/tag_import_classes.h"
#include "guerilla/tag_import_interfaces.h"

/* ---------- constants */

enum
{
	MAXIMUM_TAG_IMPORT_COMMANDS = 16
};

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\tag_import_history.cpp";

/* ---------- structures */

struct tag_import_command_key
{
	const char* tag_name;
	unsigned long group_tag;
};

struct tag_import_command
{
	tag_import_command(CString tag_name, unsigned long group_tag, boost::shared_ptr<importer> import_class) :
		tag_name(tag_name),
		group_tag(group_tag),
		import_class(import_class)
	{
	}

	void save_preferences(structured_resource_node& node) const;

	CString tag_name;
	unsigned long group_tag;
	boost::shared_ptr<importer> import_class;
};

struct tag_import_command_history_globals_definition
{
	std::deque<boost::shared_ptr<tag_import_command> > commands;
};

/* ---------- globals */

tag_import_command_history_globals_definition tag_import_command_history_globals;

/* ---------- code */

inline bool operator==(const boost::shared_ptr<tag_import_command>& command, const tag_import_command_key& key)
{
	return key.tag_name == command->tag_name && key.group_tag == command->group_tag;
}

boost::shared_ptr<importer> import_command_load(const char* tag_name, unsigned long group_tag)
{
	tag_import_command_key key = {tag_name, group_tag};
	std::deque<boost::shared_ptr<tag_import_command> >::const_iterator iter = std::find(tag_import_command_history_globals.commands.begin(), tag_import_command_history_globals.commands.end(), key);

	return iter != tag_import_command_history_globals.commands.end() ? (*iter)->import_class : get_import_class(group_tag);
}

void import_command_save(const char* tag_name, unsigned long group_tag, boost::shared_ptr<importer> import_class)
{
	tag_import_command_key key = {tag_name, group_tag};
	std::deque<boost::shared_ptr<tag_import_command> >::iterator iter = std::find(tag_import_command_history_globals.commands.begin(), tag_import_command_history_globals.commands.end(), key);

	if (iter == tag_import_command_history_globals.commands.end())
	{
		tag_import_command_history_globals.commands.push_front(boost::shared_ptr<tag_import_command>(match_debug_new(90) tag_import_command(CString(tag_name), group_tag, import_class)));
	}
	else
	{
		boost::shared_ptr<tag_import_command> temp = *iter;

		tag_import_command_history_globals.commands.erase(iter);
		tag_import_command_history_globals.commands.push_front(temp);
	}

	if (tag_import_command_history_globals.commands.size() > MAXIMUM_TAG_IMPORT_COMMANDS)
	{
		tag_import_command_history_globals.commands.resize(MAXIMUM_TAG_IMPORT_COMMANDS);
	}

	return; // the original destroys import_class twice here, as with a return at the end
}

void tag_import_command::save_preferences(structured_resource_node& node) const
{
	structured_resource_node::iterator resource_node = node.add_child(L"TAG_IMPORT_COMMAND");

	(*resource_node)[L"PATH"] << path_from_name_and_group(c_ansi_string(tag_name).c_str(), tag_group_get(group_tag));
	import_class->save_preferences((*resource_node)[L"IMPORT_CLASS"]);
}

void import_command_history_save(structured_resource_node& node)
{
	structured_resource_node& history_node = node[L"TAG_IMPORT_HISTORY"];

	std::for_each(
		tag_import_command_history_globals.commands.begin(),
		tag_import_command_history_globals.commands.end(),
		boost::bind(&tag_import_command::save_preferences, _1, boost::ref(history_node)));
}

void import_command_history_load(const structured_resource_node& node)
{
	try
	{
		structured_resource_node const& history_node = node[L"TAG_IMPORT_HISTORY"];

		for (structured_resource_node::const_iterator iter = history_node.get_first_child(L"TAG_IMPORT_COMMAND"); iter; ++iter)
		{
			CString path;

			(*iter)[L"PATH"] >> path;

			CString tag_name;
			const tag_group* group;

			if (path_to_name_and_group(path, tag_name, &group) && tag_has_import_class(group->group_tag))
			{
				boost::shared_ptr<importer> import_class = get_import_class(group->group_tag);

				import_class->load_preferences((*iter)[L"IMPORT_CLASS"]);
				tag_import_command_history_globals.commands.push_back(boost::shared_ptr<tag_import_command>(match_debug_new(131) tag_import_command(tag_name, group->group_tag, import_class)));
			}
		}
	}
	catch (...)
	{
	}
}
