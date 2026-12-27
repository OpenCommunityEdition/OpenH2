/*
XBSTRIP.CPP

triangle strip generation for the vertex cache of the Xbox.
*/

/* ---------- headers */

#include <new>
#include "cseries/cseries.h"
#include "tool/geometry/render_geometry/XBStrip.h"

/* ---------- constants */

enum
{
	VERTEX_CACHE_SIZE = 16,
	MAXIMUM_STRIP_LENGTH = 1024,
	NO_NEIGHBOR = -1
};

/* ---------- macros */

// the edge through which a strip leaves the triangle that it entered through 'edge',
// and the one through which it leaves when two vertices are swapped
#define NEXT_EDGE(edge, clockwise) (((clockwise) ? (edge) + 2 : (edge) + 1) % 3)
#define SWAP_EDGE(edge, clockwise) (((clockwise) ? (edge) + 1 : (edge) + 2) % 3)

/* ---------- types */

struct CStrip
{
	CStrip(int index_count)
	{
		m_index_count = index_count;
		m_indices = new WORD[index_count];
	}

	~CStrip()
	{
		delete[] m_indices;
	}

	WORD *m_indices;
	DWORD m_index_count;
	int m_clockwise;
};

struct CStripList
{
	CStripList(DWORD maximum_strip_count)
	{
		m_strips = new CStrip *[maximum_strip_count];
		m_strip_count = 0;
	}

	~CStripList()
	{
		delete[] m_strips;
	}

	CStrip **GetHead()
	{
		return m_strip_count ? m_strips : NULL;
	}

	void AddStrip(CStrip *strip)
	{
		m_strips[m_strip_count++] = strip;
	}

	void RemoveStripFromList(CStrip **strip);

	CStrip **m_strips;
	DWORD m_strip_count;
};

class CVertCache
{
public:
	CVertCache()
	{
		Reset();
	}

	void Reset()
	{
		m_next_entry = 0;
		m_hit_count = 0;
		csmemset(m_vertices, 0xff, sizeof(m_vertices));
	}

	BOOL Add(int strip_id, int vertex);

	int m_hit_count;
	WORD m_vertices[VERTEX_CACHE_SIZE];
	int m_strip_ids[VERTEX_CACHE_SIZE];
	int m_next_entry;
};

class CStripper
{
public:
	CStripper(int triangle_count, WORD (*triangles)[3]);
	~CStripper();

	void InitTriangleInfo(int triangle_index, int edge_index);
	int GetNeighborCount(int triangle_index);
	int CreateStrip(int triangle_index, int edge_index, int maximum_length, int *swap_count, BOOL look_ahead, BOOL clockwise, int *strip_triangles, int *strip_vertices);
	void BuildStrips(CStripList *strips, int maximum_length, BOOL look_ahead);
	int CreateLongStrip(CStripList *strips, WORD **strip_indices, stripify_allocate_proc allocate);

private:
	int GetNeighbor(int triangle_index, int edge_index) const
	{
		return m_neighbors[triangle_index * 6 + edge_index];
	}

	int GetNeighborEdge(int triangle_index, int edge_index) const
	{
		return m_neighbors[triangle_index * 6 + edge_index + 3];
	}

	BOOL IsAvailable(int triangle_index) const
	{
		return triangle_index != NO_NEIGHBOR && !m_used[triangle_index];
	}

	int m_triangle_count;
	WORD (*m_triangles)[3];
	int *m_neighbors; // three neighbors, then the edge of each of them that is shared
	int *m_used;
};

/* ---------- prototypes */

CStrip **FindBestCachedStrip(CStripList *strips, const CVertCache &cache);

/* ---------- code */

int CStripper::GetNeighborCount(int triangle_index)
{
	int neighbor_count = 0;

	for (int edge_index = 0; edge_index < 3; edge_index++)
	{
		neighbor_count += IsAvailable(GetNeighbor(triangle_index, edge_index));
	}

	return neighbor_count;
}

int CStripper::CreateStrip(int triangle_index, int edge_index, int maximum_length, int *swap_count, BOOL look_ahead, BOOL clockwise, int *strip_triangles, int *strip_vertices)
{
	*swap_count = 0;

	if (m_used[triangle_index])
	{
		return 0;
	}

	int swaps = 0;

	m_used[triangle_index] = TRUE;

	strip_triangles[0] = triangle_index;
	strip_triangles[1] = triangle_index;
	strip_triangles[2] = triangle_index;

	if (clockwise)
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

	clockwise = !clockwise;

	int edge = NEXT_EDGE(edge_index, clockwise);
	int next_triangle = m_neighbors[triangle_index * 6 + edge];
	int next_edge = m_neighbors[triangle_index * 6 + edge + 3];
	int length = 3;

	while (length < maximum_length)
	{
		if (next_triangle == NO_NEIGHBOR || m_used[next_triangle])
		{
			break;
		}

		triangle_index = next_triangle;
		edge_index = next_edge;
		clockwise = !clockwise;

		edge = NEXT_EDGE(edge_index, clockwise);
		next_triangle = m_neighbors[triangle_index * 6 + edge];
		next_edge = m_neighbors[triangle_index * 6 + edge + 3];

		BOOL swap = next_triangle == NO_NEIGHBOR || m_used[next_triangle];

		if (!swap && look_ahead)
		{
			// would the triangle on the other side be a better choice?
			int swap_edge = SWAP_EDGE(edge_index, clockwise);
			int swap_triangle = m_neighbors[triangle_index * 6 + swap_edge];
			int swap_triangle_edge = m_neighbors[triangle_index * 6 + swap_edge + 3];

			if (swap_triangle != NO_NEIGHBOR && !m_used[swap_triangle])
			{
				if (GetNeighborCount(swap_triangle) < GetNeighborCount(next_triangle))
				{
					swap = TRUE;
				}
				else if (GetNeighborCount(swap_triangle) == GetNeighborCount(next_triangle))
				{
					int after_swap_triangle = m_neighbors[swap_triangle * 6 + NEXT_EDGE(swap_triangle_edge, clockwise)];
					int after_next_triangle = m_neighbors[next_triangle * 6 + SWAP_EDGE(next_edge, clockwise)];

					if (after_next_triangle == NO_NEIGHBOR || m_used[after_next_triangle])
					{
						swap = TRUE;
					}
					else if (after_swap_triangle != NO_NEIGHBOR && !m_used[after_swap_triangle] &&
						GetNeighborCount(after_swap_triangle) < GetNeighborCount(after_next_triangle))
					{
						swap = TRUE;
					}
				}
			}
		}

		if (swap)
		{
			edge = SWAP_EDGE(edge_index, clockwise);
			next_triangle = m_neighbors[triangle_index * 6 + edge];
			next_edge = m_neighbors[triangle_index * 6 + edge + 3];

			if (next_triangle != NO_NEIGHBOR && !m_used[next_triangle])
			{
				strip_triangles[length] = strip_triangles[length - 2];
				strip_vertices[length] = strip_vertices[length - 2];
				length++;
				swaps++;
				clockwise = !clockwise;
			}
		}

		strip_triangles[length] = triangle_index;
		strip_vertices[length] = (edge_index + 2) % 3;
		m_used[triangle_index] = TRUE;
		length++;
	}

	// this was only a trial: BuildStrips() marks the triangles of the best strip
	for (int index = 2; index < length; index++)
	{
		m_used[strip_triangles[index]] = FALSE;
	}

	*swap_count = swaps;

	return length;
}

void CStripper::BuildStrips(CStripList *strips, int maximum_length, BOOL look_ahead)
{
	int strip_triangles[MAXIMUM_STRIP_LENGTH + 1];
	int strip_vertices[MAXIMUM_STRIP_LENGTH + 1];

	csmemset(m_used, 0, m_triangle_count * sizeof(m_used[0]));

	BOOL clockwise = TRUE;

	while (TRUE)
	{
		int best_edge;
		int best_triangle;
		float best_swap_ratio = 2.f;
		int best_neighbor_count = INT_MAX;

		for (int triangle_index = 0; triangle_index < m_triangle_count; triangle_index++)
		{
			if (!m_used[triangle_index])
			{
				int neighbor_count = GetNeighborCount(triangle_index);

				// isolated triangles come last
				if (!neighbor_count)
				{
					neighbor_count = 4;
				}

				if (neighbor_count <= best_neighbor_count)
				{
					for (int edge_index = 0; edge_index < 3; edge_index++)
					{
						int swap_count;
						int length = CreateStrip(triangle_index, edge_index, maximum_length, &swap_count, look_ahead, clockwise, strip_triangles, strip_vertices);
						float swap_ratio = (length == 3) ? 1.f : (float)swap_count / (float)length;

						if (neighbor_count < best_neighbor_count || (neighbor_count == best_neighbor_count && swap_ratio < best_swap_ratio))
						{
							best_swap_ratio = swap_ratio;
							best_neighbor_count = neighbor_count;
							best_triangle = triangle_index;
							best_edge = edge_index;
						}
					}
				}
			}
		}

		if (best_neighbor_count == INT_MAX)
		{
			break;
		}

		int swap_count;
		int length = CreateStrip(best_triangle, best_edge, maximum_length, &swap_count, look_ahead, clockwise, strip_triangles, strip_vertices);
		int index;

		for (index = 0; index < length; index++)
		{
			m_used[strip_triangles[index]] = TRUE;
		}

		CStrip *strip = new CStrip(length);

		for (index = 0; index < length; index++)
		{
			strip->m_indices[index] = m_triangles[strip_triangles[index]][strip_vertices[index]];
		}
		strip->m_clockwise = clockwise;
		strips->AddStrip(strip);

		// a strip of odd length turns the winding of the next one
		if (length & 1)
		{
			clockwise = !clockwise;
		}
	}
}

void CStripper::InitTriangleInfo(int triangle_index, int edge_index)
{
	WORD *vertices = &m_triangles[triangle_index + 1][0];
	int vertex1 = m_triangles[triangle_index][(edge_index + 1) % 3];
	int vertex0 = m_triangles[triangle_index][edge_index];

	for (int other_triangle_index = triangle_index + 1; other_triangle_index < m_triangle_count; other_triangle_index++, vertices += 3)
	{
		// all three neighbors found already?
		if (m_used[other_triangle_index] != 7)
		{
			for (int other_edge_index = 0; other_edge_index < 3; other_edge_index++)
			{
				if (vertices[other_edge_index] == vertex1 && vertices[(other_edge_index + 1) % 3] == vertex0)
				{
					m_neighbors[triangle_index * 6 + edge_index] = other_triangle_index;
					m_neighbors[triangle_index * 6 + edge_index + 3] = other_edge_index;
					m_used[triangle_index] |= 1 << edge_index;

					m_neighbors[other_triangle_index * 6 + other_edge_index] = triangle_index;
					m_neighbors[other_triangle_index * 6 + other_edge_index + 3] = edge_index;
					m_used[other_triangle_index] |= 1 << other_edge_index;

					return;
				}
			}
		}
	}
}

CStripper::CStripper(int triangle_count, WORD (*triangles)[3])
{
	int triangle_index;

	m_triangle_count = triangle_count;
	m_triangles = triangles;
	m_used = new int[triangle_count];
	m_neighbors = new int[triangle_count * 6];

	for (triangle_index = 0; triangle_index < triangle_count; triangle_index++)
	{
		m_neighbors[triangle_index * 6 + 0] = NO_NEIGHBOR;
		m_neighbors[triangle_index * 6 + 1] = NO_NEIGHBOR;
		m_neighbors[triangle_index * 6 + 2] = NO_NEIGHBOR;
	}

	// until the neighbors are known, m_used holds a bit for each edge that has one
	csmemset(m_used, 0, m_triangle_count * sizeof(m_used[0]));

	for (triangle_index = 0; triangle_index < triangle_count; triangle_index++)
	{
		for (int edge_index = 0; edge_index < 3; edge_index++)
		{
			if (!(m_used[triangle_index] & (1 << edge_index)))
			{
				InitTriangleInfo(triangle_index, edge_index);
			}
		}
	}

	csmemset(m_used, 0, m_triangle_count * sizeof(m_used[0]));
}

CStripper::~CStripper()
{
	delete[] m_used;
	m_used = NULL;
	delete[] m_neighbors;
	m_neighbors = NULL;
}

BOOL CVertCache::Add(int strip_id, int vertex)
{
	for (int entry_index = 0; entry_index < VERTEX_CACHE_SIZE; entry_index++)
	{
		if (vertex == m_vertices[entry_index])
		{
			// hits within the same strip do not count
			if (strip_id != m_strip_ids[entry_index])
			{
				m_hit_count++;
				m_strip_ids[entry_index] = strip_id;

				return TRUE;
			}

			return FALSE;
		}
	}

	m_vertices[m_next_entry] = (WORD)vertex;
	m_strip_ids[m_next_entry] = strip_id;
	m_next_entry = (m_next_entry + 1) % VERTEX_CACHE_SIZE;

	return TRUE;
}

void CStripList::RemoveStripFromList(CStrip **strip)
{
	for (DWORD strip_index = 0; strip_index < m_strip_count; strip_index++)
	{
		if (&m_strips[strip_index] == strip)
		{
			delete m_strips[strip_index];

			m_strip_count--;
			for (; strip_index < m_strip_count; strip_index++)
			{
				m_strips[strip_index] = m_strips[strip_index + 1];
			}

			break;
		}
	}
}

CStrip **FindBestCachedStrip(CStripList *strips, const CVertCache &cache)
{
	if (!strips->m_strip_count)
	{
		return NULL;
	}

	CStrip **best_strip = strips->m_strips;
	DWORD best_length = (*best_strip)->m_index_count;
	int first_clockwise = (*best_strip)->m_clockwise;
	BOOL best_reversed = FALSE;
	int best_hit_count = -1;

	for (DWORD strip_index = 0; strip_index < strips->m_strip_count; strip_index++)
	{
		CStrip *strip = strips->m_strips[strip_index];
		DWORD length = strip->m_index_count;
		BOOL reversed = FALSE;

		// only strips of the same winding and parity can take the place of the first one
		if (strip->m_clockwise == first_clockwise && (best_length & 1) == (length & 1))
		{
			CVertCache strip_cache = cache;

			for (DWORD index = 0; index < length; index++)
			{
				strip_cache.Add(2, strip->m_indices[index]);
			}

			// a strip of even length can be reversed without changing its winding
			if (!(length & 1))
			{
				CVertCache reversed_cache = cache;

				for (int reversed_index = strip->m_index_count - 1; reversed_index >= 0; reversed_index--)
				{
					reversed_cache.Add(2, strip->m_indices[reversed_index]);
				}

				if (reversed_cache.m_hit_count > strip_cache.m_hit_count)
				{
					strip_cache = reversed_cache;
					reversed = TRUE;
				}
			}

			int hit_count = strip_cache.m_hit_count - cache.m_hit_count;

			if (hit_count > best_hit_count)
			{
				best_hit_count = hit_count;
				best_strip = &strips->m_strips[strip_index];
				best_length = length;
				best_reversed = reversed;
			}
		}
	}

	if (best_reversed)
	{
		CStrip *strip = *best_strip;
		int index0 = 0;
		int index1 = strip->m_index_count - 1;

		while (index0 < index1)
		{
			WORD index = strip->m_indices[index0];

			strip->m_indices[index0++] = strip->m_indices[index1];
			strip->m_indices[index1--] = index;
		}
	}

	// the best strip takes the first place in the list
	if (best_strip != strips->GetHead())
	{
		CStrip *strip = *best_strip;

		*best_strip = *strips->GetHead();
		*strips->GetHead() = strip;
	}

	return strips->GetHead();
}

int CStripper::CreateLongStrip(CStripList *strips, WORD **strip_indices, stripify_allocate_proc allocate)
{
	// two indices to connect each strip with the next one, and one to correct the winding
	int maximum_index_count = strips->m_strip_count * 3 + 2;
	DWORD index;

	for (DWORD strip_index = 0; strip_index < strips->m_strip_count; strip_index++)
	{
		maximum_index_count += strips->m_strips[strip_index]->m_index_count;
	}

	WORD *indices = (WORD *)allocate(maximum_index_count * sizeof(WORD));
	int index_count = 0;
	CVertCache cache;
	CStrip **strip_reference = strips->GetHead();
	CStrip *strip = *strip_reference;

	for (index = 0; index < strip->m_index_count; index++)
	{
		indices[index_count++] = strip->m_indices[index];
		cache.Add(1, strip->m_indices[index]);
	}

	strips->RemoveStripFromList(strip_reference);

	while (strips->m_strip_count)
	{
		strip_reference = FindBestCachedStrip(strips, cache);
		strip = *strip_reference;

		WORD last_index = indices[index_count - 1];
		WORD first_index = strip->m_indices[0];

		// connect the strips with degenerate triangles
		if (first_index != last_index)
		{
			indices[index_count++] = last_index;
			indices[index_count++] = first_index;
		}

		if (strip->m_clockwise != !(index_count & 1))
		{
			indices[index_count++] = first_index;
		}

		for (index = 0; index < strip->m_index_count; index++)
		{
			indices[index_count++] = strip->m_indices[index];
			cache.Add(1, strip->m_indices[index]);
		}

		strips->RemoveStripFromList(strip_reference);
	}

	*strip_indices = indices;

	return index_count;
}

DWORD Stripify(DWORD triangle_count, WORD *triangle_indices, DWORD *strip_index_count, WORD **strip_indices, stripify_allocate_proc allocate)
{
	if (!triangle_count || !triangle_indices)
	{
		return 0;
	}

	CStripper stripper(triangle_count, (WORD (*)[3])triangle_indices);
	CStripList *best_strips = NULL;
	DWORD best_index_count = 0;
	struct
	{
		int maximum_length;
		BOOL look_ahead;
	} passes[] =
	{
		{ MAXIMUM_STRIP_LENGTH, TRUE },
		{ MAXIMUM_STRIP_LENGTH, FALSE },
	};

	for (int pass_index = 0; pass_index < (int)NUMBEROF(passes); pass_index++)
	{
		CStripList *strips = new CStripList(triangle_count);

		stripper.BuildStrips(strips, passes[pass_index].maximum_length, passes[pass_index].look_ahead);

		DWORD index_count = (strips->m_strip_count - 1) * 2;

		for (DWORD strip_index = 0; strip_index < strips->m_strip_count; strip_index++)
		{
			index_count += strips->m_strips[strip_index]->m_index_count;
		}

		if (!best_index_count || index_count < best_index_count)
		{
			delete best_strips;
			best_strips = strips;
			best_index_count = index_count;
		}
		else
		{
			delete strips;
		}
	}

	DWORD index_count = stripper.CreateLongStrip(best_strips, strip_indices, allocate);

	delete best_strips;

	if (strip_index_count)
	{
		*strip_index_count = index_count;
	}

	return index_count;
}
