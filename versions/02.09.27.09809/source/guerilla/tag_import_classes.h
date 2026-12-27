#ifndef __TAG_IMPORT_CLASSES_H__
#define __TAG_IMPORT_CLASSES_H__
#pragma once

/* ---------- headers */

#include <boost/shared_ptr.hpp>

/* ---------- types */

class importer;

/* ---------- prototypes */

CString tag_name_get_path(char const* tag_name);
bool tag_has_import_class(unsigned long group_tag);
boost::shared_ptr<importer> get_import_class(unsigned long group_tag);

#endif // __TAG_IMPORT_CLASSES_H__
