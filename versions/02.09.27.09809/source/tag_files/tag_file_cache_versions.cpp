/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_file_cache_versions.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\tag_files\\tag_file_cache_versions.cpp"

/* ---------- code */

/* A higher number makes the tags whose groups have this kind of resource be processed again. */
void tag_file_cache_get_versions(c_tag_file_cache_versions *out_cache_versions)
{
	match_assert(THIS_FILE, 13, out_cache_versions);

	out_cache_versions->set_all(NONE);
	(*out_cache_versions)[0] = 1;
	(*out_cache_versions)[1] = 2;
	(*out_cache_versions)[2] = 5;
	(*out_cache_versions)[3] = 3;
	(*out_cache_versions)[4] = 4;
	(*out_cache_versions)[5] = 3;
	(*out_cache_versions)[6] = 6;
}
