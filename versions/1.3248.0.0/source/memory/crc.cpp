#include "cseries/cseries.h"
#include "memory/crc.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\memory\\crc.cpp"

enum
{
	CRC_NEW = -1,
	CRC_TABLE_SIZE = 256,
	ADLER32_BASE = 65521,
	ADLER32_BLOCK_SIZE = 5552
};

extern unsigned long const crc_table[CRC_TABLE_SIZE];

void crc_new(unsigned long *crc_reference)
{
	*crc_reference = CRC_NEW;
}

void crc_checksum_buffer(unsigned long *crc_reference, void const *buffer, size_t buffer_size)
{
	unsigned long crc = *crc_reference;
	unsigned char const *bytes = (unsigned char const *)buffer;

	while (buffer_size-- > 0)
	{
		unsigned long a = (crc >> 8) & 0x00FFFFFF;
		unsigned long b = crc_table[((size_t)crc ^ *bytes++) & 0xFF];

		crc = a ^ b;
	}

	*crc_reference = crc;
}

// Name inferred from the Adler-32 update and the shared source path.
void crc_checksum_buffer_adler32(unsigned long *crc_reference, void const *buffer, long buffer_size)
{
	match_assert(THIS_FILE, 101, buffer);
	match_assert(THIS_FILE, 102, buffer_size>=0);

	unsigned char const *bytes = (unsigned char const *)buffer;
	unsigned long a = 1;
	unsigned long b = 0;

	while (buffer_size > 0)
	{
		long block_size = MIN(ADLER32_BLOCK_SIZE, buffer_size);

		buffer_size -= block_size;
		while (block_size--)
		{
			a += *bytes++;
			b += a;
		}
		a %= ADLER32_BASE;
		b %= ADLER32_BASE;
	}

	*crc_reference = a | (b << 16);
}
