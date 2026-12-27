/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/widgets/lightning.h"
#include "saved_games/game_state.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\objects\\widgets\\lightning.cpp"

enum
{
	MAXIMUM_LIGHTNING_PER_MAP = 256,
	MAXIMUM_POINTS_PER_LIGHTNING = 4097,
};

/* ---------- macros */

#define lightning_get(index) ((lightning_datum *)datum_get(lightning_globals.lightning_data, (index)))
#define lightning_try_and_get(index) ((lightning_datum *)datum_try_and_get(lightning_globals.lightning_data, (index)))

/* ---------- types */

struct lightning_datum
{
	short identifier;
	word flags;
	long definition_index;
};

/* ---------- globals */

static struct
{
	s_data_array *lightning_data;
} lightning_globals;

/* ---------- public code */

void lightnings_initialize(void)
{
	lightning_globals.lightning_data = game_state_data_new(
		"lightnings",
		MAXIMUM_LIGHTNING_PER_MAP,
		sizeof(lightning_datum));
	match_assert(THIS_FILE, 52, lightning_globals.lightning_data);
}

void lightnings_dispose(void)
{
	return;
}

void lightnings_initialize_for_new_map(void)
{
	if (lightning_globals.lightning_data)
	{
		data_make_valid(lightning_globals.lightning_data);
	}
}

void lightnings_dispose_from_old_map(void)
{
	if (lightning_globals.lightning_data)
	{
		data_make_invalid(lightning_globals.lightning_data);
	}
}

long lightning_new(long definition_index)
{
	long lightning_index = datum_new(lightning_globals.lightning_data);

	if (lightning_index != NONE)
	{
		lightning_datum *lightning = lightning_get(lightning_index);

		lightning->definition_index = definition_index;
	}

	return lightning_index;
}

void lightning_delete(long lightning_index)
{
	if (lightning_index != NONE)
	{
		datum_delete(lightning_globals.lightning_data, lightning_index);
	}
}

void lightning_submit(long object_index, long widget_index, render_lighting const *lighting, render_animation const *animation)
{
}

void lightning_render(long object_index, long widget_index)
{
}
