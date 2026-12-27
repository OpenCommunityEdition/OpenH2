#ifndef __BYTE_SWAPPING_H__
#define __BYTE_SWAPPING_H__
#pragma once

/* ---------- constants */

enum
{
	_1byte = 1,
	_2byte = -2,
	_4byte = -4,
	_8byte = -8,
	_begin_bs_array = -100,
	_end_bs_array = -101,
	_extern_bs_definition = -102,
	BYTE_SWAP_DEFINITION_SIGNATURE = 'bysw'
};

/* ---------- macros */

#define SWAP2(q) (((q) >> 8) | (((q) << 8) & 0xFF00))
#define SWAP4(q) (((q) >> 24) | (((q) >> 8) & 0xFF00) | (((q) << 8) & 0xFF0000) | ((q) << 24))
#define SWAP8(q) (((q) >> 56) \
	| (((q) >> 40) & 0xFF00) \
	| (((q) >> 24) & 0xFF0000) \
	| (((q) >> 8) & 0xFF000000) \
	| (((q) << 8) & 0xFF00000000) \
	| (((q) << 24) & 0xFF0000000000) \
	| (((q) << 40) & 0xFF000000000000) \
	| ((q) << 56))

/* ---------- types */

typedef long byte_swap_code;

struct byte_swap_definition
{
	char const *name;
	long size;
	byte_swap_code const *codes;
	unsigned long signature;
	bool verified;
};

/* ---------- prototypes */

void byte_swap_data_explicit(char const *name, long size, byte_swap_code const *codes, long data_count, void *data);
long byte_swap_codes_size(char const *name, byte_swap_code const *codes);
void byte_swap_data(byte_swap_definition *definition, void *data, long data_count);
void byte_swap_memory(void *memory, long count, byte_swap_code code);

/* ---------- globals */

extern byte_swap_definition byte_bs_definition;
extern byte_swap_definition word_bs_definition;
extern byte_swap_definition long_bs_definition;
extern byte_swap_definition int64_bs_definition;

#endif // __BYTE_SWAPPING_H__
