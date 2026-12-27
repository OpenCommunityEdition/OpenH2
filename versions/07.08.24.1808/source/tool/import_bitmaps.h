#ifndef __IMPORT_BITMAPS_H__
#define __IMPORT_BITMAPS_H__
#pragma once

/* ---------- prototypes */

void import_bitmaps(wchar_t **arguments);
void import_bitmaps_with_type(wchar_t **arguments);
void monitor_changed_bitmaps(wchar_t **arguments);
void import_bitmaps_debug(wchar_t **arguments);
void copy_sequence_names(long destination_index, long source_index);

#endif // __IMPORT_BITMAPS_H__
