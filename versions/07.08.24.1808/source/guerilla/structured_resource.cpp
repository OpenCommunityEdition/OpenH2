/* ---------- headers */

#include "stdafx.h"
#include "guerilla/structured_resource.h"
#include <map>
#include <msxml2.h>
#include <comdef.h>
#include <comdefsp.h>
#include <shlwapi.h>

/* ---------- constants */

/* __FILE__ in the original: sapien's project named this file by its path, guerilla's by its bare name.
In guerilla DEBUG_NEW passes the variable THIS_FILE. */
#ifdef SAPIEN_BUILD
#define SOURCE_FILE "e:\\h2v\\main\\source\\h2guerilla\\structured_resource.cpp"
#else
#define SOURCE_FILE ".\\structured_resource.cpp"

#undef THIS_FILE
static char THIS_FILE[] = SOURCE_FILE;
#endif

/* ---------- types */

class structured_resource_node_implementation : public structured_resource_node
{
public:
	structured_resource_node_implementation(IXMLDOMElementPtr new_element) :
		m_element(new_element)
	{
		match_assert(SOURCE_FILE, 37, new_element.GetInterfacePtr());
	}

	virtual structured_resource_node& operator[](wchar_t const* name)
	{
		structured_resource_node* child = get_node_ref(name, true).get();

		if (!child)
		{
			add_child(name);
		}

		structured_resource_node* node = get_node_ref(name, false).get();

		match_assert(SOURCE_FILE, 49, node);

		return *node;
	}

	virtual structured_resource_node const& operator[](wchar_t const* name) const
	{
		structured_resource_node const* node = get_node_ref(name, false).get();

		if (!node)
		{
			throw std::exception("node does not exist");
		}

		return *node;
	}

	virtual iterator add_child(wchar_t const* name)
	{
		IXMLDOMElementPtr new_element;
		IXMLDOMNodeListPtr node_list;
		IXMLDOMDocumentPtr doc;

		m_element->get_ownerDocument(&doc);
		match_assert(SOURCE_FILE, 71, doc.GetInterfacePtr());

		structured_resource_node_implementation* first_child = get_node_ref(name, true).get();

		HRESULT hr = doc->createElement(bstr_t(name), &new_element);

		if (FAILED(hr))
		{
			match_assert(SOURCE_FILE, 77, false);
		}

		hr = m_element->appendChild(new_element, NULL);

		if (FAILED(hr))
		{
			match_assert(SOURCE_FILE, 81, false);
		}

		return iterator(name, first_child == NULL ? get_node_ref(name, true) :
			boost::shared_ptr<structured_resource_node_implementation>(match_debug_new(88) structured_resource_node_implementation(new_element)));
	}

	virtual iterator get_first_child(wchar_t const* name)
	{
		return iterator(name, get_node_ref(name, true));
	}

	virtual const_iterator get_first_child(wchar_t const* name) const
	{
		return const_iterator(name, get_node_ref(name, true));
	}

	virtual boost::shared_ptr<structured_resource_node> get_sibling(wchar_t const* name)
	{
		boost::shared_ptr<structured_resource_node_implementation> ptr = find_sibling();

		while (ptr.get() && !ptr->match_name(name))
		{
			ptr = ptr->find_sibling();
		}

		return ptr;
	}

	virtual boost::shared_ptr<structured_resource_node const> get_sibling(wchar_t const* name) const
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
	boost::shared_ptr<structured_resource_node_implementation>& get_node_ref(wchar_t const* node_name, bool allow_multiple) const
	{
		CString key(node_name);
		boost::shared_ptr<structured_resource_node_implementation>& node_ref = m_children[key];

		if (!node_ref.get())
		{
			IXMLDOMNodeListPtr node_list;
			long length;

			m_element->get_childNodes(&node_list);
			node_list->get_length(&length);

			for (long child_index = 0; child_index < length && !node_ref.get(); child_index++)
			{
				IXMLDOMNodePtr node;

				node_list->get_item(child_index, &node);

				IXMLDOMElementPtr child_element = node;

				if (child_element)
				{
					BSTR temp;

					child_element->get_tagName(&temp);

					bstr_t name(temp, false);

					if (wcscmp(name, node_name) == 0)
					{
						node_ref.reset(match_debug_new(197) structured_resource_node_implementation(child_element));
					}
				}
			}
		}

		if (node_ref.get())
		{
			bool has_sibling = node_ref->get_sibling(node_name).get() != NULL;

			if (has_sibling && !allow_multiple)
			{
				throw std::exception("trying to access multple nodes of the same name, use get_first_child");
			}
		}

		return node_ref;
	}

	bool match_name(wchar_t const* node_name) const
	{
		BSTR temp;

		m_element->get_tagName(&temp);

		bstr_t name(temp, false);

		return wcscmp(name, node_name) == 0;
	}

	boost::shared_ptr<structured_resource_node_implementation> find_sibling() const
	{
		IXMLDOMNodePtr next_node;

		m_element->get_nextSibling(&next_node);

		if (!next_node.GetInterfacePtr())
		{
			m_sibling.reset();
		}
		else if (!m_sibling.get() || next_node != m_sibling->m_element)
		{
			m_sibling.reset(match_debug_new(151) structured_resource_node_implementation(next_node));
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
	implementation(wchar_t const* file_name) :
		m_file_name(file_name)
	{
		HRESULT hr = m_document.CreateInstance(CLSID_DOMDocument2);

		match_assert(SOURCE_FILE, 225, SUCCEEDED(hr));
	}

	IXMLDOMDocumentPtr m_document;
	CString m_file_name;
	boost::scoped_ptr<structured_resource_node_implementation> m_root;
};

/* ---------- code */

structured_resource_document::structured_resource_document(wchar_t const* file_name) :
	m_implementation(match_debug_new(234) implementation(file_name))
{
}

structured_resource_document::~structured_resource_document()
{
}

structured_resource_node const* structured_resource_document::load_data() const
{
	match_line_base(243);

	structured_resource_node const* result = NULL;
	VARIANT_BOOL success = VARIANT_FALSE;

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

			match_assert(SOURCE_FILE, __LINE__Var + 19, node_name==bstr_t("ROOT"));

			m_implementation->m_root.reset(match_debug_new(264) structured_resource_node_implementation(root_element));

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
	m_implementation->m_root.reset(match_debug_new(289) structured_resource_node_implementation(root_element));

	return *m_implementation->m_root;
}

structured_resource_node& structured_resource_document::edit_existing_data()
{
	match_line_base(294);

	structured_resource_node* retval = NULL;
	VARIANT_BOOL success = VARIANT_FALSE;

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
				m_implementation->m_root.reset(match_debug_new(317) structured_resource_node_implementation(root_element));
				retval = m_implementation->m_root.get();
			}
		}
	}

	if (!retval)
	{
		retval = &edit_data();
	}

	match_assert(SOURCE_FILE, __LINE__Var + 34, retval);

	return *retval;
}

/* nothing calls it; the name is a guess */
CString structured_resource_document::get_xml_text() const
{
	BSTR raw_xml_text;

	m_implementation->m_document->get_xml(&raw_xml_text);

	bstr_t xml_text(raw_xml_text, false);

	return CString(static_cast<char const*>(xml_text));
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

structured_resource_node& operator<<(structured_resource_node& node, char value)
{
	variant_t datum;

	datum.vt = VT_I1;
	datum.cVal = value;
	node.store_datum(datum);

	return node;
}

structured_resource_node& operator<<(structured_resource_node& node, unsigned char value)
{
	node.store_datum(value);

	return node;
}

structured_resource_node& operator<<(structured_resource_node& node, short value)
{
	node.store_datum(value);

	return node;
}

structured_resource_node& operator<<(structured_resource_node& node, unsigned short value)
{
	variant_t datum;

	datum.vt = VT_UI2;
	datum.uiVal = value;
	node.store_datum(datum);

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

structured_resource_node& operator<<(structured_resource_node& node, double value)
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

structured_resource_node const& operator>>(structured_resource_node const& node, char& value)
{
	variant_t datum = node.retrieve_datum();

	datum.ChangeType(VT_I1);
	value = datum.cVal;

	return node;
}

structured_resource_node const& operator>>(structured_resource_node const& node, unsigned char& value)
{
	value = node.retrieve_datum();

	return node;
}

structured_resource_node const& operator>>(structured_resource_node const& node, short& value)
{
	value = node.retrieve_datum();

	return node;
}

structured_resource_node const& operator>>(structured_resource_node const& node, unsigned short& value)
{
	variant_t datum = node.retrieve_datum();

	datum.ChangeType(VT_UI2);
	value = datum.uiVal;

	return node;
}

structured_resource_node const& operator>>(structured_resource_node const& node, long& value)
{
	value = node.retrieve_datum();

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

structured_resource_node const& operator>>(structured_resource_node const& node, float& value)
{
	value = node.retrieve_datum();

	return node;
}

structured_resource_node const& operator>>(structured_resource_node const& node, double& value)
{
	value = node.retrieve_datum();

	return node;
}

/* Nothing calls it. The name is a guess. */
structured_resource_node const& retrieve_string(structured_resource_node const& node, char* string, int string_size)
{
	bstr_t datum = node.retrieve_datum();

	lstrcpynA(string, datum, string_size);

	return node;
}
