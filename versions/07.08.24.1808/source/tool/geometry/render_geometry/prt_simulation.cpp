/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries_errors.h"
#include "geometry/geometry_definitions_new.h"
#include "math/real_math.h"
#include "tag_files/tag_group_tags.h"
#include "models/render_model_definitions.h"
#include "tag_files/tag_groups.h"
#include "tool/geometry/render_geometry/prt_simulation.h"

#include <stdio.h>
#include <wchar.h>
#include <windows.h>

/* ---------- constants */

enum
{
	MAXIMUM_PRT_SIMULATOR_COMMAND_LINE = 512
};

/* ---------- types */

struct prt_simulation_vertex
{
	real_point3d position;
	real_vector3d normal;
};

/* ---------- prototypes */

/* the names of these three are guesses */
static long get_permutation_lod_count(render_model_permutation const *permutation);
static BOOL start_process(char *command_line, BOOL close_process_handle, HANDLE *out_process_handle);
static void copy_reals_to_block(tag_block *block, real const *data, long start_index, long count);

/* ---------- globals */

static real const k_prt_length_scale = 25.0f;

prt_simulation_lod prt_lods[NUMBER_OF_GEOMETRY_DETAIL_LEVELS];
long prt_lod_count;
long prt_total_triangle_count;
long prt_total_vertex_count;

/* ---------- code */

static long get_permutation_lod_count(render_model_permutation const *permutation)
{
	/* the lowest levels of detail can be the same section */
	long first_section_index = permutation->section_indices[0];
	long equal_lod_count = 0;

	for (long lod_index = 1; lod_index < NUMBER_OF_GEOMETRY_DETAIL_LEVELS; lod_index++)
	{
		if (permutation->section_indices[lod_index] != first_section_index)
		{
			break;
		}
		equal_lod_count++;
	}

	return NUMBER_OF_GEOMETRY_DETAIL_LEVELS - equal_lod_count;
}

bool collect_prt_lods(render_model_definition const *render_model)
{
	for (long region_index = 0; region_index < render_model->regions.count; region_index++)
	{
		render_model_region const *region = TAG_BLOCK_GET_ELEMENT(&render_model->regions, region_index, render_model_region);

		if (region->permutations.count > 1)
		{
			return false;
		}

		long permutation_index = 0;
		render_model_permutation const *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, render_model_permutation);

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

		long lod_count = get_permutation_lod_count(permutation);

		if (lod_count > prt_lod_count)
		{
			prt_lod_count = lod_count;
		}
	}

	return true;
}

/* The simulator reads a list of triangles for each level of detail, the highest one first. */
bool write_prt_mesh_file(char const *filename, render_model_definition const *render_model)
{
	HANDLE file = CreateFileW(c_string_converter(filename).get_wide(), GENERIC_WRITE, FILE_SHARE_WRITE, NULL, CREATE_ALWAYS, 0, NULL);

	if (file == INVALID_HANDLE_VALUE)
	{
		return false;
	}

	DWORD num_of_bytes;
	BOOL written = WriteFile(file, &prt_lod_count, sizeof(prt_lod_count), &num_of_bytes, NULL);

	if (!written)
	{
		error(_error_silent, c_string_resource(3692).c_str());
		return false;
	}

	for (long lod_index = 0; lod_index < prt_lod_count; lod_index++)
	{
		long simulation_lod_index = NUMBER_OF_GEOMETRY_DETAIL_LEVELS - lod_index - 1;
		prt_simulation_vertex *vertices = NULL;
		word *indices = NULL;

		try
		{
			vertices = new prt_simulation_vertex[prt_lods[simulation_lod_index].vertex_count];
			indices = new word[prt_lods[simulation_lod_index].triangle_count * 3];

			if (!vertices)
			{
				error(_error_silent, c_string_resource(3693).c_str());
				return false;
			}
			if (!indices)
			{
				error(_error_silent, c_string_resource(3693).c_str());
				return false;
			}

			long total_vert_count = 0;
			for (long lod_section_index = 0; lod_section_index < prt_lods[simulation_lod_index].section_count; lod_section_index++)
			{
				long section_index = prt_lods[simulation_lod_index].section_indices[lod_section_index];
				render_model_section const *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);
				render_model_section_data const *section_data = TAG_BLOCK_GET_ELEMENT(&section->section_data, 0, render_model_section_data);
				geometry_section const *geometry = &section_data->section;

				for (long vertex_index = 0; vertex_index < geometry->raw_vertices.count; vertex_index++)
				{
					geometry_vertex const *vertex = TAG_BLOCK_GET_ELEMENT(&geometry->raw_vertices, vertex_index, geometry_vertex);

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
				geometry_section const *geometry = &section_data->section;

				for (long part_index = 0; part_index < geometry->parts.count; part_index++)
				{
					geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&geometry->parts, part_index, geometry_part);
					bool triangle_list = TEST_FLAG(part->flags, _geometry_part_override_triangle_list_bit);

					if (geometry_part_type_is_opaque(part->type))
					{
						long strip_start_index = part->indices_start_index;
						long strip_length = part->indices_length;

						if (triangle_list)
						{
							for (long index = 0; index < strip_length; index += 3)
							{
								word index0 = *TAG_BLOCK_GET_ELEMENT(&geometry->indices, strip_start_index + index, word);
								word index1 = *TAG_BLOCK_GET_ELEMENT(&geometry->indices, strip_start_index + index + 1, word);
								word index2 = *TAG_BLOCK_GET_ELEMENT(&geometry->indices, strip_start_index + index + 2, word);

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
								word index0 = *TAG_BLOCK_GET_ELEMENT(&geometry->indices, strip_start_index + index, word);
								word index1 = *TAG_BLOCK_GET_ELEMENT(&geometry->indices, strip_start_index + index + 1, word);
								word index2 = *TAG_BLOCK_GET_ELEMENT(&geometry->indices, strip_start_index + index + 2, word);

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
		}
		catch (...)
		{
			if (vertices)
			{
				delete [] vertices;
			}
			if (indices)
			{
				delete [] indices;
			}
			CloseHandle(file);

			throw;
		}

		delete [] vertices;
		delete [] indices;
	}

	CloseHandle(file);

	return true;
}

bool run_prt_simulator(char const *mesh_filename)
{
	char cmd[MAXIMUM_PRT_SIMULATOR_COMMAND_LINE];
	HANDLE process_handle;

	wprintf(c_string_resource(3694).c_str());
	sprintf_s(cmd, sizeof(cmd), "prt_sim %s -debug -c%d -p%d -o%d -b%d -r%d -l%f", mesh_filename, PRT_CLUSTER_COUNT, PRT_PCA_VECTORS_PER_CLUSTER, PRT_SH_ORDER, PRT_BOUNCE_COUNT, PRT_RAY_COUNT, k_prt_length_scale);

	start_process(cmd, FALSE, &process_handle);
	WaitForSingleObject(process_handle, INFINITE);
	CloseHandle(process_handle);
	wprintf(c_string_resource(3695).c_str());

	return true;
}

static BOOL start_process(char *command_line, BOOL close_process_handle, HANDLE *out_process_handle)
{
	STARTUPINFOA sinfo;
	PROCESS_INFORMATION pinfo;
	BOOL result;

	csmemset(&sinfo, 0, sizeof(sinfo));
	sinfo.cb = sizeof(sinfo);
	sinfo.dwFlags = STARTF_USESHOWWINDOW;
	sinfo.wShowWindow = SW_HIDE;
	result = CreateProcessA(NULL, command_line, NULL, NULL, FALSE, 0, NULL, NULL, &sinfo, &pinfo);

	if (close_process_handle)
	{
		CloseHandle(pinfo.hProcess);
	}
	if (out_process_handle)
	{
		*out_process_handle = pinfo.hProcess;
	}
	CloseHandle(pinfo.hThread);

	return result;
}

static void copy_reals_to_block(tag_block *block, real const *data, long start_index, long count)
{
	for (long index = 0; index < count; index++)
	{
		real *element = TAG_BLOCK_GET_ELEMENT(block, start_index + index, real);

		*element = data[index];
	}
}

bool import_prt_file(char const *filename, unsigned long file_size, render_model_definition *render_model)
{
	HANDLE file = CreateFileW(c_string_converter(filename).get_wide(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);

	if (file == INVALID_HANDLE_VALUE)
	{
		return false;
	}

	unsigned long actual_file_size = GetFileSize(file, NULL);

	if (actual_file_size != file_size)
	{
		error(_error_silent, c_string_resource(3696).c_str());
		CloseHandle(file);
		return false;
	}

	byte *buffer = new byte[file_size];
	DWORD num_of_bytes;
	BOOL read = ReadFile(file, buffer, file_size, &num_of_bytes, NULL);

	if (!read)
	{
		error(_error_silent, c_string_resource(3697).c_str());
		CloseHandle(file);
		return false;
	}

	tag_block_resize(&render_model->prt_info, 0);
	tag_block_resize(&render_model->prt_info, 1);

	prt_info *info = TAG_BLOCK_GET_ELEMENT(&render_model->prt_info, 0, prt_info);
	info->length_scale = k_prt_length_scale;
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

	long cluster_basis_index = 0;
	long pca_data_index = 0;
	long buffer_offset = 0;
	for (long lod_index = 0; lod_index < prt_lod_count; lod_index++)
	{
		long simulation_lod_index = NUMBER_OF_GEOMETRY_DETAIL_LEVELS - lod_index - 1;
		prt_lod_info *lod_info = TAG_BLOCK_GET_ELEMENT(&info->lod_info, lod_index, prt_lod_info);
		lod_info->cluster_offset = lod_index * PRT_CLUSTER_BASIS_COUNT;

		copy_reals_to_block(&info->cluster_basis, (real const *)(buffer + buffer_offset), cluster_basis_index, PRT_CLUSTER_BASIS_COUNT);
		buffer_offset += PRT_CLUSTER_BASIS_SIZE;
		cluster_basis_index += PRT_CLUSTER_BASIS_COUNT;

		tag_block_resize(&lod_info->section_info, prt_lods[simulation_lod_index].section_count);
		for (long lod_section_index = 0; lod_section_index < prt_lods[simulation_lod_index].section_count; lod_section_index++)
		{
			prt_section_info *section_info = TAG_BLOCK_GET_ELEMENT(&lod_info->section_info, lod_section_index, prt_section_info);
			render_model_section const *section;
			unsigned long section_data_size;

			section_info->section_index = prt_lods[simulation_lod_index].section_indices[lod_section_index];
			section_info->pca_data_offset = pca_data_index;

			section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_info->section_index, render_model_section);
			section_data_size = section->section_info.total_vertex_count * PRT_VERTEX_SIZE;

			copy_reals_to_block(&info->raw_pca_data, (real const *)(buffer + buffer_offset), pca_data_index, section_data_size / sizeof(real));
			pca_data_index += section_data_size / sizeof(real);
			buffer_offset += section_data_size;
		}
	}

	delete [] buffer;
	CloseHandle(file);

	return true;
}
