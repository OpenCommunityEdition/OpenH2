#ifndef __ENUM_ITEMS_H__
#define __ENUM_ITEMS_H__
#pragma once

/* ---------- types */

struct enum_definition;

/* 0x567ce0-0x567f50 in guerilla: no assertion names the file, and these names are made up */
struct s_enum_item
{
	char const* name;
	long value;
};

struct s_enum_item_list
{
	long count;
	s_enum_item const* items;
};

/* the values of an enum as a list shows them: some enums have a table with another order */
class c_enum_items
{
public:
	c_enum_items() :
		m_definition(NULL),
		m_list(NULL)
	{
	}

	c_enum_items(enum_definition const* definition);

	void set_definition(enum_definition const* definition);
	long get_count() const;
	char const* get_name(long item_index) const;
	long get_item_index(long value) const;
	long get_value(long item_index) const;

private:
	enum_definition const* m_definition;
	s_enum_item_list const* m_list;
};

#endif // __ENUM_ITEMS_H__
