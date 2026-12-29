#ifndef OPENH2_XBOX_CODE_PAGES_H
#define OPENH2_XBOX_CODE_PAGES_H
#pragma once

#ifdef __linux__
extern "C" int __stdcall IsBadReadPtr(void const *pointer, unsigned int size);
#endif

bool code_page_is_protected(void const *address);
bool shell_get_code_module(void const *address, void const **base, unsigned long *size);

#endif
