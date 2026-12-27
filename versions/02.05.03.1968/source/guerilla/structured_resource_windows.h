#ifndef __STRUCTURED_RESOURCE_WINDOWS_H__
#define __STRUCTURED_RESOURCE_WINDOWS_H__
#pragma once

/* ---------- headers */

#include "guerilla/structured_resource.h"

/* ---------- prototypes */

structured_resource_node& operator<<(structured_resource_node& node, POINT const& value);
structured_resource_node& operator<<(structured_resource_node& node, RECT const& value);
structured_resource_node& operator<<(structured_resource_node& node, CString const& value);

structured_resource_node const& operator>>(structured_resource_node const& node, POINT& value);
structured_resource_node const& operator>>(structured_resource_node const& node, RECT& value);
structured_resource_node const& operator>>(structured_resource_node const& node, CString& value);

#endif // __STRUCTURED_RESOURCE_WINDOWS_H__
