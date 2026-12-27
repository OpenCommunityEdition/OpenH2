#ifndef __MODEL_NODE_SEARCH_H__
#define __MODEL_NODE_SEARCH_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/array.h"

/* ---------- types */

struct intermediate_node;
struct s_file_reference;

/* ---------- prototypes/MODEL_NODE_SEARCH.CPP */

bool find_render_directory(s_file_reference const *directory, s_file_reference *render_directory, bool get_latest_files);
bool find_model_nodes(s_file_reference const *directory, array_template<intermediate_node> *nodes, unsigned long *checksum);

#endif // __MODEL_NODE_SEARCH_H__
