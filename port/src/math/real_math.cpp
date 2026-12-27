/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"

/* ---------- public code */

void real_math_reset_precision(void)
{
	/* Shipping's _control87 masks all x87 exceptions, rounds to nearest
	   and selects 53-bit precision. The desktop CRT can also change MXCSR. */
	unsigned short const control_word = 0x027F;
	__asm__ volatile("fldcw %0" : : "m"(control_word));
}
