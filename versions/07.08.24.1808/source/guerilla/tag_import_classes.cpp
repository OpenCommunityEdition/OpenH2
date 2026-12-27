/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "guerilla/structured_resource.h"
#include "guerilla/tag_import_classes.h"
#include "guerilla/tag_import_interfaces.h"
#include "math/real_math.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"

#include <algorithm>
#include <deque>
#include <map>

#include <boost/bind.hpp>
#include <boost/shared_ptr.hpp>

/* ---------- constants */

// the file has another name in 2007
#undef THIS_FILE
#define THIS_FILE ".\\tag_import_definitions.cpp"

/* ---------- types */

class simple_directory_importer;

/* a kind of tag that the tool makes from the files of a directory */
struct simple_import_definition
{
	typedef simple_directory_importer importer_type;
	typedef CString (*argument_proc)(simple_import_definition const* definition, char const* tag_name, unsigned long group_tag, long selection);

	wchar_t const* name;
	unsigned long group_tag;
	argument_proc get_argument;
	long option_count;
	char const** options;
};

class simple_directory_importer : public importer
{
public:
	simple_directory_importer(simple_import_definition const* definition) :
		m_definition(definition),
		m_selection(0),
		m_enabled(true)
	{
	}

	virtual void save_preferences(structured_resource_node& node)
	{
		structured_resource_node::iterator self_node = node.add_child(m_definition->name);

		(*self_node)[L"ENABLED"] << m_enabled;
		(*self_node)[L"SELECTION"] << m_selection;
	}

	virtual void load_preferences(structured_resource_node const& node)
	{
		structured_resource_node::const_iterator self_node = node.get_first_child(m_definition->name);

		if (self_node)
		{
			(*self_node)[L"ENABLED"] >> m_enabled;
			(*self_node)[L"SELECTION"] >> m_selection;
		}
	}

	virtual void dump_parameters(char const* tag_name, unsigned long group_tag, import_parameters* parameters)
	{
		if (m_enabled)
		{
			parameters->add_argument(m_definition->get_argument(m_definition, tag_name, group_tag, m_definition->option_count ? m_selection : NONE));
		}
	}

	virtual void get_options(char const* tag_name, unsigned long group_tag, boost::shared_ptr<import_options> options, bool enabled)
	{
		if (!enabled)
		{
			wchar_t name_wide[MAX_PATH];

			if (!MultiByteToWideChar(CP_UTF8, 0, tag_group_get(group_tag)->name, -1, name_wide, NUMBEROF(name_wide)))
			{
				match_assert(THIS_FILE, 164, false);
			}

			options = options->add_option_group(_import_option_label, c_string_converter(group_tag != m_definition->group_tag ? name_wide : m_definition->name).get_wide(), NULL, false);
			options->set_option_label(c_string_converter(tag_name).get_wide());
			m_enabled = true;
		}

		if (m_definition->option_count)
		{
			boost::shared_ptr<import_options> option = options->add_option_group(_import_option_list, c_string_converter(m_definition->name).get_wide(), &m_enabled, false);

			option->set_option_list(m_definition->options, m_definition->option_count, &m_selection);
		}
		else
		{
			options->add_option_group(_import_option_group, c_string_converter(m_definition->name).get_wide(), &m_enabled, false);
		}
	}

private:
	simple_import_definition const* m_definition;
	long m_selection;
	bool m_enabled;
};

class import_class_factory
{
public:
	virtual boost::shared_ptr<importer> create() = 0;
	virtual bool matches_tag(unsigned long group_tag) = 0;
};

template<class definition_type>
class import_class_factory_impl : public import_class_factory
{
public:
	import_class_factory_impl(definition_type const* definition) :
		m_definition(definition)
	{
	}

	virtual boost::shared_ptr<importer> create()
	{
		return boost::shared_ptr<importer>(new typename definition_type::importer_type(m_definition));
	}

	virtual bool matches_tag(unsigned long group_tag)
	{
		return m_definition->group_tag == group_tag;
	}

private:
	definition_type const* m_definition;
};

struct import_factory_list : public std::deque<boost::shared_ptr<import_class_factory> >
{
	import_factory_list()
	{
	}

	import_factory_list(import_factory_list& other)
	{
		swap(other);
	}

	import_factory_list& operator<<(boost::shared_ptr<import_class_factory> factory)
	{
		push_back(factory);

		return *this;
	}
};

/* ---------- prototypes */

CString animation_arg_from_tag(simple_import_definition const* definition, char const* tag_name, unsigned long group_tag, long selection);
CString bitmaps_arg_from_tag(simple_import_definition const* definition, char const* tag_name, unsigned long group_tag, long selection);
CString model_arg_from_tag(simple_import_definition const* definition, char const* tag_name, unsigned long group_tag, long selection);
CString render_model_arg_from_tag(simple_import_definition const* definition, char const* tag_name, unsigned long group_tag, long selection);
CString collision_model_arg_from_tag(simple_import_definition const* definition, char const* tag_name, unsigned long group_tag, long selection);
CString physics_arg_from_tag(simple_import_definition const* definition, char const* tag_name, unsigned long group_tag, long selection);
CString physics_model_arg_from_tag(simple_import_definition const* definition, char const* tag_name, unsigned long group_tag, long selection);

boost::shared_ptr<import_class_factory_impl<simple_import_definition> > get_factory_from_definition(simple_import_definition const& definition);

/* ---------- globals */

char const* animation_import_option_names[] =
{
	"model-animations",
	"model-animations-uncompressed"
};

simple_import_definition animation_import_definition =
{
	L"#name",
	'jmad',
	animation_arg_from_tag,
	NUMBEROF(animation_import_option_names),
	animation_import_option_names
};

char const* bitmaps_import_option_names[] =
{
	"bitmaps",
	"bitmaps-debug"
};

simple_import_definition bitmaps_import_definition =
{
	L"#name",
	'bitm',
	bitmaps_arg_from_tag,
	NUMBEROF(bitmaps_import_option_names),
	bitmaps_import_option_names
};

char const* model_import_option_names[] =
{
	"bulk-import-model-folder"
};

simple_import_definition model_import_definition =
{
	L"#name",
	'hlmt',
	model_arg_from_tag,
	NUMBEROF(model_import_option_names),
	model_import_option_names
};

char const* render_model_import_option_names[] =
{
	"render"
};

simple_import_definition render_model_import_definition =
{
	L"#name",
	'mode',
	render_model_arg_from_tag,
	NUMBEROF(render_model_import_option_names),
	render_model_import_option_names
};

char const* collision_model_import_option_names[] =
{
	"collision"
};

simple_import_definition collision_model_import_definition =
{
	L"#name",
	'coll',
	collision_model_arg_from_tag,
	NUMBEROF(collision_model_import_option_names),
	collision_model_import_option_names
};

char const* physics_import_option_names[] =
{
	"old-physics"
};

simple_import_definition physics_import_definition =
{
	L"#name",
	'phys',
	physics_arg_from_tag,
	NUMBEROF(physics_import_option_names),
	physics_import_option_names
};

char const* physics_model_import_option_names[] =
{
	"physics"
};

simple_import_definition physics_model_import_definition =
{
	L"#name",
	'phmo',
	physics_model_arg_from_tag,
	NUMBEROF(physics_model_import_option_names),
	physics_model_import_option_names
};

import_factory_list global_import_class_list(import_factory_list()
	<< get_factory_from_definition(animation_import_definition)
	<< get_factory_from_definition(bitmaps_import_definition)
	<< get_factory_from_definition(model_import_definition)
	<< get_factory_from_definition(physics_import_definition));

/* ---------- code */

/* own name; edit_grid_field_editor.cpp has the same function */
template<typename t_type>
inline bool in_range(t_type const& value, t_type const& minimum, t_type const& maximum)
{
	return minimum <= value && value <= maximum;
}

CString tag_name_get_path(char const* tag_name)
{
	char const* name = tag_name_strip_path(tag_name);
	CString retval;

	if (name == tag_name)
	{
		retval = ".";
	}
	else
	{
		retval = CString(tag_name, name - 1 - tag_name);
	}

	return retval;
}

CString animation_arg_from_tag(simple_import_definition const* definition, char const* tag_name, unsigned long group_tag, long selection)
{
	CString retval(_T(""));

	if (in_range(selection, 0l, definition->option_count) && group_tag == 'jmad')
	{
		retval.Format(_T("%s \"%s\""), CString(definition->options[selection]), tag_name_get_path(tag_name));
	}

	return retval;
}

CString bitmaps_arg_from_tag(simple_import_definition const* definition, char const* tag_name, unsigned long group_tag, long selection)
{
	CString retval(_T(""));

	if (in_range(selection, 0l, definition->option_count) && group_tag == 'bitm')
	{
		retval.Format(_T("%s \"%s\""), CString(definition->options[selection]), tag_name_get_path(tag_name));
	}

	return retval;
}

CString model_arg_from_tag(simple_import_definition const* definition, char const* tag_name, unsigned long group_tag, long selection)
{
	CString retval(_T(""));

	if (in_range(selection, 0l, definition->option_count) && group_tag == 'hlmt')
	{
		retval.Format(_T("%s \"%s\""), CString(definition->options[selection]), tag_name_get_path(tag_name));
	}

	return retval;
}

CString render_model_arg_from_tag(simple_import_definition const* definition, char const* tag_name, unsigned long group_tag, long selection)
{
	CString retval(_T(""));

	if (in_range(selection, 0l, definition->option_count) && group_tag == 'mode')
	{
		retval.Format(_T("%s \"%s\""), CString(definition->options[selection]), tag_name_get_path(tag_name));
	}

	return retval;
}

CString collision_model_arg_from_tag(simple_import_definition const* definition, char const* tag_name, unsigned long group_tag, long selection)
{
	CString retval(_T(""));

	if (in_range(selection, 0l, definition->option_count) && group_tag == 'coll')
	{
		retval.Format(_T("%s \"%s\""), CString(definition->options[selection]), tag_name_get_path(tag_name));
	}

	return retval;
}

CString physics_arg_from_tag(simple_import_definition const* definition, char const* tag_name, unsigned long group_tag, long selection)
{
	CString retval(_T(""));

	if (in_range(selection, 0l, definition->option_count) && group_tag == 'phys')
	{
		retval.Format(_T("%s \"%s\""), CString(definition->options[selection]), tag_name_get_path(tag_name));
	}

	return retval;
}

CString physics_model_arg_from_tag(simple_import_definition const* definition, char const* tag_name, unsigned long group_tag, long selection)
{
	CString retval(_T(""));

	if (in_range(selection, 0l, definition->option_count) && group_tag == 'phmo')
	{
		retval.Format(_T("%s \"%s\""), CString(definition->options[selection]), tag_name_get_path(tag_name));
	}

	return retval;
}

bool tag_has_import_class(unsigned long group_tag)
{
	import_factory_list::iterator end = global_import_class_list.end();
	import_factory_list::iterator iter = std::find_if(global_import_class_list.begin(), end, boost::bind(&import_class_factory::matches_tag, _1, group_tag));

	return iter != end;
}

boost::shared_ptr<importer> get_import_class(unsigned long group_tag)
{
	import_factory_list::iterator end = global_import_class_list.end();
	import_factory_list::iterator iter = std::find_if(global_import_class_list.begin(), end, boost::bind(&import_class_factory::matches_tag, _1, group_tag));

	return iter != end ? (*iter)->create() : boost::shared_ptr<importer>(static_cast<importer*>(NULL));
}

boost::shared_ptr<import_class_factory_impl<simple_import_definition> > get_factory_from_definition(simple_import_definition const& definition)
{
	static std::map<simple_import_definition const*, boost::shared_ptr<import_class_factory_impl<simple_import_definition> > > factories;
	boost::shared_ptr<import_class_factory_impl<simple_import_definition> >& factory = factories[&definition];

	if (factory.get() == NULL)
	{
		factory.reset(new import_class_factory_impl<simple_import_definition>(&definition));
	}

	return factory;
}
