#pragma once

void crc_new(unsigned long *crc_reference);
void crc_checksum_buffer(unsigned long *crc_reference, void const *buffer, size_t buffer_size);
void crc_checksum_buffer_adler32(unsigned long *crc_reference, void const *buffer, long buffer_size);
