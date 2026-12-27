/* ---------- headers */

#include "stdafx.h"

#include <comutil.h>

#include "guerilla/structured_resource_windows.h"

/* ---------- code */

structured_resource_node& operator<<(structured_resource_node& node, POINT const& value)
{
	node["X"] << value.x;
	node["Y"] << value.y;

	return node;
}

structured_resource_node& operator<<(structured_resource_node& node, RECT const& value)
{
	node["TOP"] << value.top;
	node["LEFT"] << value.left;
	node["RIGHT"] << value.right;
	node["BOTTOM"] << value.bottom;

	return node;
}

structured_resource_node const& operator>>(structured_resource_node const& node, POINT& value)
{
	node["X"] >> value.x;
	node["Y"] >> value.y;

	return node;
}

structured_resource_node const& operator>>(structured_resource_node const& node, RECT& value)
{
	node["TOP"] >> value.top;
	node["LEFT"] >> value.left;
	node["RIGHT"] >> value.right;
	node["BOTTOM"] >> value.bottom;

	return node;
}

structured_resource_node& operator<<(structured_resource_node& node, CString const& value)
{
	node.store_datum(_variant_t(value));

	return node;
}

structured_resource_node& operator<<(structured_resource_node& node, CAtlString const& value)
{
	node.store_datum(_variant_t(value));

	return node;
}

structured_resource_node const& operator>>(structured_resource_node const& node, CString& value)
{
	value = static_cast<char const*>(node.retrieve_datum().operator _bstr_t());

	return node;
}

structured_resource_node const& operator>>(structured_resource_node const& node, CAtlString& value)
{
	value = static_cast<char const*>(node.retrieve_datum().operator _bstr_t());

	return node;
}

structured_resource_node& operator<<(structured_resource_node& node, WINDOWPLACEMENT const& placement)
{
	node["LENGTH"] << placement.length;
	node["FLAGS"] << placement.flags;
	node["SHOW_CMD"] << placement.showCmd;
	node["MIN_POSITION"] << placement.ptMinPosition;
	node["MAX_POSITION"] << placement.ptMaxPosition;
	node["NORMAL_POSITION"] << placement.rcNormalPosition;

	return node;
}

structured_resource_node const& operator>>(structured_resource_node const& node, WINDOWPLACEMENT& placement)
{
	node["LENGTH"] >> placement.length;
	node["FLAGS"] >> placement.flags;
	node["SHOW_CMD"] >> placement.showCmd;
	node["MIN_POSITION"] >> placement.ptMinPosition;
	node["MAX_POSITION"] >> placement.ptMaxPosition;
	node["NORMAL_POSITION"] >> placement.rcNormalPosition;

	return node;
}
