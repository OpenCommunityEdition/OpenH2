#ifndef OPENH2_XBOX_CODE_PAGES_H
#define OPENH2_XBOX_CODE_PAGES_H
#pragma once

bool code_page_is_protected(void const *address);
bool shell_get_code_module(void const *address, void const **base, unsigned long *size);

#endif
