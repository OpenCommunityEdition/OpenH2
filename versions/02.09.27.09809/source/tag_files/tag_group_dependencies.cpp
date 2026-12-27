/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_group_dependencies.h"
#ifdef TAG_BUILD
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "interface/terminal.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "shell/shell.h"
#include "tag_files/tag_groups.h"
#include "toolbox/stl_tracked_allocator.h"

#include <set>
#include <utility>
#endif // TAG_BUILD

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\tag_files\\tag_group_dependencies.cpp"

#ifdef TAG_BUILD
enum
{
	k_maximum_tag_links = 30000
};

/* ---------- types */

/* two tags, the first one is the key */
typedef std::pair<unsigned long, unsigned long> t_tag_link;
typedef std::set<t_tag_link, std::less<t_tag_link>, stl_tracked_allocator<t_tag_link> > t_tag_link_set;
typedef std::pair<t_tag_link_set::iterator, t_tag_link_set::iterator> t_tag_link_range;

/* ---------- classes */

/* The tags that are to be loaded again and what they depend on, so that the children are loaded before their parents. */
class c_tag_reload_graph
{
public:
	c_tag_reload_graph() :
		m_maximum_depth(0)
	{
		csmemset(m_links.get_elements(), 0, m_links.get_total_element_size());
		csmemset(m_depths.get_elements(), NONE, m_depths.get_total_element_size());
	}

	void add_dependency(long parent_tag_index, long child_tag_index);
	void reload_tags();

private:
	struct s_dependency
	{
		long tag_index;
		s_dependency *next;
	};

	s_dependency *allocate_dependency()
	{
		return m_dependencies.get(m_dependencies.push());
	}

	long compute_depth(long tag_index);
	void compute_depths();
	void reload_tag(long tag_index);

	c_static_array<s_dependency *, k_maximum_marked_tags> m_links;
	c_static_stack<s_dependency, k_maximum_tag_links> m_dependencies;
	c_static_array<long, k_maximum_marked_tags> m_depths;
	long m_maximum_depth;
};

/* ---------- prototypes */

bool tag_needs_reloading(long tag_index);
void tag_mark_for_reload(long tag_index);
bool tag_valid_for_reload_stage(long tag_index);
long tag_reload(unsigned long group_tag, char const *name);
e_tag_reload_stage tag_get_reload_stage(void);
void tag_set_reload_stage(e_tag_reload_stage reload_stage);

long tag_group_dependencies_reload_tag(long tag_index);

static t_tag_link_range tag_link_set_get_range(unsigned long tag_index, t_tag_link_set *tag_link_set);
static void tag_link_sets_remove_tag(long tag_index, t_tag_link_set *master_link_set, t_tag_link_set *slave_link_set);
static void tag_group_dependencies_add_link(long parent_tag_index, long child_tag_index);
static void tag_group_dependencies_build_reload_graph(long tag_index, c_tag_reload_graph *graph, c_tag_marker *tag_marker);

/* ---------- globals */

static long g_tracked_tag_index = NONE;
bool debug_tag_dependencies = false;
static bool g_suppress_tag_get_before_reload_check = false;
static unsigned long g_tag_link_set_size = 0;
static stl_tracked_allocator<t_tag_link> g_tag_link_set_allocator(&g_tag_link_set_size);
static t_tag_link_set g_tag_dependent_link_set(std::less<t_tag_link>(), g_tag_link_set_allocator);
static t_tag_link_set g_tag_parent_link_set(std::less<t_tag_link>(), g_tag_link_set_allocator);

/* ---------- public code */

void tag_group_dependencies_initialize(void)
{
}

void tag_group_dependencies_dispose(void)
{
}

void tag_group_dependencies_reset(void)
{
	g_tag_dependent_link_set.clear();
	g_tag_parent_link_set.clear();
	g_tracked_tag_index = NONE;
}

long tag_group_dependencies_get_tracked_tag_index(void)
{
	return g_tracked_tag_index;
}

void tag_group_dependencies_set_tracked_tag_index(long in_tag_index)
{
	if (shell_application_type())
	{
		g_tracked_tag_index = in_tag_index;
	}
}

void tag_group_dependencies_register_dependency(long parent_tag_index, long child_tag_index)
{
	if (shell_application_type())
	{
		long tracked_tag_index = tag_group_dependencies_get_tracked_tag_index();

		tag_group_dependencies_set_tracked_tag_index(parent_tag_index);
		tag_group_dependencies_register_tag_get(child_tag_index);
		tag_group_dependencies_set_tracked_tag_index(tracked_tag_index);
	}
}

void tag_group_dependencies_register_tag_get(long accessed_tag_index)
{
	tag_group_dependencies_add_link(g_tracked_tag_index, accessed_tag_index);
}

static void tag_group_dependencies_add_link(long parent_tag_index, long child_tag_index)
{
	if (parent_tag_index != NONE && parent_tag_index != child_tag_index)
	{
		if (tag_needs_reloading(child_tag_index))
		{
			tag_group_dependencies_reload_tag(child_tag_index);
		}

		match_assert(THIS_FILE, 156, g_suppress_tag_get_before_reload_check || !tag_needs_reloading(child_tag_index));

		g_tag_dependent_link_set.insert(std::make_pair(child_tag_index, parent_tag_index));
		g_tag_parent_link_set.insert(std::make_pair(parent_tag_index, child_tag_index));
	}
}

void tag_group_dependencies_register_tag_unload(long unloaded_tag_index)
{
	match_assert(THIS_FILE, 168, g_tag_parent_link_set.size()==g_tag_dependent_link_set.size());

	tag_link_sets_remove_tag(unloaded_tag_index, &g_tag_dependent_link_set, &g_tag_parent_link_set);
	tag_link_sets_remove_tag(unloaded_tag_index, &g_tag_parent_link_set, &g_tag_dependent_link_set);

	match_assert(THIS_FILE, 173, g_tag_parent_link_set.size()==g_tag_dependent_link_set.size());
}

static void tag_link_sets_remove_tag(long tag_index, t_tag_link_set *master_link_set, t_tag_link_set *slave_link_set)
{
	match_assert(THIS_FILE, 183, master_link_set);
	match_assert(THIS_FILE, 184, slave_link_set);

	t_tag_link_range master_range = tag_link_set_get_range(tag_index, master_link_set);

	for (t_tag_link_set::iterator iter = master_range.first; iter != master_range.second; ++iter)
	{
		long master_tag_index = iter->first;
		long slave_tag_index = iter->second;

		slave_link_set->erase(std::make_pair(slave_tag_index, master_tag_index));
	}

	master_link_set->erase(master_range.first, master_range.second);
}

void tag_group_dependencies_mark_tag_for_reload(long tag_index, c_tag_marker *tag_marker)
{
	match_assert(THIS_FILE, 204, tag_marker);

	if (tag_marker->mark(tag_index))
	{
		tag_mark_for_reload(tag_index);

		t_tag_link_range range;

		range = tag_link_set_get_range(tag_index, &g_tag_dependent_link_set);
		for (t_tag_link_set::iterator dependency_iterator = range.first; dependency_iterator != range.second; ++dependency_iterator)
		{
			tag_group_dependencies_mark_tag_for_reload(dependency_iterator->second, tag_marker);
		}
	}
}

void tag_group_dependencies_reload_changed_tags(e_tag_reload_stage reload_stage)
{
	e_tag_reload_stage old_reload_stage = tag_get_reload_stage();

	tag_set_reload_stage(reload_stage);

	c_tag_reload_graph graph;
	c_tag_marker reload_tag_marker;
	tag_iterator iterator;
	long tag_index;

	tag_iterator_new(&iterator, NONE);
	for (tag_index = tag_iterator_next(&iterator); tag_index != NONE; tag_index = tag_iterator_next(&iterator))
	{
		if (tag_needs_reloading(tag_index))
		{
			tag_group_dependencies_build_reload_graph(tag_index, &graph, &reload_tag_marker);
		}
	}

	graph.reload_tags();
	tag_set_reload_stage(old_reload_stage);
}

static void tag_group_dependencies_build_reload_graph(long tag_index, c_tag_reload_graph *graph, c_tag_marker *tag_marker)
{
	match_assert(THIS_FILE, 282, tag_marker);

	if (tag_marker->mark(tag_index))
	{
		t_tag_link_range range;

		range = tag_link_set_get_range(tag_index, &g_tag_dependent_link_set);
		for (t_tag_link_set::iterator dependency_iterator = range.first; dependency_iterator != range.second; ++dependency_iterator)
		{
			graph->add_dependency(dependency_iterator->second, tag_index);
			tag_group_dependencies_build_reload_graph(dependency_iterator->second, graph, tag_marker);
		}
	}
}

long tag_group_dependencies_reload_tag(long tag_index)
{
	long result = tag_index;

	if (tag_needs_reloading(tag_index))
	{
		match_warn(THIS_FILE, 309, tag_valid_for_reload_stage(tag_index));

		c_static_stack<long, k_maximum_marked_tags> old_tag_dependents;
		t_tag_link_range range;

		range = tag_link_set_get_range(tag_index, &g_tag_parent_link_set);
		for (t_tag_link_set::iterator iter = range.first; iter != range.second; ++iter)
		{
			*old_tag_dependents.get(old_tag_dependents.push()) = iter->second;
		}

		tag_group_dependencies_register_tag_unload(tag_index);
		result = tag_reload(tag_get_group_tag(tag_index), tag_get_name(tag_index));

		if (result != NONE)
		{
			tag_group *group = tag_group_get(tag_get_group_tag(tag_index));

			terminal_printf(global_real_argb_yellow, "reloaded %s.%s...", tag_get_name(tag_index), group->name);
		}
		else
		{
			/* the old tag stays, and so does what it depends on */
			tag_group_dependencies_register_tag_unload(tag_index);
			g_suppress_tag_get_before_reload_check = true;
			for (long index = 0; index < old_tag_dependents.count(); index++)
			{
				tag_group_dependencies_add_link(tag_index, *old_tag_dependents.get(index));
			}
			g_suppress_tag_get_before_reload_check = false;
		}
	}

	return result;
}

static t_tag_link_range tag_link_set_get_range(unsigned long tag_index, t_tag_link_set *tag_link_set)
{
	match_assert(THIS_FILE, 358, tag_link_set);

	t_tag_link upper = std::make_pair(tag_index, 0xFFFFFFFF);
	t_tag_link lower = std::make_pair(tag_index, 0);

	return std::make_pair(tag_link_set->lower_bound(lower), tag_link_set->upper_bound(upper));
}

void c_tag_reload_graph::add_dependency(long parent_tag_index, long child_tag_index)
{
	long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(parent_tag_index);
	s_dependency *dependency = allocate_dependency();

	dependency->tag_index = child_tag_index;
	dependency->next = m_links[absolute_index];
	m_links[absolute_index] = dependency;
}

long c_tag_reload_graph::compute_depth(long tag_index)
{
	long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index);
	long depth = m_depths[absolute_index];

	if (depth == NONE)
	{
		depth = 0;
		for (s_dependency *dependency = m_links[absolute_index]; dependency; dependency = dependency->next)
		{
			long child_depth = compute_depth(dependency->tag_index);

			depth = MAX(MAX(child_depth, 0) + 1, depth);
		}
		m_depths[absolute_index] = depth;
	}

	return depth;
}

void c_tag_reload_graph::compute_depths()
{
	tag_iterator iterator;
	long tag_index;

	tag_iterator_new(&iterator, NONE);
	for (tag_index = tag_iterator_next(&iterator); tag_index != NONE; tag_index = tag_iterator_next(&iterator))
	{
		if (tag_needs_reloading(tag_index))
		{
			long depth = compute_depth(tag_index);

			m_maximum_depth = MAX(depth, m_maximum_depth);
		}
	}
}

void c_tag_reload_graph::reload_tag(long tag_index)
{
	if (tag_needs_reloading(tag_index))
	{
		for (s_dependency *dependency = m_links[DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index)]; dependency; dependency = dependency->next)
		{
			reload_tag(dependency->tag_index);
		}

		tag_group_dependencies_reload_tag(tag_index);
	}
}

void c_tag_reload_graph::reload_tags()
{
	compute_depths();

	for (long depth = 0, maximum_depth = m_maximum_depth; depth <= maximum_depth; depth++)
	{
		tag_iterator iterator;
		long tag_index;

		tag_iterator_new(&iterator, NONE);
		for (tag_index = tag_iterator_next(&iterator); tag_index != NONE; tag_index = tag_iterator_next(&iterator))
		{
			if (m_depths[DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index)] == depth)
			{
				if (debug_tag_dependencies)
				{
					tag_group *group = tag_group_get(tag_get_group_tag(tag_index));

					error(_error_silent, "triggering reload %*s%s.%s", 4 * depth, "", tag_get_name(tag_index), group->name);
				}

				reload_tag(tag_index);
			}
		}
	}
}

c_tag_marker::c_tag_marker() :
	m_marked_tags(k_maximum_marked_tags, 0)
{
}

bool c_tag_marker::mark(long tag_index)
{
	long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index);
	bool marked = m_marked_tags.test(absolute_index);

	m_marked_tags.set(absolute_index, true);

	return !marked;
}
#else // TAG_BUILD

/* ---------- public code */

void tag_group_dependencies_initialize(void)
{
}

void tag_group_dependencies_dispose(void)
{
}

void tag_group_dependencies_reset(void)
{
}

long tag_group_dependencies_get_tracked_tag_index(void)
{
	return NONE;
}

void tag_group_dependencies_set_tracked_tag_index(long in_tag_index)
{
}

void tag_group_dependencies_register_dependency(long parent_tag_index, long child_tag_index)
{
}

void tag_group_dependencies_register_tag_get(long accessed_tag_index)
{
}

void tag_group_dependencies_register_tag_unload(long unloaded_tag_index)
{
}

void tag_group_dependencies_mark_tag_for_reload(long tag_index, c_tag_marker *tag_marker)
{
}

void tag_group_dependencies_reload_changed_tags(e_tag_reload_stage reload_stage)
{
}

long tag_group_dependencies_reload_single_tag(long tag_index)
{
	return NONE;
}
#endif // TAG_BUILD
