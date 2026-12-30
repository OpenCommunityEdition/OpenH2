#ifndef __XBOX_PREFERENCES_H__
#define __XBOX_PREFERENCES_H__
#pragma once

/* TU global_preferences_init reads a 20-byte signature and 488 bytes of version 8 data. */
enum { k_global_preferences_file_size = 0x1FC };

void global_preferences_reset(void);
bool preferences_key_initialize(void);
void preferences_key_dispose(void);
bool native_record_signature(unsigned int size, unsigned char const *data, struct s_secure_signature *signature);

#endif
