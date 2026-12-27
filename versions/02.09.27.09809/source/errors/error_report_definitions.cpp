/* ---------- headers */

#include "cseries/cseries.h"
#include "errors/error_report.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	MAXIMUM_ERROR_REPORT_CATEGORIES = 64,
	MAXIMUM_REPORTS_PER_ERROR_REPORT_CATEGORY = 1024 * 1024,
	MAXIMUM_VERTICES_PER_ERROR_REPORT = 1024 * 1024,
	MAXIMUM_VECTORS_PER_ERROR_REPORT = 1024 * 1024,
	MAXIMUM_LINES_PER_ERROR_REPORT = 1024 * 1024,
	MAXIMUM_TRIANGLES_PER_ERROR_REPORT = 1024 * 1024,
	MAXIMUM_QUADS_PER_ERROR_REPORT = 1024 * 1024,
	MAXIMUM_COMMENTS_PER_ERROR_REPORT = 1024 * 1024
};

long const k_vertices_per_line_count = 2;
long const k_vertices_per_triangle_count = 3;
long const k_vertices_per_quad_count = 4;

/* ---------- globals */

TAG_ENUM(error_report_type_enum, NUMBER_OF_ERROR_REPORT_TYPES)
{
	"silent",
	"comment",
	"warning",
	"error"
};

TAG_FLAGS(error_report_flags, NUMBER_OF_ERROR_REPORT_FLAGS)
{
	"rendered",
	"tangent-space",
	"non-critical",
	"lightmap light",
	"report key is valid"
};

static TAG_DATA_DEFINITION(error_report_string_data, FLAG(_tag_data_is_text_bit), 0, MAXIMUM_ERROR_REPORT_STRING_LENGTH+1, NULL, NULL);

TAG_BLOCK_NAMED(error_report_vertices_block, "error report vertex", MAXIMUM_VERTICES_PER_ERROR_REPORT, sizeof(struct error_report_vertex), NULL, NULL, NULL)
{
	{ _field_real_point3d, "position*" },
	{ _field_array_start, "node indices*", (void *)MAXIMUM_NODE_INDICES_PER_ERROR_POINT },
	{ _field_char_integer, "node index*" },
	FIELD_ARRAY_END,
	{ _field_array_start, "node weights*", (void *)MAXIMUM_NODE_INDICES_PER_ERROR_POINT },
	{ _field_real, "node weight*" },
	FIELD_ARRAY_END,
	{ _field_real_argb_color, "color*" },
	{ _field_real, "screen size*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(error_report_vectors_block, "error report vector", MAXIMUM_VECTORS_PER_ERROR_REPORT, sizeof(struct error_report_vector), NULL, NULL, NULL)
{
	{ _field_real_point3d, "position*" },
	{ _field_array_start, "node indices*", (void *)MAXIMUM_NODE_INDICES_PER_ERROR_POINT },
	{ _field_char_integer, "node index*" },
	FIELD_ARRAY_END,
	{ _field_array_start, "node weights*", (void *)MAXIMUM_NODE_INDICES_PER_ERROR_POINT },
	{ _field_real, "node weight*" },
	FIELD_ARRAY_END,
	{ _field_real_argb_color, "color*" },
	{ _field_real_vector3d, "normal*" },
	{ _field_real, "screen length*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(error_report_lines_block, "error report line", MAXIMUM_LINES_PER_ERROR_REPORT, sizeof(struct error_report_line), NULL, NULL, NULL)
{
	{ _field_array_start, "points*", (void *)k_vertices_per_line_count },
	{ _field_real_point3d, "position*" },
	{ _field_array_start, "node indices*", (void *)MAXIMUM_NODE_INDICES_PER_ERROR_POINT },
	{ _field_char_integer, "node index*" },
	FIELD_ARRAY_END,
	{ _field_array_start, "node weights*", (void *)MAXIMUM_NODE_INDICES_PER_ERROR_POINT },
	{ _field_real, "node weight*" },
	FIELD_ARRAY_END,
	FIELD_ARRAY_END,
	{ _field_real_argb_color, "color*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(error_report_triangles_block, "error report triangle", MAXIMUM_TRIANGLES_PER_ERROR_REPORT, sizeof(struct error_report_triangle), NULL, NULL, NULL)
{
	{ _field_array_start, "points*", (void *)k_vertices_per_triangle_count },
	{ _field_real_point3d, "position*" },
	{ _field_array_start, "node indices*", (void *)MAXIMUM_NODE_INDICES_PER_ERROR_POINT },
	{ _field_char_integer, "node index*" },
	FIELD_ARRAY_END,
	{ _field_array_start, "node weights*", (void *)MAXIMUM_NODE_INDICES_PER_ERROR_POINT },
	{ _field_real, "node weight*" },
	FIELD_ARRAY_END,
	FIELD_ARRAY_END,
	{ _field_real_argb_color, "color*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(error_report_quads_block, "error report quad", MAXIMUM_QUADS_PER_ERROR_REPORT, sizeof(struct error_report_quad), NULL, NULL, NULL)
{
	{ _field_array_start, "points*", (void *)k_vertices_per_quad_count },
	{ _field_real_point3d, "position*" },
	{ _field_array_start, "node indices*", (void *)MAXIMUM_NODE_INDICES_PER_ERROR_POINT },
	{ _field_char_integer, "node index*" },
	FIELD_ARRAY_END,
	{ _field_array_start, "node weights*", (void *)MAXIMUM_NODE_INDICES_PER_ERROR_POINT },
	{ _field_real, "node weight*" },
	FIELD_ARRAY_END,
	FIELD_ARRAY_END,
	{ _field_real_argb_color, "color*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(error_report_comments_block, "error report comment", MAXIMUM_COMMENTS_PER_ERROR_REPORT, sizeof(struct error_report_comment), NULL, NULL, NULL)
{
	{ _field_data, "text*", &error_report_string_data },
	{ _field_real_point3d, "position*" },
	{ _field_array_start, "node indices*", (void *)MAXIMUM_NODE_INDICES_PER_ERROR_POINT },
	{ _field_char_integer, "node index*" },
	FIELD_ARRAY_END,
	{ _field_array_start, "node weights*", (void *)MAXIMUM_NODE_INDICES_PER_ERROR_POINT },
	{ _field_real, "node weight*" },
	FIELD_ARRAY_END,
	{ _field_real_argb_color, "color*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(error_reports_block, "error report", MAXIMUM_REPORTS_PER_ERROR_REPORT_CATEGORY, sizeof(struct error_report), NULL, NULL, NULL)
{
	{ _field_enum, "type*", &error_report_type_enum },
	{ _field_word_flags, "flags*", &error_report_flags },
	{ _field_data, "text*", &error_report_string_data },
	{ _field_string, "source filename*" },
	{ _field_long_integer, "source line number*" },
	{ _field_block, "vertices*", &error_report_vertices_block },
	{ _field_block, "vectors*", &error_report_vectors_block },
	{ _field_block, "lines*", &error_report_lines_block },
	{ _field_block, "triangles*", &error_report_triangles_block },
	{ _field_block, "quads*", &error_report_quads_block },
	{ _field_block, "comments*", &error_report_comments_block },
	FIELD_PAD(380),
	{ _field_long_integer, "report key*" },
	{ _field_long_integer, "node index*" },
	{ _field_real_bounds, "bounds x*" },
	{ _field_real_bounds, "bounds y*" },
	{ _field_real_bounds, "bounds z*" },
	{ _field_real_argb_color, "color*" },
	FIELD_PAD(84),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK_NAMED(global_error_report_categories_block, "error report category", MAXIMUM_ERROR_REPORT_CATEGORIES, sizeof(struct error_report_category), NULL, NULL, NULL)
{
	{ _field_long_string, "name^*" },
	{ _field_enum, "report type*", &error_report_type_enum },
	{ _field_word_flags, "flags*", &error_report_flags },
	FIELD_PAD(2),
	FIELD_PAD(2),
	FIELD_PAD(404),
	{ _field_block, "reports*", &error_reports_block },
	FIELD_TERMINATOR
};
