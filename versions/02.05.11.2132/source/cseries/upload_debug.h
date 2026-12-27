#ifndef __UPLOAD_DEBUG_H__
#define __UPLOAD_DEBUG_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/files.h"

/* ---------- prototypes */

bool upload_debug_start(void);
bool upload_debug_complete(void);
bool upload_debug_get_output(char *buffer, long buffer_length);

#endif // __UPLOAD_DEBUG_H__
