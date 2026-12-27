/* ---------- headers */

#include "stdafx.h"

#include <comutil.h>

#include "architect/h2alang/h2alang.h"
#include "guerilla/structured_resource_windows.h"

/* ---------- code */

structured_resource_node& operator<<(structured_resource_node& node, POINT const& value)
{
	node[L"X"] << value.x;
	node[L"Y"] << value.y;

	return node;
}

structured_resource_node& operator<<(structured_resource_node& node, RECT const& value)
{
	node[L"TOP"] << value.top;
	node[L"LEFT"] << value.left;
	node[L"RIGHT"] << value.right;
	node[L"BOTTOM"] << value.bottom;

	return node;
}

structured_resource_node const& operator>>(structured_resource_node const& node, POINT& value)
{
	node[L"X"] >> value.x;
	node[L"Y"] >> value.y;

	return node;
}

structured_resource_node const& operator>>(structured_resource_node const& node, RECT& value)
{
	node[L"TOP"] >> value.top;
	node[L"LEFT"] >> value.left;
	node[L"RIGHT"] >> value.right;
	node[L"BOTTOM"] >> value.bottom;

	return node;
}

structured_resource_node& operator<<(structured_resource_node& node, WINDOWPLACEMENT const& placement)
{
	node[L"LENGTH"] << placement.length;
	node[L"FLAGS"] << placement.flags;
	node[L"SHOW_CMD"] << placement.showCmd;
	node[L"MIN_POSITION"] << placement.ptMinPosition;
	node[L"MAX_POSITION"] << placement.ptMaxPosition;
	node[L"NORMAL_POSITION"] << placement.rcNormalPosition;

	return node;
}

structured_resource_node const& operator>>(structured_resource_node const& node, WINDOWPLACEMENT& placement)
{
	node[L"LENGTH"] >> placement.length;
	node[L"FLAGS"] >> placement.flags;
	node[L"SHOW_CMD"] >> placement.showCmd;
	node[L"MIN_POSITION"] >> placement.ptMinPosition;
	node[L"MAX_POSITION"] >> placement.ptMaxPosition;
	node[L"NORMAL_POSITION"] >> placement.rcNormalPosition;

	return node;
}

structured_resource_node& operator<<(structured_resource_node& node, CStringA const& value)
{
	node.store_datum(static_cast<char const*>(value));

	return node;
}

structured_resource_node& operator<<(structured_resource_node& node, CString const& value)
{
	node.store_datum(c_string_converter(value).get_utf8());

	return node;
}

structured_resource_node const& operator>>(structured_resource_node const& node, CString& value)
{
	value = static_cast<char const*>(node.retrieve_datum().operator _bstr_t());

	return node;
}

// sapien has no MFC: there CString is CAtlString
#ifndef SAPIEN_BUILD
structured_resource_node& operator<<(structured_resource_node& node, CAtlStringA const& value)
{
	node.store_datum(static_cast<char const*>(value));

	return node;
}

structured_resource_node& operator<<(structured_resource_node& node, CAtlString const& value)
{
	node.store_datum(c_string_converter(value).get_utf8());

	return node;
}

structured_resource_node const& operator>>(structured_resource_node const& node, CAtlString& value)
{
	value = static_cast<char const*>(node.retrieve_datum().operator _bstr_t());

	return node;
}
#endif
