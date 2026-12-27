#ifndef __BMP_FILE_H__
#define __BMP_FILE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct bitmap_data;
struct s_file_reference;

/* ---------- prototypes */

/* returns what went wrong, or NULL */
wchar_t const *bmp_import(s_file_reference *file, bitmap_data **bitmap);

#endif // __BMP_FILE_H__
