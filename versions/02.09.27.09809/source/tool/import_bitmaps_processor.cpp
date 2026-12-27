/* ---------- headers */

#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmap_utilities.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/tiff_file.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "math/real_math.h"
#include "tag_files/files.h"
#include "tool/import_bitmaps.h"
#include "tool/tool.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE ".\\import_bitmaps_processor.cpp"

/* the red channel of the source of a trace map */
enum
{
	WIRE_VALUE_NONE = 0,
	WIRE_VALUE_MASK = 64,
	WIRE_VALUE_NORMAL = 128,
	WIRE_VALUE_FLOW = 192,
	WIRE_VALUE_SEED = 255,

	WIRE_VALUE_TOLERANCE = 8
};

enum
{
	_trace_direction_east = 0,
	_trace_direction_west,
	_trace_direction_south,
	_trace_direction_north,
	_trace_direction_southeast,
	_trace_direction_southwest,
	_trace_direction_northeast,
	_trace_direction_northwest,
	NUMBER_OF_TRACE_DIRECTIONS,

	NUMBER_OF_ORTHOGONAL_TRACE_DIRECTIONS = 4
};

enum
{
	MAXIMUM_REPORTED_ERRORS = 3,
	MAXIMUM_THICKENING_PASSES = 256,
	MAXIMUM_GRADIENT_PASSES = 65536,
	NUMBER_OF_SMOOTHING_PASSES = 4,

	KERNEL_SIZE = 3,
	NUMBER_OF_NOISE_SAMPLES = 4,
	NUMBER_OF_CONVOLUTION_BUFFERS = 4,

	MINIMUM_PROCEDURAL_BITMAP_SIZE = 16,
	MAXIMUM_PROCEDURAL_BITMAP_SIZE = 4096
};

enum
{
	_gradient_linear = 0,
	_gradient_cosine,
	_gradient_spike
};

/* ---------- macros */

#define REAL_TO_CHANNEL(value) ((byte)PIN(floorf((value) * 256.0f), 0.0f, 255.0f))
#define BUILD_PIXEL(alpha, red, green, blue) ((((((((dword)(alpha)) << 8) | (red)) << 8) | (green)) << 8) | (blue))

/* ---------- structures */

struct trace_pixel
{
	bool visited;
	long queue_entry_index;
	bool out_of_queue;
	bool normalized;
	bool artificial_border;
	long wire_value;
	long thickening_pass;
	real time;
	real_vector2d vector;
	real gradient;
	long closed_path_region_code;
	long last_pixel_address;
	long next_pixel_count;
	long next_pixel_address;
	long seed_pixel_address;
	long path_pixel_count;
	long path_flow_count;
};

struct trace_queue_entry
{
	long x;
	long y;
	real time;
	long direction;
	long last_pixel_address;
	long seed_pixel_address;
};

struct trace_temporary_pixel
{
	real_vector2d vector;
	real time;
};

/* ---------- prototypes */

static s_file_reference build_output_file_reference(char const *source_name, char const *command, bool success);
static bool is_wire_or_mask(long value);
static long get_opposite_direction(long direction);
static bool get_direction_offset(long direction, long *dx, long *dy, byte blocked_directions);
static bool process_trace(dword const *src_data, dword *dst_data, dword *err_data, long size_x, long size_y, real time_bias, real time_scale, real minimum_delta_time, real maximum_delta_time, bool expand_borders, bool linear, bool closed, bool periodic);
static bool process_quadratic(dword const *src_data, dword *dst_data, long size_x, long size_y);
static bool process_plasma_control(dword const *src_data, dword *dst_data, long size_x, long size_y, real k, real e);
static real interpolate_noise(real const *samples, real x, real y);
static real *add_noise(long size_x, long size_y, long frequency_x, long frequency_y, real exponent, real scale, real *noise);
static void blur_noise(long size_x, long size_y, real *noise, long pass_count);
static void normalize_noise(long size_x, long size_y, real *noise);
real *build_noise(long size_x, long size_y, long skip_low_octaves, long skip_high_octaves, real roughness, long blur_count);
static bool process_noise(dword *dst_data, long size_x, long size_y, long skip_low_octaves, long skip_high_octaves, real roughness, long blur_count, long seed);
static bool process_convolution(dword const *src_data, dword *dst_data, long size_x, long size_y, long pass_count, long blur_pass_count, real exponent, real bias);
static bool process_gradient(dword *dst_data, long size_x, long size_y, real exponent, char const *options);
static void build_procedural_map(char **arguments, char const *command);
static void build_processed_map(char **arguments, char const *command);

/* ---------- code */

static inline bool is_wire_flow(long value)
{
	return ABS(value - WIRE_VALUE_FLOW) < WIRE_VALUE_TOLERANCE;
}

static inline bool is_wire_seed(long value)
{
	return ABS(value - WIRE_VALUE_SEED) < WIRE_VALUE_TOLERANCE;
}

static inline bool is_wire_normal(long value)
{
	return ABS(value - WIRE_VALUE_NORMAL) < WIRE_VALUE_TOLERANCE;
}

static inline bool is_mask(long value)
{
	return ABS(value - WIRE_VALUE_MASK) < WIRE_VALUE_TOLERANCE;
}

static inline bool is_wire(long value)
{
	return is_wire_flow(value) || is_wire_seed(value) || is_wire_normal(value);
}

static inline char const *get_error_suffix(long error_count)
{
	return error_count == MAXIMUM_REPORTED_ERRORS ? " ... supressing further errors" : "";
}

static s_file_reference build_output_file_reference(char const *source_name, char const *command, bool success)
{
	char path[256];
	char suffix[512];
	s_file_reference file;

	csnzprintf(path, sizeof(path), "%s%s", "data\\", source_name);

	while (strchr(path, '/'))
	{
		*strchr(path, '/') = '\\';
	}

	csstrnlwr(path, sizeof(path));

	if (strstr(path, "--.tif"))
	{
		*strstr(path, "--.tif") = '\0';
	}
	else if (strstr(path, ".tif"))
	{
		*strstr(path, ".tif") = '\0';
	}

	if (success)
	{
		csnzprintf(suffix, sizeof(suffix), "_%s.tif", command);
		strncat_debug(path, suffix, sizeof(path));
	}
	else
	{
		strncat_debug(path, "_error--.tif", sizeof(path));
	}

	file_reference_create_from_path(&file, path, true);

	return file;
}

static bool is_wire_or_mask(long value)
{
	return is_wire(value) || is_mask(value);
}

static bool get_direction_offset(long direction, long *dx, long *dy, byte blocked_directions)
{
	bool blocked = false;

	match_assert(THIS_FILE, 542, dx);
	match_assert(THIS_FILE, 543, dy);

	*dx = 0;
	*dy = 0;

	switch (direction)
	{
	case _trace_direction_east:
		*dx = 1;
		break;
	case _trace_direction_west:
		*dx = -1;
		break;
	case _trace_direction_south:
		*dy = 1;
		break;
	case _trace_direction_north:
		*dy = -1;
		break;
	case _trace_direction_southeast:
		*dx = 1;
		*dy = 1;
		break;
	case _trace_direction_southwest:
		*dx = -1;
		*dy = 1;
		break;
	case _trace_direction_northeast:
		*dx = 1;
		*dy = -1;
		break;
	case _trace_direction_northwest:
		*dx = -1;
		*dy = -1;
		break;
	}

	if (*dx > 0 && TEST_FLAG(blocked_directions, _trace_direction_east))
	{
		blocked = true;
	}
	else if (*dx < 0 && TEST_FLAG(blocked_directions, _trace_direction_west))
	{
		blocked = true;
	}
	else if (*dy > 0 && TEST_FLAG(blocked_directions, _trace_direction_south))
	{
		blocked = true;
	}
	else if (*dy < 0 && TEST_FLAG(blocked_directions, _trace_direction_north))
	{
		blocked = true;
	}

	return !blocked;
}

static bool process_trace(dword const *src_data, dword *dst_data, dword *err_data, long size_x, long size_y, real time_bias, real time_scale, real minimum_delta_time, real maximum_delta_time, bool expand_borders, bool linear, bool closed, bool periodic)
{
	static long wire_value_error_count;
	static long wire_block_error_count;
	static long branch_error_count;
	static long open_region_error_count;
	static long unused_mask_error_count;
	static long normalization_error_count;
	static long closed_region_error_count;

	long pixel_count = size_x * size_y;
	trace_pixel *pixels = (trace_pixel *)match_malloc(THIS_FILE, 620, pixel_count * sizeof(trace_pixel));
	trace_queue_entry *queue = (trace_queue_entry *)match_malloc(THIS_FILE, 621, sizeof(trace_queue_entry));
	long queue_size = 1;
	long queue_read_index = 0;
	long queue_write_index = 0;
	long seed_pixel_count = 0;
	long flow_pixel_count = 0;
	long wire_pixel_count = 0;
	long mask_pixel_count = 0;
	bool success = true;

	match_assert(THIS_FILE, 631, pixels);
	match_assert(THIS_FILE, 632, queue);
	match_assert(THIS_FILE, 634, src_data);
	match_assert(THIS_FILE, 635, dst_data);
	match_assert(THIS_FILE, 636, err_data);

	if (closed && !periodic)
	{
		printf("### ERROR closed path regions must use forced-periodic flag!! - talk to Bernie\n");
		periodic = true;
	}

	if (success)
	{
		long x, y;

		printf("initializing...\n");
		csmemset(pixels, 0, pixel_count * sizeof(trace_pixel));
		csmemset(queue, 0, sizeof(trace_queue_entry));
		csmemset(dst_data, 0, pixel_count * sizeof(dword));
		csmemset(err_data, 0, pixel_count * sizeof(dword));

		printf("fixing wires...\n");

		for (y = 0; y < size_y; y++)
		{
			for (x = 0; x < size_x; x++)
			{
				trace_pixel *pixel = &pixels[y * size_x + x];
				long wire_value = (src_data[y * size_x + x] >> 16) & 0xFF;

				if (is_wire_seed(wire_value))
				{
					wire_value = WIRE_VALUE_SEED;
					seed_pixel_count++;
				}
				else if (is_wire_flow(wire_value))
				{
					wire_value = WIRE_VALUE_FLOW;
					flow_pixel_count++;
				}
				else if (is_wire(wire_value))
				{
					wire_value = WIRE_VALUE_NORMAL;
					wire_pixel_count++;
				}
				else if (is_wire_or_mask(wire_value))
				{
					wire_value = WIRE_VALUE_MASK;
					mask_pixel_count++;
				}
				else if (wire_value != WIRE_VALUE_NONE)
				{
					if (wire_value_error_count < MAXIMUM_REPORTED_ERRORS)
					{
						error(
							_error_silent,
							"### ERROR bad wire value at pixel (%d,%d) - found \"%d\", valid values are {%d,%d,%d,%d,%d}",
							x,
							y,
							pixel->wire_value,
							WIRE_VALUE_NONE,
							WIRE_VALUE_MASK,
							WIRE_VALUE_NORMAL,
							WIRE_VALUE_FLOW,
							WIRE_VALUE_SEED);
					}
					else if (wire_value_error_count == MAXIMUM_REPORTED_ERRORS)
					{
						error(_error_silent, "### ERROR bad wire value at pixel (%d,%d) ... supressing further errors", x, y);
					}

					wire_value_error_count++;
					err_data[y * size_x + x] |= 0x00FF0000;
					success = false;
				}

				pixel->wire_value = wire_value;
				pixel->queue_entry_index = NONE;
				pixel->last_pixel_address = NONE;
				pixel->next_pixel_address = NONE;
				pixel->seed_pixel_address = NONE;
				pixel->gradient = 1.0f;
			}
		}

		printf("...%d seed pixels\n...%d flow pixels\n...%d wire pixels\n...%d mask pixels\n", seed_pixel_count, flow_pixel_count, wire_pixel_count, mask_pixel_count);
	}

	if (success)
	{
		long x, y;

		printf("checking for 2x2 wires...\n");

		for (y = 1; y < size_y; y++)
		{
			for (x = 1; x < size_x; x++)
			{
				trace_pixel *pixel = &pixels[y * size_x + x];
				long wire_value11 = pixel->wire_value;
				long wire_value10 = pixels[(y - 1) * size_x + x].wire_value;
				long wire_value01 = pixels[y * size_x + x - 1].wire_value;
				long wire_value00 = pixels[(y - 1) * size_x + x - 1].wire_value;

				// seed pixels do not count
				if ((wire_value11 == WIRE_VALUE_NORMAL || wire_value11 == WIRE_VALUE_FLOW) &&
					(wire_value10 == WIRE_VALUE_NORMAL || wire_value10 == WIRE_VALUE_FLOW) &&
					(wire_value01 == WIRE_VALUE_NORMAL || wire_value01 == WIRE_VALUE_FLOW) &&
					(wire_value00 == WIRE_VALUE_NORMAL || wire_value00 == WIRE_VALUE_FLOW))
				{
					if (wire_block_error_count <= MAXIMUM_REPORTED_ERRORS)
					{
						error(_error_silent, "### ERROR 2x2 wire at pixel (%d,%d)%s", x - 1, y - 1, get_error_suffix(wire_block_error_count));
					}

					wire_block_error_count++;
					err_data[y * size_x + x] |= 0x0000FF00;
					err_data[y * size_x + x - size_x] |= 0x0000FF00;
					err_data[y * size_x + x - 1] |= 0x0000FF00;
					err_data[y * size_x + x - size_x - 1] |= 0x0000FF00;
					success = false;
				}
			}
		}
	}

	if (success)
	{
		long x, y;

		if (expand_borders)
		{
			long x, y;
			long border_pixel_count = 0;

			printf("expanding artificial borders...");

			for (y = 0; y < size_y; y++)
			{
				for (x = 0; x < size_x; x++)
				{
					trace_pixel *pixel = &pixels[y * size_x + x];

					if (pixel->wire_value == WIRE_VALUE_NONE)
					{
						for (long direction = 0; direction < NUMBER_OF_TRACE_DIRECTIONS; direction++)
						{
							long dx, dy;

							if (get_direction_offset(direction, &dx, &dy, 0))
							{
								long x0 = (x + dx + size_x) % size_x;
								long y0 = (y + dy + size_y) % size_y;

								if (is_wire(pixels[y0 * size_x + x0].wire_value))
								{
									pixel->wire_value = WIRE_VALUE_MASK;
									pixel->artificial_border = true;
									border_pixel_count++;
									break;
								}
							}
						}
					}
				}
			}

			printf("(%d pixels)\n", border_pixel_count);
		}

		printf("throwing seed points into trace queue...");
		fflush(stdout);

		for (y = 0; y < size_y; y++)
		{
			for (x = 0; x < size_x; x++)
			{
				trace_pixel *pixel = &pixels[y * size_x + x];

				if (is_wire_seed(pixel->wire_value))
				{
					if (queue_write_index >= queue_size)
					{
						queue_size *= 2;
						queue = (trace_queue_entry *)debug_realloc(queue, queue_size * sizeof(trace_queue_entry), false, THIS_FILE, 876, NULL, NULL, NULL);
						match_assert(THIS_FILE, 877, queue);
					}

					pixel->queue_entry_index = queue_write_index;
					match_assert(THIS_FILE, 882, IN_RANGE(queue_write_index, 0, queue_size - 1));

					queue[queue_write_index].x = x;
					queue[queue_write_index].y = y;
					queue[queue_write_index].time = ((src_data[y * size_x + x] >> 8) & 0xFF) * (1.0f / 255.0f) + time_bias;
					queue[queue_write_index].direction = NONE;
					queue[queue_write_index].last_pixel_address = NONE;
					queue[queue_write_index].seed_pixel_address = y * size_x + x;
					queue_write_index++;
				}
			}
		}

		printf("(%d seed points)\n", queue_write_index);
		printf("tracing...\n");

		while (queue_read_index < queue_write_index)
		{
			trace_queue_entry *entry = &queue[queue_read_index];
			long address = entry->y * size_x + entry->x;
			trace_pixel *pixel = &pixels[address];
			dword blocked_directions = 0;
			dword direction_flags;

			match_assert(THIS_FILE, 919, queue_write_index<=size_x*size_y);
			match_assert(THIS_FILE, 920, entry->x>=0 && entry->x<size_x);
			match_assert(THIS_FILE, 921, entry->y>=0 && entry->y<size_y);
			match_assert(THIS_FILE, 922, is_wire(pixel->wire_value));
			match_assert(THIS_FILE, 924, pixel->queue_entry_index!=NONE);
			match_assert(THIS_FILE, 925, IN_RANGE(pixel->queue_entry_index, 0, queue_read_index));
			match_assert(THIS_FILE, 926, !pixel->out_of_queue);
			match_assert(THIS_FILE, 927, !pixel->visited);
			match_assert(THIS_FILE, 928, pixel->next_pixel_address==NONE);

			pixel->visited = true;
			pixel->time = entry->time;
			pixel->last_pixel_address = entry->last_pixel_address;
			pixel->seed_pixel_address = entry->seed_pixel_address;

			if (is_wire_seed(pixel->wire_value))
			{
				match_assert(THIS_FILE, 938, entry->direction==NONE);

				// a seed starts towards the flow pixels beside it, or everywhere if it has none
				direction_flags = 0;

				for (long direction = 0; direction < NUMBER_OF_TRACE_DIRECTIONS; direction++)
				{
					long dx = 0;
					long dy = 0;

					if (get_direction_offset(direction, &dx, &dy, 0))
					{
						long x0 = (entry->x + size_x + dx) % size_x;
						long y0 = (entry->y + size_y + dy) % size_y;

						if (is_wire_flow(pixels[y0 * size_x + x0].wire_value))
						{
							direction_flags |= FLAG(direction);
						}
					}
				}

				match_assert(THIS_FILE, 960, pixel->last_pixel_address==NONE);
				match_assert(THIS_FILE, 961, pixel->seed_pixel_address==address);

				pixel->path_pixel_count = 0;
				pixel->path_flow_count = 0;

				if (!direction_flags)
				{
					direction_flags = FLAG(NUMBER_OF_TRACE_DIRECTIONS) - 1;
					pixel->path_flow_count = 1;
				}
			}
			else
			{
				trace_pixel *last_pixel = &pixels[pixel->last_pixel_address];

				match_assert(THIS_FILE, 976, entry->direction!=NONE);
				direction_flags = ~FLAG(get_opposite_direction(entry->direction)) & (FLAG(NUMBER_OF_TRACE_DIRECTIONS) - 1);
				match_assert(THIS_FILE, 979, pixel->last_pixel_address!=NONE);
				match_assert(THIS_FILE, 980, pixel->seed_pixel_address!=address);

				pixel->path_pixel_count = last_pixel->path_pixel_count + 1;
				pixel->path_flow_count = last_pixel->path_flow_count + (is_wire_flow(pixel->wire_value) ? 1 : 0);
			}

			for (long direction = 0; direction < NUMBER_OF_TRACE_DIRECTIONS; direction++)
			{
				long dx = 0;
				long dy = 0;

				if (TEST_FLAG(direction_flags, direction) && get_direction_offset(direction, &dx, &dy, blocked_directions))
				{
					long x0 = (entry->x + dx + size_x) % size_x;
					long y0 = (entry->y + dy + size_y) % size_y;
					long address0 = y0 * size_x + x0;
					trace_pixel *pixel0 = &pixels[address0];
					dword src_pixel0 = src_data[address0];
					bool add_to_queue = false;
					bool close_path = false;

					match_assert(THIS_FILE, 1001, x0>=0 && x0<size_x);
					match_assert(THIS_FILE, 1002, y0>=0 && y0<size_y);

					if (address0 == pixel->seed_pixel_address && pixel->next_pixel_count == 0)
					{
						close_path = true;
					}
					else if (is_wire(pixel0->wire_value) && !pixel0->visited && pixel0->queue_entry_index == NONE && !pixel0->out_of_queue)
					{
						add_to_queue = true;
					}

					if (close_path || add_to_queue)
					{
						real distance = direction >= NUMBER_OF_ORTHOGONAL_TRACE_DIRECTIONS ? 1.4142135f : 1.0f;

						match_assert(THIS_FILE, 1024, pixel->next_pixel_count>=0);
						match_assert(THIS_FILE, 1025, pixel->next_pixel_count<3);

						if (close_path)
						{
							match_assert(THIS_FILE, 1029, is_wire_seed(pixel0->wire_value));
							pixel0->last_pixel_address = address;
						}
						else if (add_to_queue)
						{
							trace_queue_entry *entry0;

							blocked_directions |= FLAG(direction);

							if (queue_write_index >= queue_size)
							{
								queue_size *= 2;
								queue = (trace_queue_entry *)debug_realloc(queue, queue_size * sizeof(trace_queue_entry), false, THIS_FILE, 1039, NULL, NULL, NULL);
								entry = &queue[queue_read_index];
								match_assert(THIS_FILE, 1041, queue);
							}

							match_assert(THIS_FILE, 1045, !pixel0->visited);
							match_assert(THIS_FILE, 1046, !pixel0->out_of_queue);
							match_assert(THIS_FILE, 1047, pixel0->queue_entry_index==NONE);
							pixel0->queue_entry_index = queue_write_index;
							match_assert(THIS_FILE, 1050, IN_RANGE(queue_write_index, 0, queue_size - 1));

							entry0 = &queue[queue_write_index];
							entry0->x = x0;
							entry0->y = y0;
							entry0->time = ((minimum_delta_time - maximum_delta_time) * (src_pixel0 & 0xFF) * (1.0f / 255.0f) + maximum_delta_time) * distance * time_scale + entry->time;
							entry0->direction = direction;
							entry0->last_pixel_address = address;
							entry0->seed_pixel_address = pixel->seed_pixel_address;
							queue_write_index++;
						}
						else
						{
							match_vassert(THIS_FILE, 1061, false, "unreachable");
						}

						if (pixel->next_pixel_count == 0)
						{
							match_assert(THIS_FILE, 1066, pixel->next_pixel_address==NONE);
							pixel->next_pixel_address = address0;
						}
						else if (pixel->next_pixel_count == 1)
						{
							match_assert(THIS_FILE, 1073, pixel->next_pixel_address!=NONE);
							pixel->next_pixel_address = NONE;
						}
						else
						{
							match_assert(THIS_FILE, 1078, pixel->next_pixel_address==NONE);
						}

						pixel->next_pixel_count++;
					}
				}
			}

			match_assert(THIS_FILE, 1087, !pixel->out_of_queue);
			pixel->out_of_queue = true;
			queue_read_index++;
		}

		for (y = 0; y < size_y; y++)
		{
			for (x = 0; x < size_x; x++)
			{
				long address = y * size_x + x;
				trace_pixel *pixel = &pixels[address];

				if (pixel->queue_entry_index != NONE)
				{
					match_assert(THIS_FILE, 1105, pixel->out_of_queue);
				}
			}
		}
	}

	match_free(THIS_FILE, 1112, queue);

	if (success && periodic)
	{
		long x, y;

		printf("checking for branches...\n");

		for (y = 0; y < size_y; y++)
		{
			for (x = 0; x < size_x; x++)
			{
				long address = y * size_x + x;
				trace_pixel *pixel = &pixels[address];

				match_assert(THIS_FILE, 1132, pixel->next_pixel_count>=0);

				if (pixel->next_pixel_count > 1)
				{
					if (branch_error_count <= MAXIMUM_REPORTED_ERRORS)
					{
						error(_error_silent, "### ERROR branching wire path at pixel (%d,%d) - %d branches%s", x, y, pixel->next_pixel_count, get_error_suffix(branch_error_count));
					}

					branch_error_count++;
					err_data[address] |= 0xFF000000;
					success = false;
				}
			}
		}
	}

	if (success && closed)
	{
		long x, y;

		printf("checking for open regions ...\n");

		for (y = 0; y < size_y; y++)
		{
			for (x = 0; x < size_x; x++)
			{
				trace_pixel *pixel = &pixels[y * size_x + x];

				if (is_wire(pixel->wire_value))
				{
					long neighbor_wire_count = 0;
					dword blocked_directions = 0;

					for (long direction = 0; direction < NUMBER_OF_TRACE_DIRECTIONS; direction++)
					{
						long dx = 0;
						long dy = 0;

						if (get_direction_offset(direction, &dx, &dy, blocked_directions))
						{
							long x0 = (x + dx + size_x) % size_x;
							long y0 = (y + dy + size_y) % size_y;

							if (is_wire(pixels[y0 * size_x + x0].wire_value))
							{
								blocked_directions |= FLAG(direction);
								neighbor_wire_count++;
							}
						}
					}

					match_assert(THIS_FILE, 1198, neighbor_wire_count<=4);

					if (neighbor_wire_count != 2 || pixel->next_pixel_count != 1 || pixel->last_pixel_address == NONE)
					{
						if (open_region_error_count <= MAXIMUM_REPORTED_ERRORS)
						{
							error(_error_silent, "### ERROR open region at pixel (%d,%d) - %d neighbors%s", x, y, neighbor_wire_count, get_error_suffix(open_region_error_count));
						}

						open_region_error_count++;
						err_data[y * size_x + x] |= 0xFF000000;
						success = false;
					}
				}
			}
		}
	}

	if (success)
	{
		long x, y;
		trace_temporary_pixel *temp_pixels;
		long pass_index;

		if (periodic)
		{
			long x, y;
			long path_count = 0;

			printf("normalizing paths...\n");

			for (y = 0; y < size_y; y++)
			{
				for (x = 0; x < size_x; x++)
				{
					long seed_address = y * size_x + x;
					trace_pixel *seed_pixel = &pixels[seed_address];

					if (is_wire_seed(seed_pixel->wire_value))
					{
						trace_pixel *end_pixel = NULL;
						bool closed_path = false;
						long address = seed_address;
						real scale;

						while (address != NONE)
						{
							end_pixel = &pixels[address];
							address = end_pixel->next_pixel_address;
							match_assert(THIS_FILE, 1259, end_pixel->next_pixel_count<=1);

							if (address == seed_address)
							{
								closed_path = true;
								break;
							}
						}

						match_assert(THIS_FILE, 1269, end_pixel);

						address = seed_address;

						// the time from the seed to the end becomes the number of flow pixels
						scale = (real)end_pixel->path_flow_count;

						if (end_pixel->time > seed_pixel->time)
						{
							scale /= end_pixel->time - seed_pixel->time;
						}

						while (address != NONE)
						{
							trace_pixel *pixel = &pixels[address];
							real time = scale;

							match_assert(THIS_FILE, 1286, address>=0 && address<size_x*size_y);
							match_assert(THIS_FILE, 1287, pixel->visited);
							match_assert(THIS_FILE, 1288, !pixel->normalized);
							match_assert(THIS_FILE, 1289, pixel->seed_pixel_address==seed_address);

							if (end_pixel->time > seed_pixel->time)
							{
								time = (pixel->time - seed_pixel->time) * scale;
							}

							pixel->time = time + seed_pixel->time;
							pixel->normalized = true;
							address = pixel->next_pixel_address;

							if (address == seed_address)
							{
								break;
							}
						}

						printf(
							"\tpath %d from pixel (%d,%d)...(%d pixels, period= %d, %s)\n",
							path_count + 1,
							x,
							y,
							end_pixel->path_pixel_count,
							end_pixel->path_flow_count,
							closed_path ? "CLOSED" : "OPEN");
						path_count++;
					}
				}
			}
		}

		printf("building vectors...\n");

		for (y = 0; y < size_y; y++)
		{
			for (x = 0; x < size_x; x++)
			{
				if (pixels[y * size_x + x].visited)
				{
					real angle = pixels[y * size_x + x].time * (2.0f * _pi);

					pixels[y * size_x + x].vector.i = cosf(angle);
					pixels[y * size_x + x].vector.j = sinf(angle);
				}
				else
				{
					pixels[y * size_x + x].vector.i = 0.0f;
					pixels[y * size_x + x].vector.j = 0.0f;
				}
			}
		}

		temp_pixels = (trace_temporary_pixel *)match_malloc(THIS_FILE, 1363, pixel_count * sizeof(trace_temporary_pixel));
		match_assert(THIS_FILE, 1368, temp_pixels);

		printf("thickening wires...\n");

		for (y = 0; y < size_y; y++)
		{
			for (x = 0; x < size_x; x++)
			{
				if (is_wire(pixels[y * size_x + x].wire_value))
				{
					pixels[y * size_x + x].thickening_pass = 0;
				}
				else
				{
					pixels[y * size_x + x].thickening_pass = NONE;
				}
			}
		}

		for (pass_index = 0; pass_index < MAXIMUM_THICKENING_PASSES; pass_index++)
		{
			long changed_pixel_count = 0;

			printf("\tpass %d...", pass_index + 1);
			fflush(stdout);

			for (y = 0; y < size_y; y++)
			{
				for (x = 0; x < size_x; x++)
				{
					trace_pixel *pixel = &pixels[y * size_x + x];
					trace_temporary_pixel *temp_pixel = &temp_pixels[y * size_x + x];

					if ((is_wire(pixel->wire_value) || is_mask(pixel->wire_value)) && !pixel->visited)
					{
						real kernel[KERNEL_SIZE][KERNEL_SIZE] =
						{
							{ 1.0f, 2.0f, 1.0f },
							{ 2.0f, 0.0f, 2.0f },
							{ 1.0f, 2.0f, 1.0f }
						};
						trace_temporary_pixel sum = { { 0.0f, 0.0f }, 0.0f };
						real total_weight = 0.0f;
						bool found = false;

						for (long direction = 0; direction < NUMBER_OF_TRACE_DIRECTIONS; direction++)
						{
							long dx, dy;

							if (get_direction_offset(direction, &dx, &dy, 0))
							{
								real weight = kernel[dx + 1][dy + 1];
								long x0 = (x + dx + size_x) % size_x;
								long y0 = (y + dy + size_y) % size_y;
								trace_pixel const *pixel0 = &pixels[y0 * size_x + x0];

								if (pixel0->thickening_pass == pass_index)
								{
									sum.vector.i += weight * pixel0->vector.i;
									sum.vector.j += weight * pixel0->vector.j;
									sum.time += weight * pixel0->time;
									total_weight += weight;
									found = true;
								}
							}
						}

						if (found)
						{
							if (total_weight != 0.0f && normalize2d(&sum.vector) != 0.0f)
							{
								temp_pixel->vector = sum.vector;
								temp_pixel->time = sum.time / total_weight;
							}
							else
							{
								csmemset(temp_pixel, 0, sizeof(*temp_pixel));
							}
							pixel->visited = true;
							pixel->thickening_pass = pass_index + 1;
							changed_pixel_count++;
						}
					}
				}
			}

			for (y = 0; y < size_y; y++)
			{
				for (x = 0; x < size_x; x++)
				{
					long address = y * size_x + x;

					if (pixels[address].thickening_pass == pass_index + 1)
					{
						pixels[address].vector = temp_pixels[address].vector;
						pixels[address].time = temp_pixels[address].time;
					}
				}
			}

			if (changed_pixel_count <= 0)
			{
				printf("(done)\n");
				break;
			}

			for (long smoothing_index = 0; smoothing_index < NUMBER_OF_SMOOTHING_PASSES; smoothing_index++)
			{
				for (y = 0; y < size_y; y++)
				{
					for (x = 0; x < size_x; x++)
					{
						trace_temporary_pixel *temp_pixel = &temp_pixels[y * size_x + x];

						if (pixels[y * size_x + x].thickening_pass == pass_index + 1)
						{
							real kernel[KERNEL_SIZE][KERNEL_SIZE] =
							{
								{ 1.0f, 2.0f, 1.0f },
								{ 2.0f, 4.0f, 2.0f },
								{ 1.0f, 2.0f, 1.0f }
							};
							trace_temporary_pixel sum = { { 0.0f, 0.0f }, 0.0f };
							real total_weight = 0.0f;
							long dx, dy;

							for (dy = -1; dy <= 1; dy++)
							{
								for (dx = -1; dx <= 1; dx++)
								{
									real weight = kernel[dx + 1][dy + 1];
									long x0 = (x + dx + size_x) % size_x;
									long y0 = (y + dy + size_y) % size_y;
									trace_pixel const *pixel0 = &pixels[y0 * size_x + x0];

									if (pixel0->thickening_pass == pass_index + 1)
									{
										sum.vector.i += weight * pixel0->vector.i;
										sum.vector.j += weight * pixel0->vector.j;
										sum.time += weight * pixel0->time;
										total_weight += weight;
									}
								}
							}

							if (total_weight != 0.0f && normalize2d(&sum.vector) != 0.0f)
							{
								temp_pixel->vector = sum.vector;
								temp_pixel->time = sum.time / total_weight;
							}
							else
							{
								csmemset(temp_pixel, 0, sizeof(*temp_pixel));
							}
						}
					}
				}

				for (y = 0; y < size_y; y++)
				{
					for (x = 0; x < size_x; x++)
					{
						long address = y * size_x + x;

						if (pixels[address].thickening_pass == pass_index + 1)
						{
							pixels[address].vector = temp_pixels[address].vector;
							pixels[address].time = temp_pixels[address].time;
						}
					}
				}
			}

			printf("(%d pixels)\n", changed_pixel_count);
		}

		for (pass_index = 0; pass_index < NUMBER_OF_SMOOTHING_PASSES; pass_index++)
		{
			for (y = 0; y < size_y; y++)
			{
				for (x = 0; x < size_x; x++)
				{
					trace_pixel *pixel = &pixels[y * size_x + x];
					trace_temporary_pixel *temp_pixel = &temp_pixels[y * size_x + x];

					if (is_wire(pixel->wire_value))
					{
						temp_pixel->vector = pixel->vector;
						temp_pixel->time = pixel->time;
					}
					else if (pixel->visited)
					{
						real kernel[KERNEL_SIZE][KERNEL_SIZE] =
						{
							{ 1.0f, 2.0f, 1.0f },
							{ 2.0f, 4.0f, 2.0f },
							{ 1.0f, 2.0f, 1.0f }
						};
						trace_temporary_pixel sum = { { 0.0f, 0.0f }, 0.0f };
						real total_weight = 0.0f;
						long dx, dy;

						for (dy = -1; dy <= 1; dy++)
						{
							for (dx = -1; dx <= 1; dx++)
							{
								real weight = kernel[dx + 1][dy + 1];
								long x0 = (x + dx + size_x) % size_x;
								long y0 = (y + dy + size_y) % size_y;
								trace_pixel *pixel0 = &pixels[y0 * size_x + x0];

								if (pixel0->visited)
								{
									sum.vector.i += weight * pixel0->vector.i;
									sum.vector.j += weight * pixel0->vector.j;
									sum.time += weight * pixel0->time;
									total_weight += weight;
								}
							}
						}

						if (total_weight != 0.0f && normalize2d(&sum.vector) != 0.0f)
						{
							temp_pixel->vector = sum.vector;
							temp_pixel->time = sum.time / total_weight;
						}
						else
						{
							csmemset(temp_pixel, 0, sizeof(*temp_pixel));
						}
					}
				}
			}

			// only the pixels of the thickening pass with the number of this smoothing pass are taken over
			for (y = 0; y < size_y; y++)
			{
				for (x = 0; x < size_x; x++)
				{
					long address = y * size_x + x;

					if (pixels[address].thickening_pass == pass_index + 1)
					{
						pixels[address].vector = temp_pixels[address].vector;
						pixels[address].time = temp_pixels[address].time;
					}
				}
			}
		}

		match_free(THIS_FILE, 1632, temp_pixels);

		printf("checking for unused paths...\n");

		for (long y = 0; y < size_y; y++)
		{
			for (long x = 0; x < size_x; x++)
			{
				trace_pixel *pixel = &pixels[y * size_x + x];

				if ((is_wire(pixel->wire_value) || is_mask(pixel->wire_value)) && !pixel->visited)
				{
					if (unused_mask_error_count <= MAXIMUM_REPORTED_ERRORS)
					{
						error(_error_silent, "### ERROR unused mask at pixel (%d,%d)%s", x, y, get_error_suffix(unused_mask_error_count));
					}

					unused_mask_error_count++;
					err_data[y * size_x + x] |= 0x000000FF;
					success = false;
				}
				else if (periodic && is_wire(pixel->wire_value) && !pixel->normalized)
				{
					if (normalization_error_count <= MAXIMUM_REPORTED_ERRORS)
					{
						error(_error_silent, "### ERROR non-normalized wire at pixel (%d,%d)%s", x, y, get_error_suffix(normalization_error_count));
					}

					normalization_error_count++;
					err_data[y * size_x + x] |= 0x0000007F;
					success = false;
				}
			}
		}
	}

	if (success)
	{
		long x, y;
		real *gradient_buffer1;
		real *gradient_buffer2;

		if (closed)
		{
			long first_x = NONE;
			long first_y = NONE;
			bool found = false;

			printf("building closed path regions...\n");

			for (y = 0; y < size_y; y++)
			{
				for (x = 0; x < size_x; x++)
				{
					if (!is_wire(pixels[y * size_x + x].wire_value))
					{
						if (!found)
						{
							pixels[y * size_x + x].closed_path_region_code = 1;
							first_x = x;
							first_y = y;
							found = true;
						}
						else
						{
							pixels[y * size_x + x].closed_path_region_code = 0;
						}
					}
					else
					{
						pixels[y * size_x + x].closed_path_region_code = NONE;
					}
				}
			}

			if (found)
			{
				long queue_read_index = 0;
				queue_size = 1;
				queue = (trace_queue_entry *)match_malloc(THIS_FILE, 1746, sizeof(trace_queue_entry));

				queue[0].x = first_x;
				queue[0].y = first_y;
				long queue_write_index = 1;

				do
				{
					trace_queue_entry *entry = &queue[queue_read_index];
					trace_pixel *pixel = &pixels[entry->y * size_x + entry->x];

					match_assert(THIS_FILE, 1758, entry->x>=0 && entry->x<size_x);
					match_assert(THIS_FILE, 1759, entry->y>=0 && entry->y<size_y);
					match_assert(THIS_FILE, 1760, pixel->closed_path_region_code==1 || pixel->closed_path_region_code==2);

					for (long direction = 0; direction < NUMBER_OF_ORTHOGONAL_TRACE_DIRECTIONS; direction++)
					{
						long dx, dy;

						if (get_direction_offset(direction, &dx, &dy, 0))
						{
							long x0 = (entry->x + dx + size_x) % size_x;
							long y0 = (entry->y + dy + size_y) % size_y;
							trace_pixel *pixel0 = &pixels[y0 * size_x + x0];
							bool add_to_queue = false;

							if (pixel0->closed_path_region_code == 0)
							{
								match_assert(THIS_FILE, 1776, !is_wire(pixel0->wire_value));
								pixel0->closed_path_region_code = pixel->closed_path_region_code;
								add_to_queue = true;
							}
							else if (pixel0->closed_path_region_code == NONE)
							{
								match_assert(THIS_FILE, 1782, is_wire(pixel0->wire_value));

								// the other side of the wire is the other region
								x0 = (entry->x + 2 * dx + size_x) % size_x;
								y0 = (entry->y + 2 * dy + size_y) % size_y;
								pixel0 = &pixels[y0 * size_x + x0];

								if (pixel0->closed_path_region_code == 0)
								{
									match_assert(THIS_FILE, 1792, !is_wire(pixel0->wire_value));
									pixel0->closed_path_region_code = (pixel->closed_path_region_code & 1) + 1;
									add_to_queue = true;
								}
							}
							else if (pixel0->closed_path_region_code != pixel->closed_path_region_code && closed_region_error_count == 0)
							{
								closed_region_error_count = 1;
								printf("\t!!closed region error @ pixel[%d,%d]!! ... supressing further warnings\n", entry->x, entry->y);
							}

							if (add_to_queue)
							{
								if (queue_write_index >= queue_size)
								{
									queue_size *= 2;
									queue = (trace_queue_entry *)debug_realloc(queue, queue_size * sizeof(trace_queue_entry), false, THIS_FILE, 1817, NULL, NULL, NULL);
									entry = &queue[queue_read_index];
									match_assert(THIS_FILE, 1820, queue);
									match_assert(THIS_FILE, 1823, queue_write_index<queue_size);
								}

								queue[queue_write_index].x = x0;
								queue[queue_write_index].y = y0;
								queue_write_index++;
							}
						}
					}

					queue_read_index++;
				} while (queue_read_index < queue_write_index);

				match_free(THIS_FILE, 1834, queue);
			}
		}

		gradient_buffer1 = (real *)match_malloc(THIS_FILE, 1842, pixel_count * sizeof(real));
		gradient_buffer2 = (real *)match_malloc(THIS_FILE, 1843, pixel_count * sizeof(real));
		match_assert(THIS_FILE, 1846, gradient_buffer1);
		match_assert(THIS_FILE, 1847, gradient_buffer2);

		printf("computing gradient...\n");

		for (long pass_index = 0; pass_index < MAXIMUM_GRADIENT_PASSES; pass_index++)
		{
			real const *src_buffer = !(pass_index & 1) ? gradient_buffer1 : gradient_buffer2;
			real *dst_buffer = !(pass_index & 1) ? gradient_buffer2 : gradient_buffer1;
			real maximum_delta = 0.0f;

			printf("\tpass %d...", pass_index + 1);
			fflush(stdout);

			for (y = 0; y < size_y; y++)
			{
				for (x = 0; x < size_x; x++)
				{
					trace_pixel *pixel = &pixels[y * size_x + x];
					real gradient = 0.0f;
					bool on_border = false;
					real delta;

					if (pixel->visited && !pixel->artificial_border)
					{
						if (is_wire(pixel->wire_value))
						{
							gradient = 1.0f;
						}
						else if (pass_index == 0)
						{
							gradient = 0.5f;
						}
						else
						{
							real kernel[KERNEL_SIZE][KERNEL_SIZE] =
							{
								{ 1.0f, 2.0f, 1.0f },
								{ 2.0f, 4.0f, 2.0f },
								{ 1.0f, 2.0f, 1.0f }
							};
							real total_weight = 0.0f;
							long dx, dy;

							for (dy = -1; dy <= 1; dy++)
							{
								for (dx = -1; dx <= 1; dx++)
								{
									real weight = kernel[dx + 1][dy + 1];
									long x0 = (x + dx + size_x) % size_x;
									long y0 = (y + dy + size_y) % size_y;
									trace_pixel const *pixel0 = &pixels[y0 * size_x + x0];

									gradient += weight * src_buffer[y0 * size_x + x0];
									total_weight += weight;

									if (!pixel0->visited || pixel0->artificial_border)
									{
										on_border = true;
									}
								}
							}

							if (total_weight > 0.0f && !on_border)
							{
								gradient /= total_weight;
							}
							else
							{
								gradient = 0.0f;
							}
						}
					}

					dst_buffer[y * size_x + x] = gradient;

					if (on_border)
					{
						gradient = 1.0f / 256.0f;
					}

					delta = fabsf(pixel->gradient - gradient);

					if (delta > maximum_delta)
					{
						maximum_delta = delta;
					}

					pixel->gradient = gradient;
				}
			}

			if (maximum_delta < 1.0f / 256.0f)
			{
				printf("(done)\n");
				break;
			}

			printf("(max delta= %.03f)\n", maximum_delta);
		}

		match_free(THIS_FILE, 1955, gradient_buffer1);
		match_free(THIS_FILE, 1957, gradient_buffer2);

		printf("writing result...\n");

		for (y = 0; y < size_y; y++)
		{
			for (x = 0; x < size_x; x++)
			{
				long address = y * size_x + x;
				real time_offset = (byte)(src_data[address] >> 24) * time_scale * (1.0f / 255.0f);
				real time = time_offset + pixels[address].time;
				real phase = time - floorf(time);
				real gradient;
				real angle = time_offset * (2.0f * _pi);
				real region = 0.0f;
				real_vector2d vector;

				gradient = pixels[address].gradient;
				rotate_vector2d(&pixels[address].vector, sinf(angle), cosf(angle), &vector);

				if (closed)
				{
					if (pixels[address].closed_path_region_code != NONE)
					{
						region = (1.0f - pixels[address].gradient) * ((pixels[address].closed_path_region_code & 1) ? 1.0f : 0.0f) + pixels[address].gradient * 0.5f;
					}
					else
					{
						region = 0.5f;
					}
				}

				if (pixels[address].visited)
				{
					if (linear)
					{
						real phase = time - floorf(time);
						real descending = phase < 0.5f ? 0.0f : 1.0f;
						real ramp = phase < 0.5f ? phase * 2.0f : (1.0f - phase) * 2.0f;

						dst_data[address] = BUILD_PIXEL(REAL_TO_CHANNEL(gradient), REAL_TO_CHANNEL(ramp), REAL_TO_CHANNEL(region), REAL_TO_CHANNEL(descending));
					}
					else
					{
						dst_data[address] = BUILD_PIXEL(
							REAL_TO_CHANNEL(gradient),
							REAL_TO_CHANNEL((vector.i + 1.0f) * 0.5f),
							REAL_TO_CHANNEL(region),
							REAL_TO_CHANNEL(0.5f - vector.j * 0.5f));
					}
				}
				else if (closed)
				{
					dst_data[address] = BUILD_PIXEL(0, 0, REAL_TO_CHANNEL(region), 0);
				}

				if ((dst_data[address] & 0xFF) == 0xFF)
				{
					dst_data[address]--;
				}
			}
		}
	}

	match_free(THIS_FILE, 2044, pixels);

	if (success)
	{
		printf("done.\n");
	}

	return success;
}


static long get_opposite_direction(long direction)
{
	switch (direction)
	{
	case _trace_direction_east:
		return _trace_direction_west;
	case _trace_direction_west:
		return _trace_direction_east;
	case _trace_direction_south:
		return _trace_direction_north;
	case _trace_direction_north:
		return _trace_direction_south;
	case _trace_direction_southeast:
		return _trace_direction_northwest;
	case _trace_direction_southwest:
		return _trace_direction_northeast;
	case _trace_direction_northeast:
		return _trace_direction_southwest;
	case _trace_direction_northwest:
		return _trace_direction_southeast;
	}

	return NONE;
}

static bool process_quadratic(dword const *src_data, dword *dst_data, long size_x, long size_y)
{
	long x, y;

	match_assert(THIS_FILE, 2071, src_data);
	match_assert(THIS_FILE, 2072, dst_data);

	csmemset(dst_data, 0, size_x * size_y * sizeof(dword));

	for (y = 0; y < size_y; y++)
	{
		for (x = 0; x < size_x; x++)
		{
			long address = y * size_x + x;
			byte alpha = (byte)(src_data[address] >> 24);
			real t = alpha * (1.0f / 255.0f);
			real a = PIN((1.0f - t) * (1.0f - t), 0.0f, 1.0f);
			real b = PIN(2.0f * (1.0f - t) * t, 0.0f, 1.0f);
			real c = PIN(t * t, 0.0f, 1.0f);

			dst_data[address] = BUILD_PIXEL(alpha, REAL_TO_CHANNEL(a), REAL_TO_CHANNEL(b), REAL_TO_CHANNEL(c));

			if ((dst_data[address] & 0xFF) == 0xFF)
			{
				dst_data[address]--;
			}
		}
	}

	printf("done.\n");

	return true;
}

static bool process_plasma_control(dword const *src_data, dword *dst_data, long size_x, long size_y, real k, real e)
{
	long x, y;

	match_assert(THIS_FILE, 2122, src_data);
	match_assert(THIS_FILE, 2123, dst_data);

	csmemset(dst_data, 0, size_x * size_y * sizeof(dword));

	for (y = 0; y < size_y; y++)
	{
		for (x = 0; x < size_x; x++)
		{
			long address = y * size_x + x;
			byte alpha = (byte)(src_data[address] >> 24);
			real red = ((src_data[address] >> 16) & 0xFF) * (1.0f / 255.0f);
			real green = ((src_data[address] >> 8) & 0xFF) * (1.0f / 255.0f);
			real blue = (src_data[address] & 0xFF) * (1.0f / 255.0f);
			real value;

			if (k >= 0.0f && k != 1.0f)
			{
				blue = PIN(powf(blue, k), 0.0f, 1.0f);
			}

			value = blue < 0.5f ? 1.0f : (1.0f - blue) * blue * 4.0f;

			if (e >= 0.0f && e != 1.0f && value < 1.0f)
			{
				value = PIN(powf(value, e), 0.0f, 1.0f);
			}

			dst_data[address] = BUILD_PIXEL(
				alpha,
				REAL_TO_CHANNEL((1.0f - green) * value * red),
				REAL_TO_CHANNEL(value * green * red),
				REAL_TO_CHANNEL(1.0f - value));

			if ((dst_data[address] & 0xFF) == 0xFF)
			{
				dst_data[address]--;
			}
		}
	}

	printf("done.\n");

	return true;
}

static inline real interpolate_cubic(real const *v, real t)
{
	real p = (v[3] - v[2]) - (v[0] - v[1]);
	real q = (v[0] - v[1]) - p;
	real r = v[2] - v[0];

	return ((p * t + q) * t + r) * t + v[1];
}

static real interpolate_noise(real const *samples, real x, real y)
{
	real c[NUMBER_OF_NOISE_SAMPLES];
	long i;

	for (i = 0; i < NUMBER_OF_NOISE_SAMPLES; i++)
	{
		c[i] = interpolate_cubic(&samples[i * NUMBER_OF_NOISE_SAMPLES], x);
	}

	return interpolate_cubic(c, y);
}

static real *add_noise(long size_x, long size_y, long frequency_x, long frequency_y, real exponent, real scale, real *noise)
{
	real *frequency_noise = (real *)match_malloc(THIS_FILE, 2211, frequency_x * frequency_y * sizeof(real));

	if (frequency_noise)
	{
		csmemset(frequency_noise, 0, frequency_x * frequency_y * sizeof(real));

		if (!noise)
		{
			noise = (real *)match_malloc(THIS_FILE, 2219, size_x * size_y * sizeof(real));

			if (noise)
			{
				csmemset(noise, 0, size_x * size_y * sizeof(real));
			}
		}

		if (noise)
		{
			for (long y = 0; y < frequency_y; y++)
			{
				for (long x = 0; x < frequency_x; x++)
				{
					real value = PIN(rand() * (1.0f / RAND_MAX), 0.0f, 1.0f);

					frequency_noise[y * frequency_x + x] = powf(value, exponent);
				}
			}

			for (long y = 0; y < size_y; y++)
			{
				for (long x = 0; x < size_x; x++)
				{
					real tmp[NUMBER_OF_NOISE_SAMPLES * NUMBER_OF_NOISE_SAMPLES];
					long i, j;
					real noise_x, noise_y;

					long x0 = x * frequency_x / size_x + frequency_x - 2;
					long y0 = y * frequency_y / size_y + frequency_y - 2;

					for (j = 0; j < NUMBER_OF_NOISE_SAMPLES; j++)
					{
						for (i = 0; i < NUMBER_OF_NOISE_SAMPLES; i++)
						{
							long x3 = (x0 + i) % frequency_x;
							long y3 = (y0 + j) % frequency_y;

							match_assert(THIS_FILE, 2265, x3>=0 && x3<frequency_x);
							match_assert(THIS_FILE, 2266, y3>=0 && y3<frequency_x);

							tmp[j * NUMBER_OF_NOISE_SAMPLES + i] = frequency_noise[y3 * frequency_x + x3];
						}
					}

					noise_x = (real)(x * frequency_x) / (real)size_x;
					noise_y = (real)(y * frequency_y) / (real)size_y;

					match_assert(THIS_FILE, 2277, x>=0 && x<size_x);
					match_assert(THIS_FILE, 2278, y>=0 && y<size_y);

					noise[y * size_x + x] += interpolate_noise(tmp, noise_x - floorf(noise_x), noise_y - floorf(noise_y)) * scale;
				}
			}
		}

		match_free(THIS_FILE, 2288, frequency_noise);
	}

	return noise;
}

static void blur_noise(long size_x, long size_y, real *noise, long pass_count)
{
	long buffer_size = size_x * size_y * sizeof(real);
	real *temporary_buffer = (real *)match_malloc(THIS_FILE, 2300, buffer_size);

	match_assert(THIS_FILE, 2302, noise);

	if (temporary_buffer)
	{
		real *src_buffer = noise;
		real *dst_buffer = temporary_buffer;
		long pass_index;

		for (pass_index = 0; pass_index < pass_count; pass_index++)
		{
			real *swap_buffer;
			long x, y;

			for (y = 0; y < size_y; y++)
			{
				for (x = 0; x < size_x; x++)
				{
					real k_filter_kernel[KERNEL_SIZE][KERNEL_SIZE] =
					{
						{ 1.0f, 2.0f, 1.0f },
						{ 2.0f, 4.0f, 2.0f },
						{ 1.0f, 2.0f, 1.0f }
					};
					real sum = 0.0f;
					long i, j;

					for (j = 0; j < KERNEL_SIZE; j++)
					{
						for (i = 0; i < KERNEL_SIZE; i++)
						{
							long x2 = (x + size_x - 1 + i) % size_x;
							long y2 = (y + size_y - 1 + j) % size_y;

							match_assert(THIS_FILE, 2337, x2>=0 && x2<size_x);
							match_assert(THIS_FILE, 2338, y2>=0 && y2<size_y);

							sum += src_buffer[y2 * size_x + x2] * k_filter_kernel[i][j];
						}
					}

					dst_buffer[y * size_x + x] = sum * (1.0f / 16.0f);
				}
			}

			swap_buffer = src_buffer;
			src_buffer = dst_buffer;
			dst_buffer = swap_buffer;

			match_assert(THIS_FILE, 2353, src_buffer!=dst_buffer);
		}

		if (src_buffer != noise)
		{
			csmemcpy(noise, src_buffer, buffer_size);
		}

		match_free(THIS_FILE, 2363, temporary_buffer);
	}
}

static void normalize_noise(long size_x, long size_y, real *noise)
{
	real minimum = 0.0f;
	real maximum = 0.0f;

	match_assert(THIS_FILE, 2379, noise);

	for (long y = 0; y < size_y; y++)
	{
		for (long x = 0; x < size_x; x++)
		{
			real value = noise[y * size_x + x];

			if (x == 0 && y == 0)
			{
				minimum = value;
				maximum = value;
			}
			else
			{
				minimum = MIN(value, minimum);
				maximum = MAX(value, maximum);
			}
		}
	}

	if (minimum < maximum)
	{
		real scale = 1.0f / (maximum - minimum);

		for (long y = 0; y < size_y; y++)
		{
			for (long x = 0; x < size_x; x++)
			{
				real value = (noise[y * size_x + x] - minimum) * scale;

				noise[y * size_x + x] = PIN(value, 0.0f, 1.0f);
			}
		}
	}
	else
	{
		csmemset(noise, 0, size_x * size_y * sizeof(real));
	}
}

real *build_noise(long size_x, long size_y, long skip_low_octaves, long skip_high_octaves, real roughness, long blur_count)
{
	real *noise = NULL;
	long maximum_octave = 0;
	long octave;

	if (roughness < 0.0f || roughness > 1.0f)
	{
		printf("roughness is %f, should be in range [0,1]\n", roughness);
		roughness = PIN(roughness, 0.0f, 1.0f);
	}

	while ((1 << maximum_octave) < MIN(size_x, size_y))
	{
		maximum_octave++;
	}

	for (octave = 2; octave <= maximum_octave; octave++)
	{
		long frequency = 1 << octave;

		if (octave > maximum_octave - skip_high_octaves)
		{
			break;
		}

		real scale = powf(2.0f - roughness, -(real)(octave - 2));
		bool skip = octave - 2 < skip_low_octaves;

		if (!skip)
		{
			printf("building octave %dx%d (scale= %f)...\n", frequency, frequency, scale);
		}
		else
		{
			scale = 0.0f;
		}

		// an octave that is skipped is built all the same, so that the random numbers of the next ones stay
		noise = add_noise(size_x, size_y, frequency, frequency, 1.0f, scale, noise);

		if (skip)
		{
			printf("skipping octave %dx%d ...\n", frequency, frequency);
		}
	}

	if (noise)
	{
		if (blur_count > 0)
		{
			printf("blurring %d times ...\n", blur_count);
			blur_noise(size_x, size_y, noise, blur_count);
		}

		printf("normalizing ...\n");
		normalize_noise(size_x, size_y, noise);
	}
	else
	{
		long buffer_size = size_x * size_y * sizeof(real);

		noise = (real *)match_malloc(THIS_FILE, 2506, buffer_size);

		if (noise)
		{
			// made up: both sides are the same and leave no test in the code. A use of octave after the loop gives noise and
			// blur_count the registers of the original; what the original had here is not known (Halo 2 Vista has no such use)
			octave > 2 ? csmemset(noise, 0, buffer_size) : csmemset(noise, 0, buffer_size);
		}
	}

	return noise;
}

static bool process_noise(dword *dst_data, long size_x, long size_y, long skip_low_octaves, long skip_high_octaves, real roughness, long blur_count, long seed)
{
	real *noise;

	match_assert(THIS_FILE, 2531, dst_data);

	csmemset(dst_data, 0, size_x * size_y * sizeof(dword));

	srand(MAX(seed, 1));
	noise = build_noise(size_x, size_y, skip_low_octaves, skip_high_octaves, roughness, blur_count);

	// the noise is not freed
	if (noise)
	{
		long x, y;

		for (y = 0; y < size_y; y++)
		{
			for (x = 0; x < size_x; x++)
			{
				long address = y * size_x + x;
				byte value = (byte)PIN(floorf(noise[address] * 256.0f), 0.0f, 255.0f);

				dst_data[address] = BUILD_PIXEL(value, value, value, value);
			}
		}
	}

	printf("done.\n");

	return true;
}

static bool process_convolution(dword const *src_data, dword *dst_data, long size_x, long size_y, long pass_count, long blur_pass_count, real exponent, real bias)
{
	real *buffers[NUMBER_OF_CONVOLUTION_BUFFERS];
	long x, y;
	long pass_index;
	long buffer_size;

	match_assert(THIS_FILE, 2593, src_data);
	match_assert(THIS_FILE, 2594, dst_data);

	buffer_size = size_x * size_y * sizeof(real);
	csmemset(dst_data, 0, buffer_size);

	buffers[0] = (real *)match_malloc(THIS_FILE, 2598, buffer_size);
	buffers[1] = (real *)match_malloc(THIS_FILE, 2599, buffer_size);
	buffers[2] = (real *)match_malloc(THIS_FILE, 2600, buffer_size);
	buffers[3] = (real *)match_malloc(THIS_FILE, 2601, buffer_size);

	match_assert(THIS_FILE, 2603, buffers[0]);
	match_assert(THIS_FILE, 2604, buffers[1]);
	match_assert(THIS_FILE, 2605, buffers[2]);
	match_assert(THIS_FILE, 2606, buffers[3]);

	for (y = 0; y < size_y; y++)
	{
		for (x = 0; x < size_x; x++)
		{
			dword pixel = src_data[y * size_x + x];

			buffers[3][y * size_x + x] = (pixel >> 24) * (1.0f / 255.0f);
			buffers[0][y * size_x + x] = ((pixel >> 16) & 0xFF) * (1.0f / 255.0f);
			buffers[1][y * size_x + x] = ((pixel >> 8) & 0xFF) * (1.0f / 255.0f);
			buffers[2][y * size_x + x] = (pixel & 0xFF) * (1.0f / 255.0f);
		}
	}

	for (pass_index = 0; pass_index < pass_count; pass_index++)
	{
		long buffer_index;

		printf("pass %d ...\n", pass_index + 1);

		for (buffer_index = 0; buffer_index < NUMBER_OF_CONVOLUTION_BUFFERS; buffer_index++)
		{
			for (y = 0; y < size_y; y++)
			{
				for (x = 0; x < size_x; x++)
				{
					real value = buffers[buffer_index][y * size_x + x];

					buffers[buffer_index][y * size_x + x] = PIN(powf(value, exponent) + bias, 0.0f, 1.0f);
				}
			}

			blur_noise(size_x, size_y, buffers[buffer_index], blur_pass_count);
		}
	}

	for (y = 0; y < size_y; y++)
	{
		for (x = 0; x < size_x; x++)
		{
			dst_data[y * size_x + x] = BUILD_PIXEL(
				REAL_TO_CHANNEL(buffers[3][y * size_x + x]),
				REAL_TO_CHANNEL(buffers[0][y * size_x + x]),
				REAL_TO_CHANNEL(buffers[1][y * size_x + x]),
				REAL_TO_CHANNEL(buffers[2][y * size_x + x]));

			if ((dst_data[y * size_x + x] & 0xFF) == 0xFF)
			{
				dst_data[y * size_x + x]--;
			}
		}
	}

	match_free(THIS_FILE, 2663, buffers[0]);
	match_free(THIS_FILE, 2664, buffers[1]);
	match_free(THIS_FILE, 2665, buffers[2]);
	match_free(THIS_FILE, 2666, buffers[3]);

	printf("done.\n");

	return true;
}

static bool process_gradient(dword *dst_data, long size_x, long size_y, real exponent, char const *options)
{
	long type = _gradient_linear;
	long x, y;

	match_assert(THIS_FILE, 2689, dst_data);

	csmemset(dst_data, 0, size_x * size_y * sizeof(dword));

	if (strstr(options, "cosine"))
	{
		type = _gradient_cosine;
	}
	else if (strstr(options, "spike"))
	{
		type = _gradient_spike;
	}

	for (y = 0; y < size_y; y++)
	{
		for (x = 0; x < size_x; x++)
		{
			real u = (real)x / (real)(size_x - 1);
			real v = (real)y / (real)(size_y - 1);
			real w = 0.0f;

			if (exponent != 0.0f && exponent != 1.0f)
			{
				u = powf(u, exponent);
				v = powf(v, exponent);
				w = v;
			}

			if (type == _gradient_cosine)
			{
				u = PIN(0.5f - cosf(u * _pi) * 0.5f, 0.0f, 1.0f);
				v = PIN(0.5f - cosf(v * _pi) * 0.5f, 0.0f, 1.0f);
				w = v;
			}
			else if (type == _gradient_spike)
			{
				real distance;

				u = u + u - 1.0f;
				v = v + v - 1.0f;
				distance = 1.0f - fabs(u * u > v * v ? u : v);
				w = 1.0f - sqrt(1.0f - distance * distance);
			}

			dst_data[y * size_x + x] = BUILD_PIXEL(REAL_TO_CHANNEL(v * u), REAL_TO_CHANNEL(w), REAL_TO_CHANNEL(u), REAL_TO_CHANNEL(u));
		}
	}

	printf("done.\n");

	return true;
}

static void build_procedural_map(char **arguments, char const *command)
{
	long size_x = atoi(arguments[1]);
	long size_y = atoi(arguments[2]);

	if (size_x >= MINIMUM_PROCEDURAL_BITMAP_SIZE && size_y >= MINIMUM_PROCEDURAL_BITMAP_SIZE &&
		size_x <= MAXIMUM_PROCEDURAL_BITMAP_SIZE && size_y <= MAXIMUM_PROCEDURAL_BITMAP_SIZE &&
		!(size_x & (size_x - 1)) && !(size_y & (size_y - 1)))
	{
		bitmap_data *bitmap = bitmap_2d_new((short)size_x, (short)size_y, 0, _bitmap_format_a8r8g8b8, 0);

		if (bitmap)
		{
			bool known_command = true;
			bool success;

			if (strcmp(command, "noise") == 0)
			{
				success = process_noise(
					(dword *)bitmap->base_address,
					bitmap->width,
					bitmap->height,
					atoi(arguments[3]),
					atoi(arguments[4]),
					(real)atof(arguments[5]),
					atoi(arguments[6]),
					atoi(arguments[7]));
			}
			else if (strcmp(command, "gradient") == 0)
			{
				success = process_gradient((dword *)bitmap->base_address, bitmap->width, bitmap->height, (real)atof(arguments[3]), arguments[4]);
			}
			else
			{
				error(_error_silent, "### unknown command \"%s\"", command);
				known_command = false;
			}

			if (known_command)
			{
				s_file_reference file = build_output_file_reference(arguments[0], command, success);
				char const *tiff_error = tiff_export(&file, bitmap);

				if (tiff_error)
				{
					error(_error_silent, "### ERROR %s", tiff_error);
				}
			}

			bitmap_delete(bitmap);
		}
		else
		{
			error(_error_silent, "### ERROR failed to create new bitmap");
		}
	}
	else
	{
		error(_error_silent, "### ERROR bitmap must be between 16 and 4096 pixels in size, and power-of-two dimensions");
	}
}

void build_noise_map(char **arguments)
{
	build_procedural_map(arguments, "noise");
}

void build_gradient_map(char **arguments)
{
	build_procedural_map(arguments, "gradient");
}

static void build_processed_map(char **arguments, char const *command)
{
	s_file_reference source_file;

	if (strstr(arguments[0], "--.tif"))
	{
		if (tool_build_paths(arguments[0], NULL, &source_file, NULL, NULL))
		{
			bitmap_data *source_bitmap = NULL;
			char const *tiff_error = tiff_import(&source_file, &source_bitmap, NULL, NONE);
			bitmap_data *bitmap = bitmap_2d_new(source_bitmap->width, source_bitmap->height, 0, source_bitmap->format, source_bitmap->flags);
			bitmap_data *error_bitmap = bitmap_2d_new(source_bitmap->width, source_bitmap->height, 0, source_bitmap->format, source_bitmap->flags);

			if (!tiff_error)
			{
				if (bitmap && error_bitmap)
				{
					bitmap_data *result_bitmap = bitmap;
					bool known_command = true;
					bool success = false;

					if (strcmp(command, "trace") == 0)
					{
						real time_bias = (real)atof(arguments[2]);
						real time_scale = (real)atof(arguments[3]);
						real minimum_delta_time = (real)atof(arguments[4]);
						real maximum_delta_time = (real)atof(arguments[5]);
						real maximum_step = minimum_delta_time != maximum_delta_time ? maximum_delta_time * (1.0f / 256.0f) : 1.0f / 16.0f;
						real minimum_step = minimum_delta_time != maximum_delta_time ? minimum_delta_time * (1.0f / 256.0f) : 0.0f;

						real scale = time_scale != 0.0f ? time_scale : 1.0f;

						success = process_trace(
							(dword const *)source_bitmap->base_address,
							(dword *)bitmap->base_address,
							(dword *)error_bitmap->base_address,
							bitmap->width,
							bitmap->height,
							time_bias,
							scale,
							minimum_step,
							maximum_step,
							true,
							strstr(arguments[1], "linear") != NULL,
							strstr(arguments[1], "closed") != NULL,
							strstr(arguments[1], "periodic") != NULL);
					}
					else if (strcmp(command, "quadratic") == 0)
					{
						success = process_quadratic(
							(dword const *)source_bitmap->base_address,
							(dword *)bitmap->base_address,
							source_bitmap->width,
							source_bitmap->height);
					}
					else if (strcmp(command, "plasma_control") == 0)
					{
						success = process_plasma_control(
							(dword const *)source_bitmap->base_address,
							(dword *)bitmap->base_address,
							source_bitmap->width,
							source_bitmap->height,
							(real)atof(arguments[1]),
							(real)atof(arguments[2]));
					}
					else if (strcmp(command, "convolution") == 0)
					{
						success = process_convolution(
							(dword const *)source_bitmap->base_address,
							(dword *)bitmap->base_address,
							source_bitmap->width,
							source_bitmap->height,
							atoi(arguments[1]),
							atoi(arguments[2]),
							(real)atof(arguments[3]),
							(real)atof(arguments[4]));
					}
					else
					{
						error(_error_silent, "### unknown command \"%s\"", command);
						known_command = false;
					}

					if (known_command)
					{
						if (!success)
						{
							error(_error_silent, "### writing error bitmap...");
							result_bitmap = error_bitmap;
						}

						s_file_reference file = build_output_file_reference(arguments[0], command, success);

						tiff_error = tiff_export(&file, result_bitmap);

						if (tiff_error)
						{
							error(_error_silent, "### ERROR %s", tiff_error);
						}
					}
				}
				else
				{
					error(_error_silent, "### ERROR failed to create new bitmap");
				}

				if (bitmap)
				{
					bitmap_delete(bitmap);
				}

				if (error_bitmap)
				{
					bitmap_delete(error_bitmap);
				}
			}
			else
			{
				error(_error_silent, "### ERROR %s", tiff_error);
			}
		}
		else
		{
			error(_error_silent, "### ERROR no files found!");
		}
	}
	else
	{
		error(_error_silent, "### ERROR source map must end in \"--.tif\"!");
	}
}

void build_trace_map(char **arguments)
{
	build_processed_map(arguments, "trace");
}

void build_quadratic_map(char **arguments)
{
	build_processed_map(arguments, "quadratic");
}

void build_plasma_control_map(char **arguments)
{
	build_processed_map(arguments, "plasma_control");
}

void build_convolution_map(char **arguments)
{
	build_processed_map(arguments, "convolution");
}
