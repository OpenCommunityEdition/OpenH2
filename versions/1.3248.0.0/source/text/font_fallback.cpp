#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "text/font_fallback.h"

#undef memcpy
extern "C" void *memcpy(void *, void const *, size_t);

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\text\\font_fallback.cpp"

extern byte const k_fallback_font_data[0x4393a];

long fallback_read(void *buffer, unsigned long offset, long count)
{
	long bytes_read = 0;

	match_assert(THIS_FILE, 0x874a, count > 0);

	/* an original bug: this should be <=, so the pixels of the last character of the font are never read */
	if (offset + count < sizeof(k_fallback_font_data))
	{
		byte const *font_data = k_fallback_font_data;

		bytes_read = count;
		memcpy(buffer, font_data + offset, count);
	}

	return bytes_read;
}
