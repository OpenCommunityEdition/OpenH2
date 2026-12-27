/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/crc.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\memory\\crc.cpp"

enum
{
	CRC_NEW = -1,
	CRC_TABLE_SIZE = 256,
	CRC32_POLYNOMIAL = 0xEDB88320
};

/* ---------- prototypes */

static void build_crc_table(unsigned long *crc_table);

/* ---------- public code */

void crc_new(unsigned long *crc_reference)
{
	*crc_reference = CRC_NEW;
}

void crc_checksum_buffer(unsigned long *crc_reference, void const *buffer, long buffer_size)
{
	static unsigned long crc_table[CRC_TABLE_SIZE];
	static bool crc_table_built = false;

	unsigned long crc;

	match_assert(THIS_FILE, 42, buffer_size>=0);

	if (!crc_table_built)
	{
		build_crc_table(crc_table);
		crc_table_built = true;
	}

	crc = *crc_reference;

	while (buffer_size-- > 0)
	{
		unsigned long a = (crc >> 8) & 0x00FFFFFF;
		unsigned long b = crc_table[(crc ^ *(*(byte const **)&buffer)++) & 0xFF];

		crc = a ^ b;
	}

	*crc_reference = crc;
}

/* ---------- private code */

static void build_crc_table(unsigned long *crc_table)
{
	for (short index = 0; index < CRC_TABLE_SIZE; index++)
	{
		unsigned long crc = index;

		for (short round = 0; round < 8; round++)
		{
			crc = (crc & 1) ? ((crc >> 1) ^ CRC32_POLYNOMIAL) : (crc >> 1);
		}

		crc_table[index] = crc;
	}
}
