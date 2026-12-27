#ifndef __STRUCTURED_RESOURCE_H__
#define __STRUCTURED_RESOURCE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include <exception>
#include <string>
#include <boost/scoped_ptr.hpp>
#include <boost/shared_ptr.hpp>

/* ---------- types */

class _variant_t;

class structured_resource_node
{
public:
	class const_iterator
	{
	public:
		const_iterator()
		{
		}

		const_iterator(char const* name, boost::shared_ptr<structured_resource_node const> node) :
			m_name(name),
			m_node(node)
		{
		}

		const_iterator& operator=(const_iterator const& other)
		{
			m_node = other.m_node;
			m_name = other.m_name;

			return *this;
		}

		const_iterator& operator++()
		{
			if (m_node.get())
			{
				m_node = m_node->get_sibling(m_name.c_str());
			}

			return *this;
		}

		structured_resource_node const& operator*()
		{
			if (m_node.get())
			{
				return *m_node;
			}

			throw std::exception("node does not exist");
		}

		bool operator!=(const_iterator const& other) const
		{
			return m_node.get() != other.m_node.get();
		}

		operator bool() const
		{
			return m_node.get() != NULL;
		}

	private:
		std::string m_name;
		boost::shared_ptr<structured_resource_node const> m_node;
	};

	class iterator
	{
	public:
		iterator()
		{
		}

		iterator(char const* name, boost::shared_ptr<structured_resource_node> node) :
			m_name(name),
			m_node(node)
		{
		}

		iterator& operator=(iterator const& other)
		{
			m_node = other.m_node;
			m_name = other.m_name;

			return *this;
		}

		iterator& operator++()
		{
			if (m_node.get())
			{
				m_node = m_node->get_sibling(m_name.c_str());
			}

			return *this;
		}

		structured_resource_node& operator*()
		{
			if (m_node.get())
			{
				return *m_node;
			}

			throw std::exception("node does not exist");
		}

		bool operator!=(iterator const& other) const
		{
			return m_node.get() != other.m_node.get();
		}

		operator bool() const
		{
			return m_node.get() != NULL;
		}

	private:
		std::string m_name;
		boost::shared_ptr<structured_resource_node> m_node;
	};

	virtual ~structured_resource_node()
	{
	}

	virtual structured_resource_node& operator[](char const* name) = 0;
	virtual structured_resource_node const& operator[](char const* name) const = 0;
	virtual iterator add_child(char const* name) = 0;
	virtual iterator get_first_child(char const* name) = 0;
	virtual const_iterator get_first_child(char const* name) const = 0;
	virtual boost::shared_ptr<structured_resource_node> get_sibling(char const* name) = 0;
	virtual boost::shared_ptr<structured_resource_node const> get_sibling(char const* name) const = 0;
	virtual void store_datum(_variant_t const& datum) = 0;
	virtual _variant_t retrieve_datum() const = 0;
};

class structured_resource_document
{
public:
	structured_resource_document(char const* file_name);
	~structured_resource_document();

	structured_resource_node const* load_data() const;
	structured_resource_node& edit_data();
	void save_data();

private:
	class implementation;

	boost::scoped_ptr<implementation> m_implementation;
};

/* ---------- prototypes */

structured_resource_node& operator<<(structured_resource_node& node, bool value);
structured_resource_node& operator<<(structured_resource_node& node, short value);
structured_resource_node& operator<<(structured_resource_node& node, long value);
structured_resource_node& operator<<(structured_resource_node& node, unsigned long value);
structured_resource_node& operator<<(structured_resource_node& node, int value);
structured_resource_node& operator<<(structured_resource_node& node, unsigned int value);
structured_resource_node& operator<<(structured_resource_node& node, char const* value);

structured_resource_node const& operator>>(structured_resource_node const& node, bool& value);
structured_resource_node const& operator>>(structured_resource_node const& node, short& value);
structured_resource_node const& operator>>(structured_resource_node const& node, long& value);
structured_resource_node const& operator>>(structured_resource_node const& node, unsigned long& value);
structured_resource_node const& operator>>(structured_resource_node const& node, int& value);
structured_resource_node const& operator>>(structured_resource_node const& node, unsigned int& value);
structured_resource_node const& operator>>(structured_resource_node const& node, CString& value);

#endif // __STRUCTURED_RESOURCE_H__
