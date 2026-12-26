#ifndef __XBOX_FONT_FILES_H__
#define __XBOX_FONT_FILES_H__
#pragma once

void font_reset(void);
bool font_files_prepare(char const *table, char const *text);
bool font_files_cached(void);

#endif
