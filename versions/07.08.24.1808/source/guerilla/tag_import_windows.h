#ifndef __TAG_IMPORT_WINDOWS_H__
#define __TAG_IMPORT_WINDOWS_H__
#pragma once

/* ---------- types */

class import_output_generator;

/* ---------- prototypes */

void import_command_begin();
bool import_command_exec(CString command, bool use_release, import_output_generator* output_generator);
void import_command_end();

#endif // __TAG_IMPORT_WINDOWS_H__
