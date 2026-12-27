/* ---------- headers */

#include "cseries/cseries_windows.h"
#include "sound/sound_manager.h"

#include <stddef.h>
#include <stdio.h>

#ifdef _WIN32
#define READ_VALUES scanf_s
#else
#define READ_VALUES scanf
#endif

/* ---------- globals */

static s_sound_listener listener;
static_assert(offsetof(s_sound_listener, matrix) == 8);
static_assert(offsetof(s_sound_listener, velocity) == 0x3C);
static_assert(offsetof(s_sound_location, position) == 0);
static_assert(offsetof(s_sound_location, translational_velocity) == 16);

/* ---------- code */

s_sound_listener const *sound_manager_get_listener(long user_index)
{
	return &listener;
}

#include "tu_audio.inc"

int main(void)
{
	s_sound_location source = {};
	long rotation;
	while (READ_VALUES("%f %f %f %f %f %ld", &source.position.x, &source.position.y,
		&source.translational_velocity.i, &source.translational_velocity.j,
		&listener.velocity.i, &rotation) == 6)
	{
		listener.matrix.scale = 1.0f;
		listener.matrix.forward.i = (real)(1 - rotation);
		listener.matrix.forward.j = (real)rotation;
		listener.matrix.left.i = (real)-rotation;
		listener.matrix.left.j = (real)(1 - rotation);
		listener.matrix.up.k = 1.0f;
		printf("%.9g\n", calculate_doppler_shift_cents(0, &source));
	}
	return feof(stdin) ? 0 : 1;
}
