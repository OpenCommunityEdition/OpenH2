#ifndef __CRC_H__
#define __CRC_H__
#pragma once

/* ---------- prototypes */

void crc_new(unsigned long *crc_reference);
void crc_checksum_buffer(unsigned long *crc_reference, void const *buffer, long buffer_size);

#endif // __CRC_H__
