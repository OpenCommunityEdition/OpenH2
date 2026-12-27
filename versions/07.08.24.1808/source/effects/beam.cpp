/* ---------- headers */

#include "cseries/cseries.h"
#include "effects/beam.h"
#include "memory/data.h"

/* ---------- globals */

s_data_array *c_beam::g_beam_array = NULL;

/* ---------- public code */

void c_beam::initialize(void)
{
}

void c_beam::dispose(void)
{
}

void c_beam::initialize_for_new_map(void)
{
}

void c_beam::dispose_from_old_map(void)
{
}

void c_beam::update(real delta_time)
{
}

void c_beam::render(void)
{
}

void c_beam::render_immediate(long beam_index, long definition_index)
{
}

void c_beam::create(long definition_index, real_point3d const *start_point, real_point3d const *end_point)
{
}

c_beam *c_beam::get(long datum_index)
{
	return DATUM_GET(g_beam_array, datum_index, c_beam);
}
