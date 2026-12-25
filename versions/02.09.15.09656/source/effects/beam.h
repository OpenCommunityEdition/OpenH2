#ifndef __BEAM_H__
#define __BEAM_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"

/* ---------- forward declarations */

struct s_data_array;

/* ---------- types */

/* Beams were taken out of the game: only the interface is left. */
class c_beam
{
public:
	static void initialize(void);
	static void dispose(void);
	static void initialize_for_new_map(void);
	static void dispose_from_old_map(void);
	static void update(real delta_time);
	static void render(void);
	static void create(long definition_index, real_point3d const *start_point, real_point3d const *end_point);

private:
	static void render_immediate(long beam_index, long definition_index);
	static c_beam *get(long datum_index);

	static s_data_array *g_beam_array;
};

#endif // __BEAM_H__
