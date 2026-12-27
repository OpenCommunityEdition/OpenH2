#ifndef __REPROCESS_TAG_H__
#define __REPROCESS_TAG_H__
#pragma once

/* ---------- prototypes */

void verify_tag_files(char **arguments);
void strip_single_tag_file(char **arguments);
void tag_file_report(char **arguments);
void verify_tag_load(char **arguments);
void strip_all_tag_files(char **arguments);
void reprocess_tag_files(char **arguments);

#endif // __REPROCESS_TAG_H__
