/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/counting_iterator.h"
#include "guerilla/structured_resource.h"
#include "guerilla/structured_resource_windows.h"
#include "guerilla/tool_command_history.h"
#include "tool/import_classes.h"

#include <algorithm>
#include <deque>
#include <exception>
#include <iterator>

/* ---------- constants */

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\tool_command_history.cpp";

#define SOURCE_FILE ".\\tool_command_history.cpp"

/* ---------- types */

/* this file has a second function next to that of counting_iterator.h */
inline counting_iterator make_counting_iterator(unsigned int const& value)
{
	return counting_iterator(value);
}

struct tool_command_history_globals_definition
{
public:
	tool_command_history_globals_definition()
	{
		mru_order.resize(NUMBER_OF_IMPORT_CLASSES);
		reset_order();
	}

	long get_count() const
	{
		return mru_order.size();
	}

	import_class const* get_class(long mru_index) const
	{
		long command_index = command_index_from_mru_index(mru_index);

		return import_classes[command_index];
	}

	void get_arguments(long mru_index, CStringArray* result) const
	{
		long command_index = command_index_from_mru_index(mru_index);

		result->Copy(arguments[command_index]);
	}

	void set_last_used(CString verb, CStringArray const& new_arguments)
	{
		long command_index = command_index_from_verb(verb);

		mru_order.erase(std::find(mru_order.begin(), mru_order.end(), command_index));
		mru_order.push_front(command_index);
		arguments[command_index].Copy(new_arguments);

		return;
	}

	void save_preferences(structured_resource_node& node) const
	{
		structured_resource_node& history_node = node[L"TOOL_COMMAND_HISTORY"];
		long count = mru_order.size();

		for (long mru_index = 0; mru_index < count; mru_index++)
		{
			long command_index = command_index_from_mru_index(mru_index);
			structured_resource_node::iterator iter = history_node.add_child(L"TOOL_COMMAND");

			if (iter)
			{
				import_class const* command_class = get_class(mru_index);

				// there is no `operator<<` for wide strings: the original stores whether there is a verb
				(*iter)[L"VERB"] << command_class->verb;

				CStringArray const& command_arguments = arguments[command_index];
				long argument_count = command_arguments.GetSize();

				for (long argument_index = 0; argument_index < argument_count; argument_index++)
				{
					structured_resource_node::iterator argument_iter = iter->add_child(L"ARGUMENT");

					*argument_iter << command_arguments[argument_index];
				}
			}
		}
	}

	void load_preferences(structured_resource_node const& node)
	{
		long command_bit_vector[BIT_VECTOR_SIZE_IN_LONGS(NUMBER_OF_IMPORT_CLASSES)];

		mru_order.clear();
		csmemset(command_bit_vector, NONE, sizeof(command_bit_vector));

		try
		{
			structured_resource_node const& history_node = node[L"TOOL_COMMAND_HISTORY"];
			structured_resource_node::const_iterator iter;

			for (iter = history_node.get_first_child(L"TOOL_COMMAND"); iter; ++iter)
			{
				try
				{
					CString verb;

					(*iter)[L"VERB"] >> verb;

					long command_index = command_index_from_verb(verb);

					if (command_index != NONE && BIT_VECTOR_TEST_FLAG(match_assert_return(SOURCE_FILE, 47, command_bit_vector), command_index))
					{
						mru_order.push_back(command_index);
						BIT_VECTOR_SET_FLAG(match_assert_return(SOURCE_FILE, 50, command_bit_vector), command_index, false);
						arguments[command_index].RemoveAll();

						structured_resource_node::const_iterator argument_iter;

						for (argument_iter = iter->get_first_child(L"ARGUMENT"); argument_iter; ++argument_iter)
						{
							CString argument;

							*argument_iter >> argument;
							arguments[command_index].Add(argument);
						}
					}
				}
				catch (std::exception const&)
				{
				}
			}
		}
		catch (std::exception const&)
		{
		}

		for (long command_index = 0; command_index < NUMBER_OF_IMPORT_CLASSES; command_index++)
		{
			if (BIT_VECTOR_TEST_FLAG(match_assert_return(SOURCE_FILE, 80, command_bit_vector), command_index))
			{
				mru_order.push_back(command_index);
			}
		}
	}

private:
	void reset_order()
	{
		std::copy(make_counting_iterator(0U), make_counting_iterator(NUMBER_OF_IMPORT_CLASSES), mru_order.begin());
	}

	long command_index_from_mru_index(long mru_index) const
	{
		match_assert(SOURCE_FILE, 169, IN_RANGE(mru_index, 0, mru_order.size()-1));

		long command_index = mru_order[mru_index];

		match_assert(SOURCE_FILE, 173, IN_RANGE(command_index, 0, NUMBER_OF_IMPORT_CLASSES-1));

		return command_index;
	}

	long command_index_from_verb(CString verb)
	{
		long command_index;

		for (command_index = 0; command_index < NUMBER_OF_IMPORT_CLASSES; command_index++)
		{
			if (verb.CompareNoCase(import_classes[command_index]->verb) == 0)
			{
				break;
			}
		}

		if (command_index == NUMBER_OF_IMPORT_CLASSES)
		{
			command_index = NONE;
		}

		return command_index;
	}

	CStringArray arguments[NUMBER_OF_IMPORT_CLASSES];
	std::deque<long> mru_order;
};

/* ---------- globals */

tool_command_history_globals_definition tool_command_history_globals;

/* ---------- code */

long tool_command_history_get_count()
{
	return tool_command_history_globals.get_count();
}

import_class const* tool_command_history_get_class(long mru_index)
{
	return tool_command_history_globals.get_class(mru_index);
}

void tool_command_history_get_arguments(long mru_index, CStringArray* arguments)
{
	tool_command_history_globals.get_arguments(mru_index, arguments);
}

void tool_command_history_save(structured_resource_node& node)
{
	tool_command_history_globals.save_preferences(node);
}

void tool_command_history_load(structured_resource_node const& node)
{
	tool_command_history_globals.load_preferences(node);
}

void tool_command_history_set_last_used(CString verb, CStringArray const& arguments)
{
	tool_command_history_globals.set_last_used(verb, arguments);
}
