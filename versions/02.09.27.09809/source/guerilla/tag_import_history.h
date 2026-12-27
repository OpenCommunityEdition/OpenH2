#ifndef __TAG_IMPORT_HISTORY_H__
#define __TAG_IMPORT_HISTORY_H__
#pragma once

/* ---------- headers */

#include <boost/shared_ptr.hpp>

/* ---------- types */

class importer;
class structured_resource_node;

/* ---------- prototypes */

boost::shared_ptr<importer> import_command_load(const char* tag_name, unsigned long group_tag);
void import_command_save(const char* tag_name, unsigned long group_tag, boost::shared_ptr<importer> import_class);

void import_command_history_save(structured_resource_node& node);
void import_command_history_load(const structured_resource_node& node);

#endif // __TAG_IMPORT_HISTORY_H__
