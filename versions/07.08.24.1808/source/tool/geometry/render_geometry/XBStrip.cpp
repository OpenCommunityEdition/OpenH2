/*
XBSTRIP.CPP

triangle strip generation for the vertex cache of the Xbox.

The names of the local arrays and variables with an address are from the program; the types and the functions in here have none there, those names are ours.
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "tool/geometry/render_geometry/XBStrip.h"

#include <algorithm>
#include <limits.h>
#include <new>

/* ---------- constants */

enum
{
	k_maximum_strip_length = 1024,
	k_vertex_cache_size = 16,

	k_all_edges_have_neighbors = 7
};

/* ---------- types */

struct strip_triangle
{
	WORD vertices[3];
};

/* for each edge the triangle on the other side, and which of its edges that is */
struct strip_adjacency
{
	int neighbors[3];
	int edges[3];
};

struct vertex_sort_entry
{
	int first_reference;
	int original_index;

	int operator<(vertex_sort_entry const &entry) const { return first_reference < entry.first_reference; }
};

struct triangle_strip
{
	triangle_strip(DWORD vertex_count);
	~triangle_strip() { delete [] vertices; }

	WORD *vertices;
	DWORD count;
	int orientation;
};

class c_strip_list
{
public:
	c_strip_list(DWORD maximum_count);
	~c_strip_list() { delete [] strips; }

	triangle_strip **first() const { return count ? strips : NULL; }
	void add(triangle_strip *strip);
	void remove(triangle_strip **entry);
	void remove_first() { remove(strips); }

	triangle_strip **strips;
	DWORD count;
};

/* a first in, first out cache; the strip that used a vertex last does not count it as a hit twice */
class c_vertex_cache
{
public:
	c_vertex_cache() { reset(); }
	~c_vertex_cache() { }

	void reset();
	int add(int strip_index, int vertex_index);
	int get_hit_count() const { return hit_count; }

	int hit_count;
	WORD vertices[k_vertex_cache_size];
	int strips[k_vertex_cache_size];
	int next_index;
};

class c_stripper
{
public:
	c_stripper(int triangle_count, WORD *triangle_indices);
	~c_stripper();

	void create_strips(c_strip_list *strips, int maximum_length, int look_ahead);
	DWORD create_many_strips(c_strip_list *strips, WORD **strip_indices);
	DWORD create_long_strip(c_strip_list *strips, WORD **strip_indices, stripify_allocate_proc allocate);

private:
	int create_strip(int triangle_index, int edge_index, int maximum_length, int *swap_count, int look_ahead, int orientation, int *strip_triangles, int *strip_vertices);
	int get_unused_neighbor_count(int triangle_index) const;
	void find_neighbor(int triangle_index, int edge_index);

	int m_triangle_count;
	strip_triangle *m_triangles;
	strip_adjacency *m_adjacencies;
	int *m_used;
};

/* ---------- code */

/* Follows the triangles from one edge on. Triangles are only marked as used while it runs; the caller marks those of the strip that it takes. */
int c_stripper::create_strip(int triangle_index, int edge_index, int maximum_length, int *swap_count, int look_ahead, int orientation, int *strip_triangles, int *strip_vertices)
{
	*swap_count = 0;

	if (m_used[triangle_index])
	{
		return 0;
	}

	m_used[triangle_index] = 1;

	int swaps = 0;

	strip_triangles[0] = triangle_index;
	strip_triangles[1] = triangle_index;
	strip_triangles[2] = triangle_index;

	if (orientation)
	{
		strip_vertices[0] = edge_index % 3;
		strip_vertices[1] = (edge_index + 1) % 3;
		strip_vertices[2] = (edge_index + 2) % 3;
	}
	else
	{
		strip_vertices[0] = (edge_index + 1) % 3;
		strip_vertices[1] = edge_index % 3;
		strip_vertices[2] = (edge_index + 2) % 3;
	}

	orientation = !orientation;

	int next_edge_index = (orientation ? edge_index + 2 : edge_index + 1) % 3;
	int next_triangle = m_adjacencies[triangle_index].neighbors[next_edge_index];
	int next_edge = m_adjacencies[triangle_index].edges[next_edge_index];
	int length;

	for (length = 3; length < maximum_length; length++)
	{
		if (next_triangle == -1 || m_used[next_triangle])
		{
			break;
		}

		triangle_index = next_triangle;
		edge_index = next_edge;
		orientation = !orientation;

		int next_edge_index = (orientation ? edge_index + 2 : edge_index + 1) % 3;

		next_triangle = m_adjacencies[triangle_index].neighbors[next_edge_index];
		next_edge = m_adjacencies[triangle_index].edges[next_edge_index];

		int swap = 0;

		if (next_triangle == -1 || m_used[next_triangle])
		{
			swap = 1;
		}
		else if (look_ahead)
		{
			int other_edge_index = (orientation ? edge_index + 1 : edge_index + 2) % 3;
			int other_triangle = m_adjacencies[triangle_index].neighbors[other_edge_index];
			int other_edge = m_adjacencies[triangle_index].edges[other_edge_index];

			if (other_triangle != -1 && !m_used[other_triangle])
			{
				if (get_unused_neighbor_count(other_triangle) < get_unused_neighbor_count(next_triangle))
				{
					swap = 1;
				}
				else if (get_unused_neighbor_count(other_triangle) == get_unused_neighbor_count(next_triangle))
				{
					other_edge_index = (orientation ? other_edge + 2 : other_edge + 1) % 3;
					other_triangle = m_adjacencies[other_triangle].neighbors[other_edge_index];

					int second_edge_index = (orientation ? next_edge + 1 : next_edge + 2) % 3;
					int second_triangle = m_adjacencies[next_triangle].neighbors[second_edge_index];

					if (second_triangle == -1 || m_used[second_triangle])
					{
						swap = 1;
					}
					else if (other_triangle != -1 && !m_used[other_triangle])
					{
						if (get_unused_neighbor_count(other_triangle) < get_unused_neighbor_count(second_triangle))
						{
							swap = 1;
						}
					}
				}
			}
		}

		if (swap)
		{
			int other_edge_index = (orientation ? edge_index + 1 : edge_index + 2) % 3;

			next_triangle = m_adjacencies[triangle_index].neighbors[other_edge_index];
			next_edge = m_adjacencies[triangle_index].edges[other_edge_index];

			if (next_triangle != -1 && !m_used[next_triangle])
			{
				strip_triangles[length] = strip_triangles[length - 2];
				strip_vertices[length] = strip_vertices[length - 2];
				length++;
				swaps++;
				orientation = !orientation;
			}
		}

		strip_triangles[length] = triangle_index;
		strip_vertices[length] = (edge_index + 2) % 3;
		m_used[triangle_index] = 1;
	}

	for (int index = 2; index < length; index++)
	{
		m_used[strip_triangles[index]] = 0;
	}

	*swap_count = swaps;

	return length;
}

int c_stripper::get_unused_neighbor_count(int triangle_index) const
{
	int count = 0;

	for (int edge_index = 0; edge_index < 3; edge_index++)
	{
		int neighbor = m_adjacencies[triangle_index].neighbors[edge_index];

		count += neighbor != -1 && !m_used[neighbor];
	}

	return count;
}

/* Puts the strip with the most hits in the cache to the front, turned around if that is better. */
static triangle_strip **find_best_cached_strip(c_strip_list *strips, c_vertex_cache const *cache)
{
	if (!strips->count)
	{
		return NULL;
	}

	triangle_strip **best_strip = strips->first();
	int best_length = (*best_strip)->count;
	int orientation = (*best_strip)->orientation;
	int best_is_flipped = 0;
	int best_hit_count = -1;

	for (DWORD strip_index = 0; strip_index < strips->count; strip_index++)
	{
		triangle_strip *strip = strips->strips[strip_index];
		int length = strip->count;
		int flipped = 0;

		if (strip->orientation == orientation && (best_length & 1) == (length & 1))
		{
			c_vertex_cache NewVertexCache = *cache;

			for (DWORD vertex_index = 0; vertex_index < length; vertex_index++)
			{
				NewVertexCache.add(2, strip->vertices[vertex_index]);
			}

			if (!(length & 1))
			{
				c_vertex_cache FlippedVertexCache = *cache;

				for (int vertex_index = strip->count - 1; vertex_index >= 0; vertex_index--)
				{
					FlippedVertexCache.add(2, strip->vertices[vertex_index]);
				}

				if (FlippedVertexCache.get_hit_count() > NewVertexCache.get_hit_count())
				{
					NewVertexCache = FlippedVertexCache;
					flipped = 1;
				}
			}

			int new_hit_count = NewVertexCache.get_hit_count() - cache->get_hit_count();

			if (new_hit_count > best_hit_count)
			{
				best_hit_count = new_hit_count;
				best_strip = &strips->strips[strip_index];
				best_length = length;
				best_is_flipped = flipped;
			}
		}
	}

	if (best_is_flipped)
	{
		triangle_strip *strip = *best_strip;
		int first_index = 0;
		int last_index = strip->count - 1;

		while (first_index < last_index)
		{
			WORD vertex = strip->vertices[first_index];

			strip->vertices[first_index] = strip->vertices[last_index];
			strip->vertices[last_index] = vertex;
			first_index++;
			last_index--;
		}
	}

	if (best_strip != strips->first())
	{
		triangle_strip *strip = *best_strip;

		*best_strip = *strips->first();
		*strips->first() = strip;
	}

	return strips->first();
}

/* Writes each strip with its length in front of it, and a zero behind the last. */
DWORD c_stripper::create_many_strips(c_strip_list *strips, WORD **strip_indices)
{
	DWORD maximum_index_count = strips->count + 1;

	for (DWORD strip_index = 0; strip_index < strips->count; strip_index++)
	{
		maximum_index_count += strips->strips[strip_index]->count + 1;
	}

	WORD *indices = new WORD[maximum_index_count];
	int index_count = 0;
	c_vertex_cache VertexCache;
	triangle_strip **entry = strips->first();

	while (strips->count > 0)
	{
		triangle_strip *strip = *entry;

		if (!strip->orientation)
		{
			indices[index_count++] = (WORD)strip->count + 1;
			indices[index_count++] = strip->vertices[0];
		}
		else
		{
			indices[index_count++] = (WORD)strip->count;
		}

		for (DWORD vertex_index = 0; vertex_index < strip->count; vertex_index++)
		{
			indices[index_count++] = strip->vertices[vertex_index];
			VertexCache.add(1, strip->vertices[vertex_index]);
		}

		strips->remove_first();
		entry = find_best_cached_strip(strips, &VertexCache);
	}

	indices[index_count++] = 0;
	*strip_indices = indices;

	return index_count;
}

void c_strip_list::remove(triangle_strip **entry)
{
	for (DWORD strip_index = 0; strip_index < count; strip_index++)
	{
		if (&strips[strip_index] == entry)
		{
			delete strips[strip_index];
			count--;

			while (strip_index < count)
			{
				strips[strip_index] = strips[strip_index + 1];
				strip_index++;
			}

			break;
		}
	}
}

void c_vertex_cache::reset()
{
	next_index = 0;
	hit_count = 0;
	csmemset(vertices, 0xFF, sizeof(vertices));
}

/* Joins all strips to one, with triangles without an area between them. */
DWORD c_stripper::create_long_strip(c_strip_list *strips, WORD **strip_indices, stripify_allocate_proc allocate)
{
	DWORD maximum_index_count = strips->count * 3 + 2;

	for (DWORD strip_index = 0; strip_index < strips->count; strip_index++)
	{
		maximum_index_count += strips->strips[strip_index]->count;
	}

	WORD *indices = (WORD *)allocate(maximum_index_count * sizeof(WORD));
	int index_count = 0;
	c_vertex_cache VertexCache;
	triangle_strip **entry = strips->first();
	triangle_strip *first_strip = *entry;

	for (DWORD vertex_index = 0; vertex_index < first_strip->count; vertex_index++)
	{
		indices[index_count++] = first_strip->vertices[vertex_index];
		VertexCache.add(1, first_strip->vertices[vertex_index]);
	}

	strips->remove(entry);

	while (strips->count)
	{
		entry = find_best_cached_strip(strips, &VertexCache);

		triangle_strip *strip = *entry;
		WORD last_vertex = indices[index_count - 1];
		WORD first_vertex = strip->vertices[0];

		if (first_vertex != last_vertex)
		{
			indices[index_count++] = last_vertex;
			indices[index_count++] = first_vertex;
		}

		if (strip->orientation != !(index_count & 1))
		{
			indices[index_count++] = first_vertex;
		}

		for (DWORD vertex_index = 0; vertex_index < strip->count; vertex_index++)
		{
			indices[index_count++] = strip->vertices[vertex_index];
			VertexCache.add(1, strip->vertices[vertex_index]);
		}

		strips->remove(entry);
	}

	*strip_indices = indices;

	return index_count;
}

void c_stripper::create_strips(c_strip_list *strips, int maximum_length, int look_ahead)
{
	int const maximum_strip_length = k_maximum_strip_length;
	int pStripVerts[maximum_strip_length + 1];
	int pStripTris[maximum_strip_length + 1];

	csmemset(m_used, 0, m_triangle_count * sizeof(int));

	int orientation = 1;

	while (true)
	{
		int best_triangle_index;
		int best_edge_index;
		real best_swap_ratio = 2.0f;
		int best_neighbor_count = INT_MAX;
		int index;

		for (index = 0; index < m_triangle_count; index++)
		{
			if (m_used[index])
			{
				continue;
			}

			int neighbor_count = get_unused_neighbor_count(index);

			if (!neighbor_count)
			{
				neighbor_count = 4;
			}

			if (neighbor_count > best_neighbor_count)
			{
				continue;
			}

			for (int edge_index = 0; edge_index < 3; edge_index++)
			{
				int swaps;
				int length = create_strip(index, edge_index, maximum_length, &swaps, look_ahead, orientation, pStripTris, pStripVerts);
				int length_without_swaps = length - swaps;
				real swap_ratio = length == 3 ? 1.0f : (real)swaps / length;

				if (neighbor_count < best_neighbor_count || (neighbor_count == best_neighbor_count && swap_ratio < best_swap_ratio))
				{
					best_neighbor_count = neighbor_count;
					best_triangle_index = index;
					best_edge_index = edge_index;
					best_swap_ratio = swap_ratio;
				}
			}
		}

		if (best_neighbor_count == INT_MAX)
		{
			break;
		}

		int swaps;
		int length = create_strip(best_triangle_index, best_edge_index, maximum_length, &swaps, look_ahead, orientation, pStripTris, pStripVerts);

		for (index = 0; index < length; index++)
		{
			m_used[pStripTris[index]] = 1;
		}

		triangle_strip *strip = new triangle_strip(length);

		for (index = 0; index < length; index++)
		{
			strip->vertices[index] = m_triangles[pStripTris[index]].vertices[pStripVerts[index]];
		}

		strip->orientation = orientation;
		strips->add(strip);

		if (length & 1)
		{
			orientation = !orientation;
		}
	}
}

inline triangle_strip::triangle_strip(DWORD vertex_count)
{
	count = vertex_count;
	vertices = new WORD[vertex_count];
}

inline void c_strip_list::add(triangle_strip *strip)
{
	strips[count++] = strip;
}

static DWORD get_strip_size(c_strip_list const *strips)
{
	DWORD size = (strips->count - 1) * 2;

	for (DWORD strip_index = 0; strip_index < strips->count; strip_index++)
	{
		size += strips->strips[strip_index]->count;
	}

	return size;
}

void c_stripper::find_neighbor(int triangle_index, int edge_index)
{
	strip_triangle *triangle = &m_triangles[triangle_index + 1];
	int vertex0 = m_triangles[triangle_index].vertices[(edge_index + 1) % 3];
	int vertex1 = m_triangles[triangle_index].vertices[edge_index];

	for (int other_triangle_index = triangle_index + 1; other_triangle_index < m_triangle_count; other_triangle_index++, triangle++)
	{
		if (m_used[other_triangle_index] != k_all_edges_have_neighbors)
		{
			for (int other_edge_index = 0; other_edge_index < 3; other_edge_index++)
			{
				if (triangle->vertices[other_edge_index] == vertex0 && triangle->vertices[(other_edge_index + 1) % 3] == vertex1)
				{
					m_adjacencies[triangle_index].neighbors[edge_index] = other_triangle_index;
					m_adjacencies[triangle_index].edges[edge_index] = other_edge_index;
					m_used[triangle_index] |= 1 << edge_index;
					m_adjacencies[other_triangle_index].neighbors[other_edge_index] = triangle_index;
					m_adjacencies[other_triangle_index].edges[other_edge_index] = edge_index;
					m_used[other_triangle_index] |= 1 << other_edge_index;

					return;
				}
			}
		}
	}
}

c_stripper::c_stripper(int triangle_count, WORD *triangle_indices)
{
	m_triangle_count = triangle_count;
	m_triangles = (strip_triangle *)triangle_indices;
	m_used = new int[triangle_count];
	m_adjacencies = new strip_adjacency[triangle_count];

	int triangle_index;

	for (triangle_index = 0; triangle_index < triangle_count; triangle_index++)
	{
		m_adjacencies[triangle_index].neighbors[0] = -1;
		m_adjacencies[triangle_index].neighbors[1] = -1;
		m_adjacencies[triangle_index].neighbors[2] = -1;
	}

	csmemset(m_used, 0, m_triangle_count * sizeof(int));

	for (triangle_index = 0; triangle_index < triangle_count; triangle_index++)
	{
		for (int edge_index = 0; edge_index < 3; edge_index++)
		{
			if (!(m_used[triangle_index] & (1 << edge_index)))
			{
				find_neighbor(triangle_index, edge_index);
			}
		}
	}

	csmemset(m_used, 0, m_triangle_count * sizeof(int));
}

c_stripper::~c_stripper()
{
	delete [] m_used;
	m_used = NULL;
	delete [] m_adjacencies;
	m_adjacencies = NULL;
}

int c_vertex_cache::add(int strip_index, int vertex_index)
{
	for (int cache_index = 0; cache_index < k_vertex_cache_size; cache_index++)
	{
		if (vertex_index == vertices[cache_index])
		{
			if (strip_index != strips[cache_index])
			{
				hit_count++;
				strips[cache_index] = strip_index;

				return 1;
			}

			return 0;
		}
	}

	vertices[next_index] = (WORD)vertex_index;
	strips[next_index] = strip_index;
	next_index = (next_index + 1) % k_vertex_cache_size;

	return 1;
}

DWORD Stripify(DWORD triangle_count, WORD *triangle_indices, DWORD *strip_index_count, WORD **strip_indices, stripify_allocate_proc allocate)
{
	if (!triangle_count || !triangle_indices)
	{
		return 0;
	}

	c_stripper stripper(triangle_count, triangle_indices);
	c_strip_list *best_strips = NULL;
	DWORD best_size = 0;
	struct
	{
		int maximum_length;
		int look_ahead;
	} argmap[2] =
	{
		{ k_maximum_strip_length, 1 },
		{ k_maximum_strip_length, 0 }
	};
	int const argument_count = NUMBEROF(argmap);

	for (int argument_index = 0; argument_index < argument_count; argument_index++)
	{
		c_strip_list *strips = new c_strip_list(triangle_count);

		stripper.create_strips(strips, argmap[argument_index].maximum_length, argmap[argument_index].look_ahead);

		DWORD size = get_strip_size(strips);

		if (!best_size || size < best_size)
		{
			if (best_strips)
			{
				delete best_strips;
			}

			best_strips = strips;
			best_size = size;
		}
		else
		{
			delete strips;
		}
	}

	DWORD index_count = stripper.create_long_strip(best_strips, strip_indices, allocate);

	delete best_strips;

	if (strip_index_count)
	{
		*strip_index_count = index_count;
	}

	return index_count;
}

inline c_strip_list::c_strip_list(DWORD maximum_count)
{
	strips = new triangle_strip *[maximum_count];
	count = 0;
}

/* nobody calls this; it is what qsort takes */
int compare_vertex_sort_entries(void const *a, void const *b)
{
	vertex_sort_entry const *entry_a = (vertex_sort_entry const *)a;
	vertex_sort_entry const *entry_b = (vertex_sort_entry const *)b;

	return entry_a->first_reference < entry_b->first_reference ? 1 : -1;
}

/* Renumbers the vertices in the order in which the strip uses them. Nobody calls it. */
void compute_vertex_permutation(DWORD index_count, WORD *indices, DWORD vertex_count, WORD **vertex_permutation, stripify_allocate_proc allocate)
{
	vertex_sort_entry *entries = new vertex_sort_entry[vertex_count];
	DWORD index;

	for (index = 0; index < vertex_count; index++)
	{
		entries[index].original_index = index;
		entries[index].first_reference = -1;
	}

	for (index = 0; index < index_count; index++)
	{
		int vertex_index = indices[index];

		if (entries[vertex_index].first_reference == -1)
		{
			entries[vertex_index].first_reference = index;
		}
	}

	std::sort(entries, entries + vertex_count);

	*vertex_permutation = (WORD *)allocate(vertex_count * sizeof(DWORD));
	for (index = 0; index < vertex_count; index++)
	{
		(*vertex_permutation)[index] = (WORD)entries[index].original_index;
	}

	WORD *new_indices = new WORD[vertex_count];

	for (index = 0; index < vertex_count; index++)
	{
		new_indices[entries[index].original_index] = (WORD)index;
	}

	for (index = 0; index < index_count; index++)
	{
		indices[index] = new_indices[indices[index]];
	}

	delete [] entries;
	delete [] new_indices;
}
