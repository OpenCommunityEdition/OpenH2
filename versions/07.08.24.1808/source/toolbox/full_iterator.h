#ifndef __FULL_ITERATOR_H__
#define __FULL_ITERATOR_H__
#pragma once

/* ---------- types */

/* visits all elements of a standard container: for (full_iterator<container> iter(elements.begin(), elements.end()); iter; ++iter) */
template<typename t_container>
struct full_iterator
{
	typedef typename t_container::iterator iterator;
	typedef typename t_container::reference reference;

	full_iterator(iterator first, iterator last) :
		current(first),
		last(last)
	{
	}

	operator void const *() const
	{
		return current != last ? this : NULL;
	}

	full_iterator &operator++()
	{
		++current;

		return *this;
	}

	reference operator*() const
	{
		return *current;
	}

	iterator const &operator->() const
	{
		return current;
	}

	iterator current;
	iterator last;
};

/* the same for elements that do not change */
template<typename t_container>
struct full_const_iterator
{
	typedef typename t_container::const_iterator iterator;
	typedef typename t_container::const_reference reference;

	full_const_iterator(iterator first, iterator last) :
		current(first),
		last(last)
	{
	}

	operator void const *() const
	{
		return current != last ? this : NULL;
	}

	full_const_iterator &operator++()
	{
		++current;

		return *this;
	}

	reference operator*() const
	{
		return *current;
	}

	iterator const &operator->() const
	{
		return current;
	}

	iterator current;
	iterator last;
};

#endif // __FULL_ITERATOR_H__
