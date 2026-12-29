#ifndef OPENH2_XBOX_TU_CSERIES_H
#define OPENH2_XBOX_TU_CSERIES_H
#pragma once

/* ---------- constants */

/* Inputs to TU get_e_language_from_xbox_language and get_e_region_from_xbox_region. */
enum : unsigned long
{
	XC_LANGUAGE_ENGLISH = 1,
	XC_LANGUAGE_JAPANESE = 2,
	XC_LANGUAGE_GERMAN = 3,
	XC_LANGUAGE_FRENCH = 4,
	XC_LANGUAGE_SPANISH = 5,
	XC_LANGUAGE_ITALIAN = 6,
	XC_LANGUAGE_KOREAN = 7,
	XC_LANGUAGE_TCHINESE = 8,
	XC_LANGUAGE_PORTUGUESE = 9,

	XC_GAME_REGION_NA = 1,
	XC_GAME_REGION_JAPAN = 2,
	XC_GAME_REGION_RESTOFWORLD = 4,
	XC_GAME_REGION_MANUFACTURING = 0x80000000UL
};

/* TU cseries_windows_debug.h uses this code to request the current registers. */
#define STACK_DUMP_EXCEPTION_CODE 'stk'

/* ---------- prototypes */

unsigned long XGetLanguage(void);
unsigned long XGetGameRegion(void);
bool XMountSecondaryUtilityDrive(void);
void stack_walk(short levels_to_ignore);
void system_stack_dump(unsigned long code);

#endif
