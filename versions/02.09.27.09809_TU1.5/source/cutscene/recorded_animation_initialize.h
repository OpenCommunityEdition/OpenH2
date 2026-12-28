#ifndef __RECORDED_ANIMATION_INITIALIZE_H__
#define __RECORDED_ANIMATION_INITIALIZE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct unit_control_data;

/* ---------- prototypes */

#ifdef OPENH2_NATIVE
/* port: check the recorded control fields before starting playback. */
long recorded_animation_unit_control_size(unsigned char unit_version);
#endif

void recorded_animation_byteswap_unit_control(char **playback_stream, unsigned char unit_version);
void recorded_animation_initialize_unit_control(unit_control_data *control, char const **playback_stream, unsigned char unit_version);
void recorded_animation_write_unit_control(unit_control_data *control, char **playback_stream, unsigned char unit_version);

#endif // __RECORDED_ANIMATION_INITIALIZE_H__
