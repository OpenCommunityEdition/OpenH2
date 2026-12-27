#ifndef __FIXED_MAP_H__
#define __FIXED_MAP_H__
#pragma once

/* ---------- headers */

#include <algorithm>
#include <functional>

/* ---------- types */

template<typename t_value, typename t_member, typename t_compare>
class member_compare_t
{
public:
	member_compare_t(t_member t_value::* member) :
		m_member(member)
	{
	}

	bool operator()(const t_value& a, const t_value& b) const
	{
		return t_compare()(a.*m_member, b.*m_member);
	}

	bool operator()(const t_value& a, const t_member& b) const
	{
		return t_compare()(a.*m_member, b);
	}

	/* asked for by the library of Visual C++ 2005 when it checks the order */
	bool operator()(const t_member& a, const t_value& b) const
	{
		return t_compare()(a, b.*m_member);
	}

private:
	t_member t_value::* m_member;
};

template<typename t_value, typename t_member, typename t_compare>
member_compare_t<t_value, t_member, t_compare> member_compare(t_member t_value::* member, t_compare compare)
{
	return member_compare_t<t_value, t_member, t_compare>(member);
}

// a sorted map over a static array, which ends with the element that has the terminator as its key
template<typename t_key, typename t_mapped, typename t_compare = std::less<t_key> >
class fixed_map
{
public:
	struct value_type
	{
		t_key key;
		t_mapped value;
	};

	fixed_map(value_type* values, const t_mapped& default_value, const t_key& terminator) :
		m_default_value(default_value),
		m_terminator(terminator),
		m_begin(values),
		m_end(values)
	{
		while (m_end->key != m_terminator)
		{
			m_end++;
		}
		std::sort(m_begin, m_end, member_compare(&value_type::key, t_compare()));
	}

	const t_mapped& get(const t_key& key) const
	{
		value_type* value = std::lower_bound(m_begin, m_end, key, member_compare(&value_type::key, t_compare()));

		return value != m_end && !t_compare()(key, value->key) ? value->value : m_default_value;
	}

private:
	t_mapped m_default_value;
	t_key m_terminator;
	value_type* m_begin;
	value_type* m_end;
};

#endif // __FIXED_MAP_H__
