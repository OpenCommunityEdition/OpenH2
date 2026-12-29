#ifndef OPENH2_SYSTEM_PAGES_H
#define OPENH2_SYSTEM_PAGES_H
#pragma once

void *system_pages_allocate(unsigned int size);
bool system_pages_guard(void *base, unsigned int size);
unsigned int system_pages_size(void *base, bool guarded);
void system_pages_free(void *base);

#endif
