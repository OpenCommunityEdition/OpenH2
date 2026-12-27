#ifndef __LIPSYNC_TRACK_IMPORTER_H__
#define __LIPSYNC_TRACK_IMPORTER_H__
#pragma once

/* ---------- types */

struct s_file_reference;
struct tag_data;

/* ---------- prototypes/LIPSYNC_TRACK_IMPORTER.CPP */

bool import_lipsync_track(s_file_reference const *file, tag_data *lipsync_data);

#endif // __LIPSYNC_TRACK_IMPORTER_H__
