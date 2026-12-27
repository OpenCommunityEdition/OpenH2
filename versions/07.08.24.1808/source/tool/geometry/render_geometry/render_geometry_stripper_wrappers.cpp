/*
RENDER_GEOMETRY_STRIPPER_WRAPPERS.CPP

wrappers around the triangle strippers that the geometry importer uses.
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "geometry/render_geometry/strippers/NvTriStrip.h"
#include "geometry/render_geometry/strippers/pt_striper.h"
#include "tool/geometry/render_geometry/render_geometry_stripper_wrappers.h"
#include "tool/geometry/render_geometry/XBStrip.h"

#include <new>

/* ---------- constants */

#define THIS_FILE ".\\geometry\\render_geometry\\strippers\\render_geometry_stripper_wrappers.cpp"

/* ---------- code */

long XB_stripify(long triangle_count, word const *triangle_indices, long *strip_index_count, word **strip_indices, void *(__cdecl *allocate)(dword size))
{
	return Stripify(triangle_count, const_cast<word *>(triangle_indices), reinterpret_cast<dword *>(strip_index_count), strip_indices, allocate);
}

/* nobody calls the two others; their names are ours, after that of the first */
long PT_stripify(long triangle_count, word const *triangle_indices, long *strip_index_count, word **ppStripIndices, void *(__cdecl *allocate)(dword size))
{
	long *topology = (long *)allocate(3 * triangle_count * sizeof(long));
	STRIPERCREATE sc;
	STRIPERRESULT sr;
	long index_count;

	match_assert(THIS_FILE, 52, topology);

	for (dword index = 0; index < (dword)(3 * triangle_count); index++)
	{
		topology[index] = triangle_indices[index];
	}

	{
		Striper striper;

		sc.DFaces = topology;
		sc.NbFaces = triangle_count;
		sc.AskForWords = true;
		sc.ConnectAllStrips = true;
		sc.OneSided = true;
		sc.SGIAlgorithm = false;
		striper.Init(sc);
		striper.Compute(sr);
	}

	match_assert(THIS_FILE, 79, sr.NbStrips==1);
	index_count = sr.StripLengths[0];
	*ppStripIndices = (word *)allocate(index_count * sizeof(word));
	match_assert(THIS_FILE, 83, *ppStripIndices);
	csmemcpy(*ppStripIndices, sr.StripRuns, index_count * sizeof(word));
	*strip_index_count = index_count;
	delete [] topology;

	return index_count;
}

long NV_stripify(long triangle_count, word const *triangle_indices, long *strip_index_count, word **ppStripIndices, void *(__cdecl *allocate)(dword size))
{
	PrimitiveGroup *pGroups;
	word numGroups;
	word index_count;

	SetCacheSize(CACHESIZE_GEFORCE3);
	SetStitchStrips(true);
	GenerateStrips(triangle_indices, 3 * triangle_count, &pGroups, &numGroups);
	match_assert(THIS_FILE, 108, numGroups==1);
	*ppStripIndices = (word *)allocate(pGroups->numIndices * sizeof(word));
	match_assert(THIS_FILE, 111, *ppStripIndices);
	csmemcpy(*ppStripIndices, pGroups->indices, pGroups->numIndices * sizeof(word));
	*strip_index_count = pGroups->numIndices;
	index_count = (word)pGroups->numIndices;
	delete [] pGroups;

	return index_count;
}

/* makes no strip */
long null_stripify(long triangle_count, word const *triangle_indices, long *strip_index_count, word **ppStripIndices, void *(__cdecl *allocate)(dword size))
{
	long index_count = 0;
	word *strip_indices = NULL;

	return index_count;
}
