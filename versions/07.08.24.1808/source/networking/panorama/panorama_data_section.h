#ifndef __PANORAMA_DATA_SECTION_H__
#define __PANORAMA_DATA_SECTION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

bool panorama_register_data_section(void *data, unsigned long data_size, wchar_t const *name);
bool panorama_unregister_data_section(wchar_t const *name);

#endif // __PANORAMA_DATA_SECTION_H__
