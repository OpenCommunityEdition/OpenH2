/* ---------- headers */

#include "tu_geometry.inc"
#include <stdio.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d failed: %s\n", __LINE__, #test); exit(1); } } while (0)

/* ---------- test services */

D3DDevice *global_d3d_device;
static long submissions;
static bool submitted;

/* Observe both calls before the cache drops the selected predictions. */
void __stdcall D3DDevice_KickPushBuffer(void)
{
	CHECK(!submitted);
	submitted = true;
}

int __stdcall D3DDevice_IsBusy(void)
{
	CHECK(submitted && xbox_geometry_cache_globals.predicted_geometry->actual_count == 2 - submissions);
	submitted = false;
	return ++submissions == 1;
}

/* No geometry blocks have been streamed into the empty levels. */
unsigned long tag_get_group_tag(long) { abort(); }
bool geometry_section_block_in_use(geometry_block_info const *, long, byte const *) { abort(); }
void geometry_section_block_until_idle(geometry_block_info const *, long, byte const *) { abort(); }
void geometry_section_release_block(geometry_block_info const *, long, byte const *) { abort(); }

/* ---------- code */

void check_geometry_memory(e_map_memory_configuration mode)
{
	s_xbox_geometry_cache_globals &cache = xbox_geometry_cache_globals;
	bool solo = mode == _map_memory_configuration_campaign || mode == _map_memory_configuration_online_campaign;
	long size = solo ? 6 * MEG + MEG / 2 : 7 * MEG;
	long remaining = physical_memory_get_remaining();
	CHECK(geometry_cache_status_lines[0].in_use == &geometry_cache_debug_options.status);
	CHECK(geometry_cache_usage_status_lines[0].in_use == &geometry_cache_debug_options.status);
	CHECK(!geometry_cache_in_use() && !lruv_get_page_count(cache.cache));
	geometry_cache_memory_initialize(mode);
	CHECK(geometry_cache_in_use() && physical_memory_get_journal_entry(cache.cache_base_address));
	CHECK(cache.cache_size == size && physical_memory_get_remaining() == remaining - size);
	CHECK(lruv_get_page_count(cache.cache) == size / 4096);
	CHECK(physical_memory_range_writable(cache.cache_base_address, size));
}

void check_geometry_flush(void)
{
	s_xbox_geometry_cache_globals &cache = xbox_geometry_cache_globals;
	geometry_block_info blocks[2] = {};
	submissions = 0;
	geometry_cache_open();
	CHECK(cache.geometry_blocks->valid && cache.predicted_geometry->valid && !cache.predicted_geometry->actual_count);
	for (long i = 0; i < 2; i++)
	{
		long index = datum_new(cache.predicted_geometry);
		CHECK(index != NONE);
		blocks[i].owner_tag_index = i;
		blocks[i].flags.set(_geometry_block_predicted_bit, true);
		geometry_predict_datum_get(index)->block_info = &blocks[i];
	}

	geometry_cache_flush_tag(blocks[0].owner_tag_index);
	CHECK(submissions == 1 && !submitted && cache.predicted_geometry->actual_count == 1);
	CHECK(blocks[1].flags.test(_geometry_block_predicted_bit));
	geometry_cache_close();
	CHECK(submissions == 2 && !submitted && !blocks[1].flags.test(_geometry_block_predicted_bit));
	CHECK(!cache.geometry_blocks->valid && !cache.predicted_geometry->valid);
}
