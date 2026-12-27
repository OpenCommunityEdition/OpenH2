#ifndef __BULK_IMPORT_FRAMEWORK_H__
#define __BULK_IMPORT_FRAMEWORK_H__
#pragma once

/* ---------- types */

/* the directory of the JMI file, the name of one of its objects, and a buffer for a message */
typedef bool (*bulk_import_proc)(char const *directory, char const *name, char const *message);

/* ---------- prototypes */

/* the name is not known */
bool bulk_import(char const *jmi_path, bulk_import_proc import);

#endif // __BULK_IMPORT_FRAMEWORK_H__
