#ifndef __STRUCTURED_RESOURCE_WINDOWS_H__
#define __STRUCTURED_RESOURCE_WINDOWS_H__
#pragma once

/* ---------- headers */

#include <atlstr.h>

#include "guerilla/structured_resource.h"

/* ---------- prototypes */

structured_resource_node& operator<<(structured_resource_node& node, POINT const& value);
structured_resource_node& operator<<(structured_resource_node& node, RECT const& value);
structured_resource_node& operator<<(structured_resource_node& node, CStringA const& value);
structured_resource_node& operator<<(structured_resource_node& node, CString const& value);
#ifndef SAPIEN_BUILD
structured_resource_node& operator<<(structured_resource_node& node, CAtlStringA const& value);
structured_resource_node& operator<<(structured_resource_node& node, CAtlString const& value);
#endif
structured_resource_node& operator<<(structured_resource_node& node, WINDOWPLACEMENT const& placement);

structured_resource_node const& operator>>(structured_resource_node const& node, POINT& value);
structured_resource_node const& operator>>(structured_resource_node const& node, RECT& value);
structured_resource_node const& operator>>(structured_resource_node const& node, CString& value);
#ifndef SAPIEN_BUILD
structured_resource_node const& operator>>(structured_resource_node const& node, CAtlString& value);
#endif
structured_resource_node const& operator>>(structured_resource_node const& node, WINDOWPLACEMENT& placement);

#endif // __STRUCTURED_RESOURCE_WINDOWS_H__
