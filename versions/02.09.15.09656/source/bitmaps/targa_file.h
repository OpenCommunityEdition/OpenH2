#ifndef __TARGA_FILE_H__
#define __TARGA_FILE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct bitmap_data;
struct s_file_reference;

/* ---------- prototypes */

bool targa_export(s_file_reference *file, bitmap_data const *bitmap);
bitmap_data *targa_import(s_file_reference *file);
unsigned long *targa_import_raw(char const *path, long *width, long *height);

#endif // __TARGA_FILE_H__
