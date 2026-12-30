#ifndef __XBOX_FONT_FILES_H__
#define __XBOX_FONT_FILES_H__
#pragma once

void font_reset(void);
void font_files_reset(void);
bool font_files_prepare(char const *table, char const *text, bool allow_missing_ids = false);
bool font_files_cached(void);
bool font_table_matches(char const *text, unsigned long size);
bool font_header_matches(long index, struct s_font_header const *header);

#endif
