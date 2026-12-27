#ifndef __GUERILLA_TAG_IMPORT_DEFINITIONS_H__
#define __GUERILLA_TAG_IMPORT_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include <boost/shared_ptr.hpp>

/* ---------- types */

class importer;

/* ---------- prototypes */

CString tag_name_get_path(char const* tag_name);
bool tag_has_import_class(unsigned long group_tag);
boost::shared_ptr<importer> get_import_class(unsigned long group_tag);

#endif // __GUERILLA_TAG_IMPORT_DEFINITIONS_H__
