#ifndef OPENH2_TU_FPU_H
#define OPENH2_TU_FPU_H
#pragma once

/* ---------- inline code */

static inline void x87_mask_exceptions(void)
{
	unsigned short control;
	__asm__ volatile("fnstcw %0" : "=m"(control));
	control |= 0x003F;
	__asm__ volatile("fldcw %0" : : "m"(control));
}

static inline void x87_clear_exceptions(void)
{
	__asm__ volatile("fnclex");
}

static inline void x87_reset_precision(void)
{
	/* TU real_math_reset_precision selects 53 bits and rounds to nearest.
	   Debug unmasks invalid operations, divide by zero and overflow. */
	unsigned short control = 0x027F;
#ifdef DEBUG
	control &= ~0x000D;
#endif
	__asm__ volatile("fldcw %0" : : "m"(control));
}

#endif
