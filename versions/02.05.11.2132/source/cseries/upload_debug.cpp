/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/runtime_state.h"
#include "cseries/upload_debug.h"
#include "tag_files/files.h"
#include "networking/tools/network_debug_dump.h"
#include "tag_files/tag_files.h"

/* ---------- types */

struct s_upload_debug_datum
{
	bool (*init_proc)(file_reference *reference);
	bool (*query_proc)(file_reference *reference);
	void (*complete_proc)(void);
	bool upload_in_progress;
	bool upload_complete;
};

/* ---------- prototypes */

static void upload_debug_completion_callback(void *context);

/* ---------- globals */

s_upload_debug_datum g_upload_debug_table[] =
{
	{ upload_error_file_start, upload_error_file_query, upload_error_file_complete },
	{ runtime_state_upload_init, runtime_state_upload_query, runtime_state_upload_complete }
};

/* ---------- code */

bool upload_debug_start(void)
{
	bool success = false;

	for (unsigned long index = 0; index < NUMBEROF(g_upload_debug_table); index++)
	{
		s_upload_debug_datum *datum = &g_upload_debug_table[index];
		file_reference reference;

		if (!datum->upload_in_progress && datum->init_proc && datum->init_proc(&reference) && file_exists(&reference) && !datum->upload_in_progress)
		{
			char path[k_maximum_filename_length];

			datum->upload_in_progress = true;
			datum->upload_complete = false;
			success = true;
			file_reference_get_fullpath(&reference, path);
			netdebug_upload_file(NULL, path, upload_debug_completion_callback, (void *)index);
		}
	}

	return success;
}

static void upload_debug_completion_callback(void *context)
{
	unsigned long index = (unsigned long)context;

	if (IN_RANGE(index, 0, NUMBEROF(g_upload_debug_table) - 1))
	{
		g_upload_debug_table[(unsigned long)context].upload_complete = true;
	}
}

bool upload_debug_complete(void)
{
	bool success = true;

	for (unsigned long index = 0; index < NUMBEROF(g_upload_debug_table); index++)
	{
		s_upload_debug_datum *datum = &g_upload_debug_table[index];

		if (datum->upload_in_progress)
		{
			success = success && datum->upload_complete;

			if (datum->upload_complete)
			{
				if (datum->complete_proc)
				{
					datum->complete_proc();
				}

				datum->upload_in_progress = false;
			}
		}
	}

	return success;
}

bool upload_debug_get_output(char *buffer, long buffer_length)
{
	bool success = true;

	if (buffer != NULL && buffer_length != 0)
	{
		*buffer = '\0';

		for (unsigned long index = 0; index < NUMBEROF(g_upload_debug_table); index++)
		{
			s_upload_debug_datum *datum = &g_upload_debug_table[index];
			file_reference reference;

			if ((datum->upload_in_progress || datum->upload_complete) && datum->query_proc && datum->query_proc(&reference))
			{
				char path[k_maximum_filename_length];

				file_reference_get_fullpath(&reference, path);
				csnzappendf(buffer, buffer_length, "\r\nuploading %s to server... %s", tag_name_strip_path(path), datum->upload_complete ? " done!" : "");
			}
		}
	}

	return success;
}
