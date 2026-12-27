/* ---------- headers */

#include "cseries/cseries.h"
#include "errors/error_report.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	MAXIMUM_ERROR_REPORT_CATEGORIES = 64,
	MAXIMUM_REPORTS_PER_ERROR_REPORT_CATEGORY = 1024,
	MAXIMUM_VERTICES_PER_ERROR_REPORT = 1024,
	MAXIMUM_VECTORS_PER_ERROR_REPORT = 1024,
	MAXIMUM_LINES_PER_ERROR_REPORT = 1024,
	MAXIMUM_TRIANGLES_PER_ERROR_REPORT = 1024,
	MAXIMUM_QUADS_PER_ERROR_REPORT = 1024,
	MAXIMUM_COMMENTS_PER_ERROR_REPORT = 1024
};

long const k_vertices_per_line_count = 2;
long const k_vertices_per_triangle_count = 3;
long const k_vertices_per_quad_count = 4;

/* ---------- macros */

/* the program keeps the number of a string instead of its text; the texts are those of 2004 */
#define FIELD_NAME_RESOURCE(number, text) ((char const *)(number))

/* ---------- globals */

TAG_ENUM(error_report_type_enum, NUMBER_OF_ERROR_REPORT_TYPES)
{
	FIELD_NAME_RESOURCE(1368, "silent"),
	FIELD_NAME_RESOURCE(1369, "comment"),
	FIELD_NAME_RESOURCE(1370, "warning"),
	FIELD_NAME_RESOURCE(1371, "error")
};

TAG_FLAGS(error_report_flags, NUMBER_OF_ERROR_REPORT_FLAGS)
{
	FIELD_NAME_RESOURCE(1372, "rendered"),
	FIELD_NAME_RESOURCE(1373, "tangent-space"),
	FIELD_NAME_RESOURCE(1374, "non-critical"),
	FIELD_NAME_RESOURCE(1375, "lightmap light"),
	FIELD_NAME_RESOURCE(1376, "report key is valid")
};

static TAG_DATA_DEFINITION(error_report_string_data, FLAG(_tag_data_is_text_bit), 0, MAXIMUM_ERROR_REPORT_STRING_LENGTH+1, NULL, NULL);

TAG_BLOCK_NAMED(error_report_vertices_block, "error report vertex", MAXIMUM_VERTICES_PER_ERROR_REPORT, sizeof(struct error_report_vertex), NULL, NULL, NULL)
{
	{ _field_real_point3d, FIELD_NAME_RESOURCE(1397, "position*") },
	{ _field_array_start, FIELD_NAME_RESOURCE(1398, "node indices*"), (void *)MAXIMUM_NODE_INDICES_PER_ERROR_POINT },
	{ _field_char_integer, FIELD_NAME_RESOURCE(1392, "node index*") },
	FIELD_ARRAY_END,
	{ _field_array_start, FIELD_NAME_RESOURCE(1399, "node weights*"), (void *)MAXIMUM_NODE_INDICES_PER_ERROR_POINT },
	{ _field_real, FIELD_NAME_RESOURCE(1400, "node weight*") },
	FIELD_ARRAY_END,
	{ _field_real_argb_color, FIELD_NAME_RESOURCE(1396, "color*") },
	{ _field_real, FIELD_NAME_RESOURCE(1401, "screen size*") },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(error_report_vectors_block, "error report vector", MAXIMUM_VECTORS_PER_ERROR_REPORT, sizeof(struct error_report_vector), NULL, NULL, NULL)
{
	{ _field_real_point3d, FIELD_NAME_RESOURCE(1397, "position*") },
	{ _field_array_start, FIELD_NAME_RESOURCE(1398, "node indices*"), (void *)MAXIMUM_NODE_INDICES_PER_ERROR_POINT },
	{ _field_char_integer, FIELD_NAME_RESOURCE(1392, "node index*") },
	FIELD_ARRAY_END,
	{ _field_array_start, FIELD_NAME_RESOURCE(1399, "node weights*"), (void *)MAXIMUM_NODE_INDICES_PER_ERROR_POINT },
	{ _field_real, FIELD_NAME_RESOURCE(1400, "node weight*") },
	FIELD_ARRAY_END,
	{ _field_real_argb_color, FIELD_NAME_RESOURCE(1396, "color*") },
	{ _field_real_vector3d, FIELD_NAME_RESOURCE(1402, "normal*") },
	{ _field_real, FIELD_NAME_RESOURCE(1403, "screen length*") },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(error_report_lines_block, "error report line", MAXIMUM_LINES_PER_ERROR_REPORT, sizeof(struct error_report_line), NULL, NULL, NULL)
{
	{ _field_array_start, FIELD_NAME_RESOURCE(1404, "points*"), (void *)k_vertices_per_line_count },
	{ _field_real_point3d, FIELD_NAME_RESOURCE(1397, "position*") },
	{ _field_array_start, FIELD_NAME_RESOURCE(1398, "node indices*"), (void *)MAXIMUM_NODE_INDICES_PER_ERROR_POINT },
	{ _field_char_integer, FIELD_NAME_RESOURCE(1392, "node index*") },
	FIELD_ARRAY_END,
	{ _field_array_start, FIELD_NAME_RESOURCE(1399, "node weights*"), (void *)MAXIMUM_NODE_INDICES_PER_ERROR_POINT },
	{ _field_real, FIELD_NAME_RESOURCE(1400, "node weight*") },
	FIELD_ARRAY_END,
	FIELD_ARRAY_END,
	{ _field_real_argb_color, FIELD_NAME_RESOURCE(1396, "color*") },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(error_report_triangles_block, "error report triangle", MAXIMUM_TRIANGLES_PER_ERROR_REPORT, sizeof(struct error_report_triangle), NULL, NULL, NULL)
{
	{ _field_array_start, FIELD_NAME_RESOURCE(1404, "points*"), (void *)k_vertices_per_triangle_count },
	{ _field_real_point3d, FIELD_NAME_RESOURCE(1397, "position*") },
	{ _field_array_start, FIELD_NAME_RESOURCE(1398, "node indices*"), (void *)MAXIMUM_NODE_INDICES_PER_ERROR_POINT },
	{ _field_char_integer, FIELD_NAME_RESOURCE(1392, "node index*") },
	FIELD_ARRAY_END,
	{ _field_array_start, FIELD_NAME_RESOURCE(1399, "node weights*"), (void *)MAXIMUM_NODE_INDICES_PER_ERROR_POINT },
	{ _field_real, FIELD_NAME_RESOURCE(1400, "node weight*") },
	FIELD_ARRAY_END,
	FIELD_ARRAY_END,
	{ _field_real_argb_color, FIELD_NAME_RESOURCE(1396, "color*") },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(error_report_quads_block, "error report quad", MAXIMUM_QUADS_PER_ERROR_REPORT, sizeof(struct error_report_quad), NULL, NULL, NULL)
{
	{ _field_array_start, FIELD_NAME_RESOURCE(1404, "points*"), (void *)k_vertices_per_quad_count },
	{ _field_real_point3d, FIELD_NAME_RESOURCE(1397, "position*") },
	{ _field_array_start, FIELD_NAME_RESOURCE(1398, "node indices*"), (void *)MAXIMUM_NODE_INDICES_PER_ERROR_POINT },
	{ _field_char_integer, FIELD_NAME_RESOURCE(1392, "node index*") },
	FIELD_ARRAY_END,
	{ _field_array_start, FIELD_NAME_RESOURCE(1399, "node weights*"), (void *)MAXIMUM_NODE_INDICES_PER_ERROR_POINT },
	{ _field_real, FIELD_NAME_RESOURCE(1400, "node weight*") },
	FIELD_ARRAY_END,
	FIELD_ARRAY_END,
	{ _field_real_argb_color, FIELD_NAME_RESOURCE(1396, "color*") },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(error_report_comments_block, "error report comment", MAXIMUM_COMMENTS_PER_ERROR_REPORT, sizeof(struct error_report_comment), NULL, NULL, NULL)
{
	{ _field_data, FIELD_NAME_RESOURCE(1382, "text*"), &error_report_string_data },
	{ _field_real_point3d, FIELD_NAME_RESOURCE(1397, "position*") },
	{ _field_array_start, FIELD_NAME_RESOURCE(1398, "node indices*"), (void *)MAXIMUM_NODE_INDICES_PER_ERROR_POINT },
	{ _field_char_integer, FIELD_NAME_RESOURCE(1392, "node index*") },
	FIELD_ARRAY_END,
	{ _field_array_start, FIELD_NAME_RESOURCE(1399, "node weights*"), (void *)MAXIMUM_NODE_INDICES_PER_ERROR_POINT },
	{ _field_real, FIELD_NAME_RESOURCE(1400, "node weight*") },
	FIELD_ARRAY_END,
	{ _field_real_argb_color, FIELD_NAME_RESOURCE(1396, "color*") },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(error_reports_block, "error report", MAXIMUM_REPORTS_PER_ERROR_REPORT_CATEGORY, sizeof(struct error_report), NULL, NULL, NULL)
{
	{ _field_enum, FIELD_NAME_RESOURCE(1381, "type*"), &error_report_type_enum },
	{ _field_word_flags, FIELD_NAME_RESOURCE(1379, "flags*"), &error_report_flags },
	{ _field_data, FIELD_NAME_RESOURCE(1382, "text*"), &error_report_string_data },
	{ _field_string, FIELD_NAME_RESOURCE(1383, "source filename*") },
	{ _field_long_integer, FIELD_NAME_RESOURCE(1384, "source line number*") },
	{ _field_block, FIELD_NAME_RESOURCE(1385, "vertices*"), &error_report_vertices_block },
	{ _field_block, FIELD_NAME_RESOURCE(1386, "vectors*"), &error_report_vectors_block },
	{ _field_block, FIELD_NAME_RESOURCE(1387, "lines*"), &error_report_lines_block },
	{ _field_block, FIELD_NAME_RESOURCE(1388, "triangles*"), &error_report_triangles_block },
	{ _field_block, FIELD_NAME_RESOURCE(1389, "quads*"), &error_report_quads_block },
	{ _field_block, FIELD_NAME_RESOURCE(1390, "comments*"), &error_report_comments_block },
	FIELD_PAD(380),
	{ _field_long_integer, FIELD_NAME_RESOURCE(1391, "report key*") },
	{ _field_long_integer, FIELD_NAME_RESOURCE(1392, "node index*") },
	{ _field_real_bounds, FIELD_NAME_RESOURCE(1393, "bounds x*") },
	{ _field_real_bounds, FIELD_NAME_RESOURCE(1394, "bounds y*") },
	{ _field_real_bounds, FIELD_NAME_RESOURCE(1395, "bounds z*") },
	{ _field_real_argb_color, FIELD_NAME_RESOURCE(1396, "color*") },
	FIELD_PAD(84),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK_NAMED(global_error_report_categories_block, "error report category", MAXIMUM_ERROR_REPORT_CATEGORIES, sizeof(struct error_report_category), NULL, NULL, NULL)
{
	{ _field_long_string, FIELD_NAME_RESOURCE(1377, "name^*") },
	{ _field_enum, FIELD_NAME_RESOURCE(1378, "report type*"), &error_report_type_enum },
	{ _field_word_flags, FIELD_NAME_RESOURCE(1379, "flags*"), &error_report_flags },
	FIELD_PAD(2),
	FIELD_PAD(2),
	FIELD_PAD(404),
	{ _field_block, FIELD_NAME_RESOURCE(1380, "reports*"), &error_reports_block },
	FIELD_TERMINATOR
};
