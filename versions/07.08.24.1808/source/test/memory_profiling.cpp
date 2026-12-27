/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/allocation.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "main/console.h"
#include "math/random_math.h"
#include "memory/rockall_allocator.h"
#include "memory/rockall_heap.h"
#include "memory/static_arrays.h"
#include "networking/network_memory.h"
#include "tag_files/files.h"
#include "test/memory_profiling.h"
#include "test/test_xcr.h"

/* ---------- constants */

#define THIS_FILE "..\\test\\memory_profiling.cpp"

long const k_max_allocation_count = 102400;
short const k_max_deallocation_percentage = 100;

/* ---------- prototypes */

static void test_memory_allocators_internal(long allocation_count, short min_size, short max_size, short deallocation_percentage, long random_seed, char const *file_name);
static real performance_test_for_allocator(c_allocation_base *allocation, long allocation_count, short min_size, short max_size, short deallocation_percentage, long random_seed);

/* ---------- globals */

char const *k_result_header_format_string = "Allocations: %d, Size range: %d-%d, Random seed: %d";
char const *k_results_format_string = "%s: %f sec";
char const *k_system_allocation_name = "c_system_allocation";
char const *k_normal_allocation_name = "c_normal_allocation";
char const *k_user_interface_allocation_name = "c_user_interface_allocation";
#ifndef TAG_BUILD
char const *k_rockall_allocation_name = "c_rockall_allocator with c_fixed_memory_rockall_heap";
#endif
char const *k_report_separator = "*************************************************************";

/* ---------- public code */

void test_memory_allocators(long allocation_count, short min_size, short max_size, short deallocation_percentage, long random_seed)
{
	test_memory_allocators_internal(allocation_count, min_size, max_size, deallocation_percentage, random_seed, NULL);
}

void test_memory_allocators_dump_to_file(long allocation_count, short min_size, short max_size, short deallocation_percentage, long random_seed, char const *file_name)
{
	test_memory_allocators_internal(allocation_count, min_size, max_size, deallocation_percentage, random_seed, file_name);
}

#ifndef TAG_BUILD
void test_xcr_monkey_enable(bool setting)
{
}
#endif

/* ---------- private code */

static void test_memory_allocators_internal(long allocation_count, short min_size, short max_size, short deallocation_percentage, long random_seed, char const *file_name)
{
	real elapsed_time = 0.0f;
	char result_string[1024] = {0};
	char temp_format_string[1024] = {0};
	c_allocation_base *user_interface_allocation = NULL;

	if (allocation_count <= 0 || allocation_count > k_max_allocation_count)
	{
		error(_error_silent, "allocation count should be between 0 and %i", k_max_allocation_count);
		return;
	}
	else if (min_size > max_size)
	{
		error(_error_silent, "lower bound is greater than higher bound for size range");
		return;
	}
	else if (deallocation_percentage < 0 || deallocation_percentage > k_max_deallocation_percentage)
	{
		error(_error_silent, "deallocation percentage should be between 0 and %i", k_max_deallocation_percentage);
		return;
	}
	else
	{
		csnzprintf(result_string, sizeof(result_string), sizeof(result_string), k_result_header_format_string, allocation_count, min_size, max_size, random_seed);
		console_printf(result_string);
		csstrnzcat(result_string, "\r\n", sizeof(result_string));

		if (g_system_allocation != NULL)
		{
			elapsed_time = performance_test_for_allocator(g_system_allocation, allocation_count, min_size, max_size, deallocation_percentage, random_seed);
			csnzprintf(temp_format_string, sizeof(temp_format_string), sizeof(temp_format_string), k_results_format_string, k_system_allocation_name, elapsed_time);
			csstrnzcat(result_string, temp_format_string, sizeof(result_string));
			console_printf(temp_format_string);
			csstrnzcat(result_string, "\r\n", sizeof(result_string));
		}
		else
		{
			error(_error_silent, "could not do performance tests for g_system_allocation, is NULL");
		}

		if (g_normal_allocation != NULL)
		{
			elapsed_time = performance_test_for_allocator(g_normal_allocation, allocation_count, min_size, max_size, deallocation_percentage, random_seed);
			csnzprintf(temp_format_string, sizeof(temp_format_string), sizeof(temp_format_string), k_results_format_string, k_normal_allocation_name, elapsed_time);
			csstrnzcat(result_string, temp_format_string, sizeof(result_string));
			console_printf(temp_format_string);
			csstrnzcat(result_string, "\r\n", sizeof(result_string));
		}
		else
		{
			error(_error_silent, "could not do performance tests for g_normal_allocation, is NULL");
		}

		user_interface_allocation = NULL;
		if (user_interface_allocation != NULL)
		{
			elapsed_time = performance_test_for_allocator(user_interface_allocation, allocation_count, min_size, max_size, deallocation_percentage, random_seed);
			csnzprintf(temp_format_string, sizeof(temp_format_string), sizeof(temp_format_string), k_results_format_string, k_user_interface_allocation_name, elapsed_time);
			csstrnzcat(result_string, temp_format_string, sizeof(result_string));
			console_printf(temp_format_string);
			csstrnzcat(result_string, "\r\n", sizeof(result_string));
		}
		else
		{
			error(_error_silent, "could not do performance tests for user_interface_allocation, is NULL");
		}

#ifndef TAG_BUILD
		{
			c_rockall_heap *rockall_heap = get_networking_rockall_heap();

			if (rockall_heap != NULL)
			{
				c_rockall_allocator rockall_allocation(rockall_heap);

				elapsed_time = performance_test_for_allocator(&rockall_allocation, allocation_count, min_size, max_size, deallocation_percentage, random_seed);
				csnzprintf(temp_format_string, sizeof(temp_format_string), k_results_format_string, k_rockall_allocation_name, elapsed_time);
				csstrnzcat(result_string, temp_format_string, sizeof(result_string));
				console_printf(temp_format_string);
				csstrnzcat(result_string, "\r\n", sizeof(result_string));
			}
			else
			{
				error(_error_silent, "could not do performance tests for rockall_heap, is NULL");
			}
		}
#endif

		if (file_name != NULL)
		{
			s_file_reference memory_file;
			unsigned long file_open_error = 0;
			unsigned long open_flags = FLAG(_permission_write_bit);
			bool success = true;

			file_reference_create_from_path(&memory_file, file_name, false);

			if (!file_exists(&memory_file))
			{
				success = file_create(&memory_file);

				if (!success)
				{
					error(_error_silent, "could not create file to dump memory test results");
				}
			}
			else
			{
				open_flags |= FLAG(_permission_write_append_bit);
			}

			success = success && file_open(&memory_file, open_flags, &file_open_error);

			if (success)
			{
				file_write(&memory_file, strlen(result_string), result_string);
				file_write(&memory_file, strlen("\r\n"), "\r\n");
				file_write(&memory_file, strlen(k_report_separator), k_report_separator);
				file_write(&memory_file, strlen("\r\n"), "\r\n");
				file_close(&memory_file);
			}
			else
			{
				error(_error_silent, "could not open the file to dump memory test results");
			}
		}
	}
}

static real performance_test_for_allocator(c_allocation_base *allocation, long allocation_count, short min_size, short max_size, short deallocation_percentage, long random_seed)
{
	long allocation_index = 0;
	long deallocation_index = 0;
	real elapsed_time = 0.0f;
	c_static_stack<void *, k_max_allocation_count> memory_allocations;
	void *memory_block = NULL;
	long allocation_size = 0;
	bool allocation_successful = true;
	c_stop_watch stop_watch;

	stop_watch.hold();

	if (allocation_count <= 0 || allocation_count > k_max_allocation_count)
	{
		error(_error_silent, "allocation count should be between 0 and %i", k_max_allocation_count);
		goto finished;
	}

	if (min_size > max_size)
	{
		error(_error_silent, "lower bound is greater than higher bound for size range");
		goto finished;
	}

	if (deallocation_percentage < 0 || deallocation_percentage > k_max_deallocation_percentage)
	{
		error(_error_silent, "deallocation percentage should be between 0 and %i", k_max_deallocation_percentage);
		goto finished;
	}

	set_random_seed(random_seed);
	allocation_index = 0;
	allocation_successful = true;

	while (allocation_successful && allocation_index < allocation_count)
	{
		allocation_size = _random_range(get_random_seed_address(), "tests for memory allocation", THIS_FILE, 145, min_size, max_size + 1);

		stop_watch.start();
		memory_block = allocation->ALLOCATE(allocation_size, THIS_FILE, 149, "", "", "");
		stop_watch.hold();

		allocation_successful = memory_block != NULL;

		if (allocation_successful)
		{
			memory_allocations.push();
			*memory_allocations.get(memory_allocations.top()) = memory_block;

			if (_random_range(get_random_seed_address(), "deallocation percentage for memory tests", THIS_FILE, 164, 0, k_max_deallocation_percentage) < deallocation_percentage)
			{
				long random_deallocation_index = (long)(_real_random(get_random_seed_address(), "random deallocation index", THIS_FILE, 168) * (memory_allocations.count() - 1));

				memory_block = *memory_allocations.get(random_deallocation_index);

				stop_watch.start();
				allocation->DEALLOCATE(memory_block, THIS_FILE, 174);
				stop_watch.hold();

				*memory_allocations.get(random_deallocation_index) = *memory_allocations.get(memory_allocations.top());
				memory_allocations.pop();
			}

			allocation_index++;
		}
	}

	elapsed_time = stop_watch.total_elapsed_time_in_seconds();

	if (!allocation_successful)
	{
		error(_error_silent, "could not allocate the memory requested");
	}

	for (deallocation_index = 0; deallocation_index < memory_allocations.count(); deallocation_index++)
	{
		allocation->DEALLOCATE(*memory_allocations.get(deallocation_index), THIS_FILE, 201);
	}

finished:

	return elapsed_time;
}
