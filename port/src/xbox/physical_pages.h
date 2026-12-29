#ifndef OPENH2_PHYSICAL_PAGES_H
#define OPENH2_PHYSICAL_PAGES_H
#pragma once

void *system_mapping_allocate(unsigned int size);
void *physical_pages_allocate(void *base, unsigned long size, bool writable);
bool physical_pages_free(void *base, unsigned long size);
bool physical_pages_protect(void *base, unsigned long size, bool writable);

#endif
