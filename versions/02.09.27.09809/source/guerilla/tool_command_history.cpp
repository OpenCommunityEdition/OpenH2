/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/structured_resource.h"
#include "guerilla/structured_resource_windows.h"
#include "guerilla/tool_command_history.h"
#include "tool/import_classes.h"

#include <algorithm>
#include <deque>
#include <iterator>

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE ".\\tool_command_history.cpp"

/* ---------- types */

// an iterator over the numbers themselves
template<typename type>
class self_iterator : public std::iterator<std::random_access_iterator_tag, type>
{
public:
	self_iterator(type value) :
		m_value(value)
	{
	}

	type operator*() const
	{
		return m_value;
	}

	self_iterator& operator++()
	{
		++m_value;

		return *this;
	}

	bool operator==(self_iterator const& other) const
	{
		return m_value == other.m_value;
	}

	bool operator!=(self_iterator const& other) const
	{
		return m_value != other.m_value;
	}

private:
	type m_value;
};

struct tool_command_history_globals_definition
{
public:
	tool_command_history_globals_definition()
	{
		mru_order.resize(NUMBER_OF_IMPORT_CLASSES);
		std::copy(self_iterator<unsigned int>(0), self_iterator<unsigned int>(NUMBER_OF_IMPORT_CLASSES), mru_order.begin());
	}

	long get_count() const
	{
		return mru_order.size();
	}

	import_class const* get_class(long mru_index) const
	{
		return import_classes[command_index_from_mru_index(mru_index)];
	}

	void get_arguments(long mru_index, CStringArray* result) const
	{
		result->Copy(arguments[command_index_from_mru_index(mru_index)]);
	}

	void set_last_used(CString verb, CStringArray const& new_arguments)
	{
		long command_index = command_index_from_verb(verb);

		mru_order.erase(std::find(mru_order.begin(), mru_order.end(), command_index));
		mru_order.push_front(command_index);
		arguments[command_index].Copy(new_arguments);
	}

	void save_preferences(structured_resource_node& node) const
	{
		structured_resource_node& history_node = node["TOOL_COMMAND_HISTORY"];
		long count = get_count();

		for (long mru_index = 0; mru_index < count; mru_index++)
		{
			long command_index = command_index_from_mru_index(mru_index);
			structured_resource_node::iterator iter = history_node.add_child("TOOL_COMMAND");

			if (iter)
			{
				import_class const* command_class = get_class(mru_index);

				(*iter)["VERB"] << command_class->verb;

				long argument_count = arguments[command_index].GetSize();

				for (long argument_index = 0; argument_index < argument_count; argument_index++)
				{
					structured_resource_node::iterator argument_iter = (*iter).add_child("ARGUMENT");

					*argument_iter << arguments[command_index].GetAt(argument_index);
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
			structured_resource_node const& history_node = node["TOOL_COMMAND_HISTORY"];
			structured_resource_node::const_iterator iter;

			for (iter = history_node.get_first_child("TOOL_COMMAND"); iter; ++iter)
			{
				try
				{
					CString verb;

					(*iter)["VERB"] >> verb;

					long command_index = command_index_from_verb(verb);

					if (command_index != NONE && BIT_VECTOR_TEST_FLAG(command_bit_vector, command_index))
					{
						mru_order.push_back(command_index);
						BIT_VECTOR_SET_FLAG(command_bit_vector, command_index, false);
						arguments[command_index].RemoveAll();

						structured_resource_node::const_iterator argument_iter;

						for (argument_iter = (*iter).get_first_child("ARGUMENT"); argument_iter; ++argument_iter)
						{
							CString argument;

							*argument_iter >> argument;
							arguments[command_index].Add(argument);
						}
					}
				}
				catch (...)
				{
				}
			}
		}
		catch (...)
		{
		}

		for (long command_index = 0; command_index < NUMBER_OF_IMPORT_CLASSES; command_index++)
		{
			if (BIT_VECTOR_TEST_FLAG(command_bit_vector, command_index))
			{
				mru_order.push_back(command_index);
			}
		}
	}

private:
	long command_index_from_mru_index(long mru_index) const
	{
		match_assert(THIS_FILE, 166, IN_RANGE(mru_index, 0, mru_order.size()-1));

		long command_index = mru_order[mru_index];

		match_assert(THIS_FILE, 170, IN_RANGE(command_index, 0, NUMBER_OF_IMPORT_CLASSES-1));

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

		return command_index == NUMBER_OF_IMPORT_CLASSES ? NONE : command_index;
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
