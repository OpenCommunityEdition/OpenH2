/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "geometry/geometry_definitions_new.h"
#include "math/real_math.h"
#include "models/render_model_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tool/geometry/render_geometry/prt_simulation.h"
#include "tool/tool.h"

#include <stdio.h>
#include <windows.h>

/* ---------- constants */

enum
{
	MAXIMUM_SECTIONS_PER_PRT_LOD = 512,
	MAXIMUM_PRT_SIMULATOR_COMMAND_LINE = 512,

	PRT_SH_ORDER = 3,
	PRT_CLUSTER_COUNT = 10,
	PRT_PCA_VECTORS_PER_CLUSTER = 4,
	PRT_RAY_COUNT = 1024,
	PRT_BOUNCE_COUNT = 1,

	/* the mean and the vectors of each cluster: the coefficients of three colors */
	PRT_CLUSTER_BASIS_COUNT = PRT_CLUSTER_COUNT * (PRT_PCA_VECTORS_PER_CLUSTER + 1) * 3 * PRT_SH_ORDER * PRT_SH_ORDER,
	PRT_CLUSTER_BASIS_SIZE = PRT_CLUSTER_BASIS_COUNT * sizeof(real),

	/* the cluster and the weights of the vectors */
	PRT_VERTEX_SIZE = (PRT_PCA_VECTORS_PER_CLUSTER + 1) * sizeof(real)
};

#define PRT_LENGTH_SCALE 25.0f

/* ---------- types */

struct prt_simulation_lod
{
	long vertex_count;
	long triangle_count;
	long section_count;
	long section_indices[MAXIMUM_SECTIONS_PER_PRT_LOD];
};

struct prt_simulation_vertex
{
	real_point3d position;
	real_vector3d normal;
};

/* ---------- prototypes */

bool collect_prt_lods(render_model_definition const *render_model);
bool write_prt_mesh_file(char const *filename, render_model_definition const *render_model);
bool run_prt_simulator(char const *mesh_filename);
bool import_prt_file(char const *filename, unsigned long file_size, render_model_definition *render_model);

/* ---------- globals */

static prt_simulation_lod prt_lods[NUMBER_OF_GEOMETRY_DETAIL_LEVELS];
static long prt_lod_count;
static long prt_total_triangle_count;
static long prt_total_vertex_count;

/* ---------- code */

bool collect_prt_lods(render_model_definition const *render_model)
{
	for (long region_index = 0; region_index < render_model->regions.count; region_index++)
	{
		render_model_region const *region = TAG_BLOCK_GET_ELEMENT(&render_model->regions, region_index, render_model_region);
		render_model_permutation const *permutation;

		if (region->permutations.count > 1)
		{
			return false;
		}

		permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, 0, render_model_permutation);
		for (long lod_index = 0; lod_index < NUMBER_OF_GEOMETRY_DETAIL_LEVELS; lod_index++)
		{
			long section_index = permutation->section_indices[lod_index];

			if (section_index != NONE)
			{
				render_model_section const *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);

				if (section)
				{
					prt_lods[lod_index].section_indices[prt_lods[lod_index].section_count] = section_index;
					prt_lods[lod_index].section_count++;
					prt_lods[lod_index].vertex_count += section->section_info.total_vertex_count;
					prt_lods[lod_index].triangle_count += section->section_info.total_triangle_count;
				}
			}
		}

		/* the lowest levels of detail can be the same section */
		long equal_lod_count = 0;
		long first_section_index = permutation->section_indices[0];

		for (long lod_index = 1; lod_index < NUMBER_OF_GEOMETRY_DETAIL_LEVELS; lod_index++)
		{
			if (permutation->section_indices[lod_index] != first_section_index)
			{
				break;
			}
			equal_lod_count++;
		}

		if (NUMBER_OF_GEOMETRY_DETAIL_LEVELS - equal_lod_count > prt_lod_count)
		{
			prt_lod_count = NUMBER_OF_GEOMETRY_DETAIL_LEVELS - equal_lod_count;
		}
	}

	return true;
}

/* The simulator reads a list of triangles for each level of detail, the highest one first. */
bool write_prt_mesh_file(char const *filename, render_model_definition const *render_model)
{
	DWORD num_of_bytes;
	HANDLE file = CreateFileA(filename, GENERIC_WRITE, FILE_SHARE_WRITE, NULL, CREATE_ALWAYS, 0, NULL);

	if (file == INVALID_HANDLE_VALUE)
	{
		return false;
	}

	if (!WriteFile(file, &prt_lod_count, sizeof(prt_lod_count), &num_of_bytes, NULL))
	{
		error(_error_silent, "### ERROR file write failed\n");
		return false;
	}

	for (long lod_index = 0; lod_index < prt_lod_count; lod_index++)
	{
		long simulation_lod_index = NUMBER_OF_GEOMETRY_DETAIL_LEVELS - 1 - lod_index;
		prt_simulation_vertex *vertices;
		word *indices;

		vertices = (prt_simulation_vertex *)operator new(prt_lods[simulation_lod_index].vertex_count * sizeof(prt_simulation_vertex));
		if (!vertices)
		{
			error(_error_silent, "### ERROR memory allocation failed\n");
			return false;
		}
		indices = (word *)operator new(3 * prt_lods[simulation_lod_index].triangle_count * sizeof(word));
		if (!indices)
		{
			error(_error_silent, "### ERROR memory allocation failed\n");
			return false;
		}

		long total_vert_count = 0;
		for (long lod_section_index = 0; lod_section_index < prt_lods[simulation_lod_index].section_count; lod_section_index++)
		{
			long section_index = prt_lods[simulation_lod_index].section_indices[lod_section_index];
			render_model_section const *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);
			render_model_section_data const *section_data = TAG_BLOCK_GET_ELEMENT(&section->section_data, 0, render_model_section_data);

			for (long vertex_index = 0; vertex_index < section_data->section.raw_vertices.count; vertex_index++)
			{
				geometry_vertex const *vertex = TAG_BLOCK_GET_ELEMENT(&section_data->section.raw_vertices, vertex_index, geometry_vertex);

				vertices[total_vert_count].position = vertex->point.position;
				vertices[total_vert_count].normal = vertex->normal;
				total_vert_count++;
			}
		}

		long index_count = 0;
		long first_vertex_index = 0;
		for (long lod_section_index = 0; lod_section_index < prt_lods[simulation_lod_index].section_count; lod_section_index++)
		{
			long section_index = prt_lods[simulation_lod_index].section_indices[lod_section_index];
			render_model_section const *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);
			render_model_section_data const *section_data = TAG_BLOCK_GET_ELEMENT(&section->section_data, 0, render_model_section_data);

			for (long part_index = 0; part_index < section_data->section.parts.count; part_index++)
			{
				geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&section_data->section.parts, part_index, geometry_part);
				bool triangle_list = TEST_FLAG(part->flags, _geometry_part_override_triangle_list_bit);

				if (geometry_part_type_is_opaque(part->type))
				{
					long strip_start_index = part->indices_start_index;
					long strip_length = part->indices_length;

					if (triangle_list)
					{
						for (long index = 0; index < strip_length; index += 3)
						{
							word index0 = *TAG_BLOCK_GET_ELEMENT(&section_data->section.indices, strip_start_index + index, word);
							word index1 = *TAG_BLOCK_GET_ELEMENT(&section_data->section.indices, strip_start_index + index + 1, word);
							word index2 = *TAG_BLOCK_GET_ELEMENT(&section_data->section.indices, strip_start_index + index + 2, word);

							index0 += first_vertex_index;
							index1 += first_vertex_index;
							index2 += first_vertex_index;

							if (index0 != index1 && index1 != index2 && index0 != index2)
							{
								indices[index_count] = index0;
								indices[index_count + 1] = index1;
								indices[index_count + 2] = index2;
								index_count += 3;
							}
						}
					}
					else
					{
						bool even = true;

						for (long index = 0; index < strip_length - 2; index++)
						{
							word index0 = *TAG_BLOCK_GET_ELEMENT(&section_data->section.indices, strip_start_index + index, word);
							word index1 = *TAG_BLOCK_GET_ELEMENT(&section_data->section.indices, strip_start_index + index + 1, word);
							word index2 = *TAG_BLOCK_GET_ELEMENT(&section_data->section.indices, strip_start_index + index + 2, word);

							index0 += first_vertex_index;
							index1 += first_vertex_index;
							index2 += first_vertex_index;

							if (index0 != index1 && index1 != index2 && index0 != index2)
							{
								if (even)
								{
									indices[index_count] = index0;
									indices[index_count + 1] = index1;
									indices[index_count + 2] = index2;
								}
								else
								{
									indices[index_count] = index0;
									indices[index_count + 1] = index2;
									indices[index_count + 2] = index1;
								}
								index_count += 3;
							}
							even = !even;
						}
					}
				}
			}

			first_vertex_index += section->section_info.total_vertex_count;
		}

		long facecount = index_count / 3;
		prt_total_triangle_count += facecount;
		prt_total_vertex_count += total_vert_count;

		WriteFile(file, &total_vert_count, sizeof(total_vert_count), &num_of_bytes, NULL);
		WriteFile(file, &facecount, sizeof(facecount), &num_of_bytes, NULL);
		WriteFile(file, vertices, total_vert_count * sizeof(prt_simulation_vertex), &num_of_bytes, NULL);
		WriteFile(file, indices, index_count * sizeof(word), &num_of_bytes, NULL);

		operator delete(vertices);
		operator delete(indices);
	}

	CloseHandle(file);

	return true;
}

bool run_prt_simulator(char const *mesh_filename)
{
	char cmd[MAXIMUM_PRT_SIMULATOR_COMMAND_LINE];
	STARTUPINFOA startup_info;
	PROCESS_INFORMATION process_information;
	HANDLE process_handle;

	printf("Running simulator, please wait...\n");
	sprintf(cmd, "prt_sim %s -debug -c%d -p%d -o%d -b%d -r%d -l%f", mesh_filename, PRT_CLUSTER_COUNT, PRT_PCA_VECTORS_PER_CLUSTER, PRT_SH_ORDER, PRT_BOUNCE_COUNT, PRT_RAY_COUNT, PRT_LENGTH_SCALE);

	csmemset(&startup_info, 0, sizeof(startup_info));
	startup_info.cb = sizeof(startup_info);
	startup_info.dwFlags = STARTF_USESHOWWINDOW;
	startup_info.wShowWindow = SW_HIDE;
	CreateProcessA(NULL, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &startup_info, &process_information);

	process_handle = process_information.hProcess;
	CloseHandle(process_information.hThread);
	WaitForSingleObject(process_handle, INFINITE);
	CloseHandle(process_handle);
	printf("Simulator finished\n");

	return true;
}

bool import_prt_file(char const *filename, unsigned long file_size, render_model_definition *render_model)
{
	DWORD num_of_bytes;
	byte *buffer;
	prt_info *info;
	long cluster_basis_index;
	long pca_data_index;
	long buffer_offset;
	HANDLE file = CreateFileA(filename, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);

	if (file == INVALID_HANDLE_VALUE)
	{
		return false;
	}

	if (GetFileSize(file, NULL) != file_size)
	{
		error(_error_silent, "### prt data size mismatchd\n");
		CloseHandle(file);
		return false;
	}

	buffer = (byte *)operator new(file_size);
	if (!ReadFile(file, buffer, file_size, &num_of_bytes, NULL))
	{
		error(_error_silent, "### ERROR import prt data into tag\n");
		CloseHandle(file);
		return false;
	}

	tag_block_resize(&render_model->prt_info, 0);
	tag_block_resize(&render_model->prt_info, 1);
	info = TAG_BLOCK_GET_ELEMENT(&render_model->prt_info, 0, prt_info);
	info->length_scale = PRT_LENGTH_SCALE;
	info->number_of_bounces = PRT_BOUNCE_COUNT;
	info->number_of_clusters = PRT_CLUSTER_COUNT;
	info->number_of_lods_in_model = (short)prt_lod_count;
	info->pca_vectors_per_cluster = PRT_PCA_VECTORS_PER_CLUSTER;
	info->number_of_rays = PRT_RAY_COUNT;
	info->m_sh_order = PRT_SH_ORDER;
	info->subsurface_scattering_material_index = 0;

	tag_block_resize(&info->lod_info, prt_lod_count);
	tag_block_resize(&info->cluster_basis, prt_lod_count * PRT_CLUSTER_BASIS_SIZE / sizeof(real));
	tag_block_resize(&info->raw_pca_data, (file_size - prt_lod_count * PRT_CLUSTER_BASIS_SIZE) / sizeof(real));

	cluster_basis_index = 0;
	pca_data_index = 0;
	buffer_offset = 0;
	for (long lod_index = 0; lod_index < prt_lod_count; lod_index++)
	{
		long simulation_lod_index = NUMBER_OF_GEOMETRY_DETAIL_LEVELS - 1 - lod_index;
		prt_lod_info *lod_info = TAG_BLOCK_GET_ELEMENT(&info->lod_info, lod_index, prt_lod_info);
		lod_info->cluster_offset = lod_index * PRT_CLUSTER_BASIS_COUNT;

		for (long basis_index = 0; basis_index < PRT_CLUSTER_BASIS_COUNT; basis_index++)
		{
			*TAG_BLOCK_GET_ELEMENT(&info->cluster_basis, cluster_basis_index + basis_index, real) = ((real const *)(buffer + buffer_offset))[basis_index];
		}
		buffer_offset += PRT_CLUSTER_BASIS_SIZE;
		cluster_basis_index += PRT_CLUSTER_BASIS_COUNT;

		tag_block_resize(&lod_info->section_info, prt_lods[simulation_lod_index].section_count);
		for (long lod_section_index = 0; lod_section_index < prt_lods[simulation_lod_index].section_count; lod_section_index++)
		{
			prt_section_info *section_info = TAG_BLOCK_GET_ELEMENT(&lod_info->section_info, lod_section_index, prt_section_info);
			render_model_section const *section;
			unsigned long section_data_size;
			long section_data_count;

			section_info->section_index = prt_lods[simulation_lod_index].section_indices[lod_section_index];
			section_info->pca_data_offset = pca_data_index;

			section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_info->section_index, render_model_section);
			section_data_size = section->section_info.total_vertex_count * PRT_VERTEX_SIZE;
			section_data_count = section_data_size / sizeof(real);

			for (long data_index = 0; data_index < section_data_count; data_index++)
			{
				*TAG_BLOCK_GET_ELEMENT(&info->raw_pca_data, pca_data_index + data_index, real) = ((real const *)(buffer + buffer_offset))[data_index];
			}
			pca_data_index += section_data_count;
			buffer_offset += section_data_size;
		}
	}

	operator delete(buffer);
	CloseHandle(file);

	return true;
}

bool simulate_render_model_prt(char const *tag_name)
{
	long tag_index = tag_load(RENDER_MODEL_DEFINITION_TAG, tag_name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));

	if (tag_index != NONE)
	{
		render_model_definition *render_model;

		csmemset(prt_lods, 0, sizeof(prt_lods));
		prt_lod_count = 0;
		prt_total_vertex_count = 0;
		prt_total_triangle_count = 0;

		render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, tag_index);
		if (tool_can_save_tag(tag_index, false))
		{
			char gemoetry_data_file_name[260];
			char prt_data_file_name[260];

			if (!collect_prt_lods(render_model))
			{
				error(_error_silent, "### ERROR  %s can't support more than 1 permutation)", tag_name);
				return false;
			}

			sprintf(gemoetry_data_file_name, "C:\\halo2\\tags\\%s.msb", tag_name);
			sprintf(prt_data_file_name, "C:\\halo2\\tags\\%s.prt", tag_name);
			if (!write_prt_mesh_file(gemoetry_data_file_name, render_model))
			{
				error(_error_silent, "### ERROR  fail to dump data for prt");
				return false;
			}

			bool simulated = false;

			if (run_prt_simulator(gemoetry_data_file_name))
			{
				long file_size = PRT_VERTEX_SIZE * prt_total_vertex_count + PRT_CLUSTER_BASIS_SIZE * prt_lod_count;

				if (import_prt_file(prt_data_file_name, file_size, render_model))
				{
					simulated = true;
				}
			}

			if (!simulated)
			{
				error(_error_silent, "### ERROR  fail to run simulator");
				return false;
			}

			tag_save(tag_index);
		}
		else
		{
			error(_error_silent, "### ERROR render model '%s' is not writable (is it checked out from sourcesafe?)", tag_name);
		}
		tag_unload(tag_index);
	}

	return true;
}
