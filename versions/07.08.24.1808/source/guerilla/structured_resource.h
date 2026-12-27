#ifndef __STRUCTURED_RESOURCE_H__
#define __STRUCTURED_RESOURCE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include <exception>
#include <string>
#include <boost/utility.hpp>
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

		const_iterator(wchar_t const* name, boost::shared_ptr<structured_resource_node const> node) :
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

		structured_resource_node const* operator->()
		{
			if (m_node.get())
			{
				return m_node.get();
			}

			throw std::exception("node does not exist");
		}

		bool operator!=(const_iterator const& other) const
		{
			return m_node.get() != other.m_node.get();
		}

		operator void const*() const
		{
			return m_node.get();
		}

	private:
		std::wstring m_name;
		boost::shared_ptr<structured_resource_node const> m_node;
	};

	class iterator
	{
	public:
		iterator()
		{
		}

		iterator(wchar_t const* name, boost::shared_ptr<structured_resource_node> node) :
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

		structured_resource_node* operator->()
		{
			if (m_node.get())
			{
				return m_node.get();
			}

			throw std::exception("node does not exist");
		}

		bool operator!=(iterator const& other) const
		{
			return m_node.get() != other.m_node.get();
		}

		operator void const*() const
		{
			return m_node.get();
		}

	private:
		std::wstring m_name;
		boost::shared_ptr<structured_resource_node> m_node;
	};

	virtual ~structured_resource_node()
	{
	}

	virtual structured_resource_node& operator[](wchar_t const* name) = 0;
	virtual structured_resource_node const& operator[](wchar_t const* name) const = 0;
	virtual iterator add_child(wchar_t const* name) = 0;
	virtual iterator get_first_child(wchar_t const* name) = 0;
	virtual const_iterator get_first_child(wchar_t const* name) const = 0;
	virtual boost::shared_ptr<structured_resource_node> get_sibling(wchar_t const* name) = 0;
	virtual boost::shared_ptr<structured_resource_node const> get_sibling(wchar_t const* name) const = 0;
	virtual void store_datum(_variant_t const& datum) = 0;
	virtual _variant_t retrieve_datum() const = 0;
};

/* reads nodes that do not have to exist */
class structured_resource_node_reader
{
public:
	/* a child of a node, or nothing */
	class child
	{
	public:
		child()
		{
		}

		child(structured_resource_node const& node, wchar_t const* name) :
			m_iterator(node.get_first_child(name))
		{
		}

		child operator[](wchar_t const* name)
		{
			return m_iterator ? child(*m_iterator, name) : child();
		}

		/* the datum of the node, or zero if there is none */
		template<typename t_type>
		child& operator>>(t_type& value)
		{
			if (m_iterator)
			{
				*m_iterator >> value;
			}
			else
			{
				value = t_type();
			}

			return *this;
		}

	private:
		structured_resource_node::const_iterator m_iterator;
	};

	structured_resource_node_reader(structured_resource_node const& node) :
		m_node(&node)
	{
	}

	child operator[](wchar_t const* name) const
	{
		return child(*m_node, name);
	}

private:
	structured_resource_node const* m_node;
};

class structured_resource_document : private boost::noncopyable
{
public:
	structured_resource_document(wchar_t const* file_name);
	~structured_resource_document();

	structured_resource_node const* load_data() const;
	structured_resource_node& edit_data();

	/* the data of the file, or new data if there is none */
	structured_resource_node& edit_existing_data();
	CString get_xml_text() const;
	void save_data();

private:
	class implementation;

	boost::scoped_ptr<implementation> m_implementation;
};

/* ---------- prototypes */

structured_resource_node& operator<<(structured_resource_node& node, bool value);
structured_resource_node& operator<<(structured_resource_node& node, char value);
structured_resource_node& operator<<(structured_resource_node& node, unsigned char value);
structured_resource_node& operator<<(structured_resource_node& node, short value);
structured_resource_node& operator<<(structured_resource_node& node, unsigned short value);
structured_resource_node& operator<<(structured_resource_node& node, long value);
structured_resource_node& operator<<(structured_resource_node& node, unsigned long value);
structured_resource_node& operator<<(structured_resource_node& node, int value);
structured_resource_node& operator<<(structured_resource_node& node, unsigned int value);
structured_resource_node& operator<<(structured_resource_node& node, float value);
structured_resource_node& operator<<(structured_resource_node& node, double value);
structured_resource_node& operator<<(structured_resource_node& node, char const* value);

structured_resource_node const& operator>>(structured_resource_node const& node, bool& value);
structured_resource_node const& operator>>(structured_resource_node const& node, char& value);
structured_resource_node const& operator>>(structured_resource_node const& node, unsigned char& value);
structured_resource_node const& operator>>(structured_resource_node const& node, short& value);
structured_resource_node const& operator>>(structured_resource_node const& node, unsigned short& value);
structured_resource_node const& operator>>(structured_resource_node const& node, long& value);
structured_resource_node const& operator>>(structured_resource_node const& node, unsigned long& value);
structured_resource_node const& operator>>(structured_resource_node const& node, int& value);
structured_resource_node const& operator>>(structured_resource_node const& node, unsigned int& value);
structured_resource_node const& operator>>(structured_resource_node const& node, CString& value);
structured_resource_node const& operator>>(structured_resource_node const& node, float& value);
structured_resource_node const& operator>>(structured_resource_node const& node, double& value);

#endif // __STRUCTURED_RESOURCE_H__
