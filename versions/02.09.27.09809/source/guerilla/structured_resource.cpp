/* ---------- headers */

#include "stdafx.h"
#include "guerilla/structured_resource.h"
#include <map>
#include <msxml2.h>
#include <comdef.h>
#include <comdefsp.h>
#include <shlwapi.h>

/* ---------- constants */

/* __FILE__ in the original: sapien's project named this file by its path, guerilla's by its bare name */
#ifdef SAPIEN_BUILD
#define THIS_FILE "\\halo2\\source\\guerilla\\structured_resource.cpp"
#else
#define THIS_FILE ".\\structured_resource.cpp"
#endif

/* ---------- types */

class structured_resource_node_implementation : public structured_resource_node
{
public:
	structured_resource_node_implementation(IXMLDOMElementPtr new_element) :
		m_element(new_element)
	{
		match_assert(THIS_FILE, 37, new_element.GetInterfacePtr());
	}

	virtual structured_resource_node& operator[](char const* name)
	{
		if (!get_node_ref(name, true).get())
		{
			add_child(name);
		}

		structured_resource_node* node = get_node_ref(name, false).get();

		match_assert(THIS_FILE, 49, node);

		return *node;
	}

	virtual structured_resource_node const& operator[](char const* name) const
	{
		structured_resource_node const* node = get_node_ref(name, false).get();

		if (!node)
		{
			throw std::exception("node does not exist");
		}

		return *node;
	}

	virtual iterator add_child(char const* name)
	{
		IXMLDOMElementPtr new_element;
		IXMLDOMNodeListPtr node_list;
		IXMLDOMDocumentPtr doc;

		m_element->get_ownerDocument(&doc);
		match_assert(THIS_FILE, 71, doc.GetInterfacePtr());

		structured_resource_node_implementation* first_child = get_node_ref(name, true).get();

		doc->createElement(bstr_t(name), &new_element);
		m_element->appendChild(new_element, NULL);

		return iterator(name, first_child == NULL ? get_node_ref(name, true) :
			boost::shared_ptr<structured_resource_node_implementation>(new structured_resource_node_implementation(new_element)));
	}

	virtual iterator get_first_child(char const* name)
	{
		return iterator(name, get_node_ref(name, true));
	}

	virtual const_iterator get_first_child(char const* name) const
	{
		return const_iterator(name, get_node_ref(name, true));
	}

	virtual boost::shared_ptr<structured_resource_node> get_sibling(char const* name)
	{
		boost::shared_ptr<structured_resource_node_implementation> ptr = find_sibling();

		while (ptr.get() && !ptr->match_name(name))
		{
			ptr = ptr->find_sibling();
		}

		return ptr;
	}

	virtual boost::shared_ptr<structured_resource_node const> get_sibling(char const* name) const
	{
		boost::shared_ptr<structured_resource_node_implementation> ptr = find_sibling();

		while (ptr.get() && !ptr->match_name(name))
		{
			ptr = ptr->find_sibling();
		}

		return ptr;
	}

	virtual void store_datum(variant_t const& datum)
	{
		m_element->put_nodeTypedValue(datum);
	}

	virtual variant_t retrieve_datum() const
	{
		variant_t datum;

		m_element->get_nodeTypedValue(&datum);

		return datum;
	}

private:
	boost::shared_ptr<structured_resource_node_implementation>& get_node_ref(char const* name, bool allow_multiple) const
	{
		CString key(name);
		boost::shared_ptr<structured_resource_node_implementation>& node = m_children[key];

		if (!node.get())
		{
			IXMLDOMNodeListPtr node_list;
			long length;

			m_element->get_childNodes(&node_list);
			node_list->get_length(&length);

			for (long child_index = 0; child_index < length && !node.get(); child_index++)
			{
				IXMLDOMNodePtr child;

				node_list->get_item(child_index, &child);

				IXMLDOMElementPtr child_element = child;

				if (child_element)
				{
					BSTR temp;

					child_element->get_tagName(&temp);

					bstr_t child_name(temp, false);

					if (strcmp(child_name, name) == 0)
					{
						node.reset(new structured_resource_node_implementation(child_element));
					}
				}
			}
		}

		if (node.get())
		{
			if (node->get_sibling(name).get() != NULL)
			{
				if (!allow_multiple)
				{
					throw std::exception("trying to access multple nodes of the same name, use get_first_child");
				}
			}
		}

		return node;
	}

	bool match_name(char const* name) const
	{
		BSTR temp;

		m_element->get_tagName(&temp);

		bstr_t node_name(temp, false);

		return strcmp(node_name, name) == 0;
	}

	boost::shared_ptr<structured_resource_node_implementation> find_sibling() const
	{
		IXMLDOMNodePtr next_node;

		m_element->get_nextSibling(&next_node);

		if (next_node == NULL)
		{
			m_sibling.reset();
		}
		else if (!m_sibling.get() || next_node != m_sibling->m_element)
		{
			m_sibling.reset(new structured_resource_node_implementation(next_node));
		}

		return m_sibling;
	}

	mutable IXMLDOMElementPtr m_element;
	mutable boost::shared_ptr<structured_resource_node_implementation> m_sibling;
	mutable std::map<CString, boost::shared_ptr<structured_resource_node_implementation> > m_children;
};

class structured_resource_document::implementation
{
public:
	implementation(char const* file_name) :
		m_file_name(file_name)
	{
		HRESULT hr = m_document.CreateInstance(CLSID_DOMDocument2);

		match_assert(THIS_FILE, 219, SUCCEEDED(hr));
	}

	IXMLDOMDocumentPtr m_document;
	CString m_file_name;
	boost::scoped_ptr<structured_resource_node_implementation> m_root;
};

/* ---------- code */

structured_resource_document::structured_resource_document(char const* file_name) :
	m_implementation(new implementation(file_name))
{
}

structured_resource_document::~structured_resource_document()
{
}

structured_resource_node const* structured_resource_document::load_data() const
{
	VARIANT_BOOL success = VARIANT_FALSE;
	structured_resource_node const* result;

	if (!m_implementation->m_file_name.IsEmpty() && PathFileExists(m_implementation->m_file_name))
	{
		m_implementation->m_document->load(variant_t(m_implementation->m_file_name), &success);

		if (!success)
		{
			result = NULL;
		}
		else
		{

		IXMLDOMElementPtr root_element;
		BSTR temp_node_name;

		m_implementation->m_document->get_documentElement(&root_element);
		root_element->get_tagName(&temp_node_name);

		bstr_t node_name(temp_node_name, false);

		match_assert(THIS_FILE, 256, node_name==bstr_t("ROOT"));

		m_implementation->m_root.reset(new structured_resource_node_implementation(root_element));

		result = m_implementation->m_root.get();
		}
	}
	else
	{
		result = m_implementation->m_root.get();
	}

	return result;
}

structured_resource_node& structured_resource_document::edit_data()
{
	IXMLDOMElementPtr root_element;

	{
		IXMLDOMProcessingInstructionPtr proc_int;

		m_implementation->m_document->createProcessingInstruction(L"xml", L"version=\"1.0\"", &proc_int);
		m_implementation->m_document->appendChild(proc_int, NULL);
	}

	m_implementation->m_document->createElement(L"ROOT", &root_element);
	m_implementation->m_document->putref_documentElement(root_element);
	m_implementation->m_root.reset(new structured_resource_node_implementation(root_element));

	return *m_implementation->m_root;
}

structured_resource_node& structured_resource_document::edit_existing_data()
{
	VARIANT_BOOL success = VARIANT_FALSE;
	structured_resource_node* retval = NULL;

	if (!m_implementation->m_file_name.IsEmpty() && PathFileExists(m_implementation->m_file_name))
	{
		m_implementation->m_document->load(variant_t(m_implementation->m_file_name), &success);

		if (success)
		{
			IXMLDOMElementPtr root_element;
			BSTR temp_node_name;

			m_implementation->m_document->get_documentElement(&root_element);
			root_element->get_tagName(&temp_node_name);

			bstr_t node_name(temp_node_name, false);

			success = node_name == bstr_t("ROOT");

			if (success)
			{
				m_implementation->m_root.reset(new structured_resource_node_implementation(root_element));
				retval = m_implementation->m_root.get();
			}
		}
	}

	if (!retval)
	{
		retval = &edit_data();
		match_assert(THIS_FILE, 322, retval);
	}

	return *retval;
}

void structured_resource_document::save_data()
{
	m_implementation->m_document->save(variant_t(m_implementation->m_file_name));
}

structured_resource_node& operator<<(structured_resource_node& node, bool value)
{
	variant_t datum;

	datum.vt = VT_BOOL;
	datum.boolVal = value ? VARIANT_TRUE : VARIANT_FALSE;
	node.store_datum(datum);

	return node;
}

structured_resource_node& operator<<(structured_resource_node& node, short value)
{
	node.store_datum(value);

	return node;
}

structured_resource_node& operator<<(structured_resource_node& node, long value)
{
	node.store_datum(value);

	return node;
}

structured_resource_node& operator<<(structured_resource_node& node, unsigned long value)
{
	variant_t datum;

	datum.vt = VT_UI4;
	datum.ulVal = value;
	node.store_datum(datum);

	return node;
}

structured_resource_node& operator<<(structured_resource_node& node, int value)
{
	variant_t datum;

	datum.vt = VT_INT;
	datum.intVal = value;
	node.store_datum(datum);

	return node;
}

structured_resource_node& operator<<(structured_resource_node& node, unsigned int value)
{
	variant_t datum;

	datum.vt = VT_UINT;
	datum.uintVal = value;
	node.store_datum(datum);

	return node;
}

structured_resource_node& operator<<(structured_resource_node& node, float value)
{
	node.store_datum(value);

	return node;
}

structured_resource_node& operator<<(structured_resource_node& node, char const* value)
{
	node.store_datum(value);

	return node;
}

structured_resource_node const& operator>>(structured_resource_node const& node, bool& value)
{
	variant_t datum = node.retrieve_datum();

	datum.ChangeType(VT_BOOL);
	value = datum.boolVal != VARIANT_FALSE;

	return node;
}

structured_resource_node const& operator>>(structured_resource_node const& node, unsigned long& value)
{
	variant_t datum = node.retrieve_datum();

	datum.ChangeType(VT_UI4);
	value = datum.ulVal;

	return node;
}

structured_resource_node const& operator>>(structured_resource_node const& node, int& value)
{
	variant_t datum = node.retrieve_datum();

	datum.ChangeType(VT_INT);
	value = datum.intVal;

	return node;
}

structured_resource_node const& operator>>(structured_resource_node const& node, unsigned int& value)
{
	variant_t datum = node.retrieve_datum();

	datum.ChangeType(VT_UINT);
	value = datum.uintVal;

	return node;
}

structured_resource_node const& operator>>(structured_resource_node const& node, short& value)
{
	value = node.retrieve_datum();

	return node;
}

structured_resource_node const& operator>>(structured_resource_node const& node, long& value)
{
	value = node.retrieve_datum();

	return node;
}

structured_resource_node const& operator>>(structured_resource_node const& node, float& value)
{
	value = node.retrieve_datum();

	return node;
}

/* The linker dropped this function from guerilla.exe and sapien.exe. That the file had a non-inline function which converts a bstr_t to a string shows in
	structured_resource_node::get_node_ref: cl calls the inline conversion operator only in its first user. The function itself is inferred from the Vista
	build of August 2007, where it stands after the operators and nothing calls it either; its name is a guess. */
structured_resource_node const& retrieve_string(structured_resource_node const& node, char* string, int string_size)
{
	bstr_t datum = node.retrieve_datum();

	lstrcpynA(string, datum, string_size);

	return node;
}
