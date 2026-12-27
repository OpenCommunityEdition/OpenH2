/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/files.h"
#include "tool/xsync.h"

/* ---------- constants */

#define THIS_FILE ".\\import_file_index_builder.cpp"

/* ---------- types */

struct s_import_file_index_builder_data
{
	s_file_reference const *file_references;
	long file_reference_count;
	long file_reference_index;
	bool use_current_time;
};

/* ---------- prototypes */

static bool import_file_index_builder_next(void *user_data, s_file_reference *file, s_file_last_modification_date *date);
static void import_file_index_builder_reset(void *user_data);

/* ---------- code */

static bool import_file_index_builder_next(void *user_data, s_file_reference *file, s_file_last_modification_date *date)
{
	s_import_file_index_builder_data *data = (s_import_file_index_builder_data *)user_data;
	bool result = false;

	if (data->file_reference_index < data->file_reference_count)
	{
		file_reference_copy(file, &data->file_references[data->file_reference_index]);
		if (data->use_current_time)
		{
			get_current_file_time(date);
		}
		else
		{
			file_get_last_modification_date(&data->file_references[data->file_reference_index], date);
		}
		data->file_reference_index++;
		result = true;
	}

	return result;
}

static void import_file_index_builder_reset(void *user_data)
{
	s_import_file_index_builder_data *data = (s_import_file_index_builder_data *)user_data;

	data->file_reference_index = 0;
}

void sync_files(s_file_reference const *file_references, long file_reference_count, bool update_existing_files, unsigned long flags)
{
	s_import_file_index_builder_data context;
	sync_file_index_builder index_builder;

	match_assert(THIS_FILE, 29, file_references || file_reference_count==0);

	context.file_references = file_references;
	context.file_reference_count = file_reference_count;
	context.file_reference_index = 0;
	context.use_current_time = update_existing_files;

	index_builder.user_data = &context;
	index_builder.next_proc = import_file_index_builder_next;
	index_builder.reset_proc = import_file_index_builder_reset;
	index_builder.update_existing_files = true; // and that is all: tag_files_sync_custom is gone in 2007
}
