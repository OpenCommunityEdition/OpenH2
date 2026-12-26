#ifndef __RETAIL_H__
#define __RETAIL_H__
#pragma once

/* ---------- prototypes */

bool retail_cache_header_safe(void const *buffer, unsigned long size);
bool retail_verify(long *cache_count, long *shared_count);
bool retail_mount_utility_drives(char const *directory);

#endif
