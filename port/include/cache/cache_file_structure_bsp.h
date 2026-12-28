#ifndef OPENH2_CACHE_FILE_STRUCTURE_BSP_H
#define OPENH2_CACHE_FILE_STRUCTURE_BSP_H
#pragma once

/* BSP blocks live in a separate transfer between the tag table and tag data. */
class c_cache_file_structure_bsp
{
public:
	/* render_weather.cpp indexes visible and distances by the cluster palette index. */
	enum { k_maximum_visible_weather_systems = 16, MAXIMUM_WEATHER_POLYHEDRA_PER_STRUCTURE = 32 };

	c_cache_file_structure_bsp(void const *base, long size) :
		m_base((unsigned long)base), m_size(size)
	{
	}

	bool valid(structure_bsp const *structure) const
	{
		if (!contains(structure, 1) || structure->collision_bsp.count != 1 ||
			!block_valid<collision_bsp>(structure->collision_bsp) ||
			!collision_valid(*TAG_BLOCK_GET_ELEMENT(&structure->collision_bsp, 0, collision_bsp const)) ||
			!block_valid<structure_collision_material>(structure->collision_materials) ||
			!geometry_valid(structure) || !weather_valid(structure) ||
			!block_valid<structure_background_sound_palette_entry>(structure->background_sound_palette) ||
			!block_valid<structure_sound_environment_palette_entry>(structure->sound_environment_palette) ||
			!sound_clusters_valid(structure->ambience_sound_clusters) ||
			!sound_clusters_valid(structure->reverb_sound_clusters))
			return false;

		tag_block const &clusters = structure->clusters;
		tag_block const &portals = structure->cluster_portals;
		if (clusters.count > MAXIMUM_CLUSTERS_PER_STRUCTURE || !block_valid<structure_cluster>(clusters) ||
			portals.count > MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE || !block_valid<cluster_portal>(portals) ||
			!audibility_valid(structure->audibility, clusters.count))
			return false;

		for (long index = 0; index < portals.count; index++)
		{
			cluster_portal const *portal = TAG_BLOCK_GET_ELEMENT(&portals, index, cluster_portal const);
			for (long side = 0; side < 2; side++)
			{
				if (portal->cluster_indices[side] < 0 || portal->cluster_indices[side] >= clusters.count)
					return false;
			}
			if (portal->vertices.count < 3 || portal->vertices.count > MAXIMUM_VERTICES_PER_CLUSTER_PORTAL ||
				!block_valid<real_point3d>(portal->vertices))
				return false;
		}
		for (long index = 0; index < clusters.count; index++)
		{
			structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&clusters, index, structure_cluster const);
			if (cluster->weather_palette_index != NONE && (cluster->weather_palette_index < 0 ||
				cluster->weather_palette_index >= structure->weather_palette.count ||
				cluster->weather_palette_index >= k_maximum_visible_weather_systems))
				return false;
			/* A portal has two sides. Each instance can occur once in this cluster. */
			if (cluster->portal_indices.count > 2 * portals.count ||
				cluster->instanced_geometry_indices.count > structure->instanced_geometry_instances.count ||
				!block_valid<short>(cluster->portal_indices) || !block_valid<word>(cluster->instanced_geometry_indices))
				return false;
			for (long link = 0; link < cluster->portal_indices.count; link++)
			{
				short number = *TAG_BLOCK_GET_ELEMENT(&cluster->portal_indices, link, short const);
				if (number < 0 || number >= portals.count)
					return false;
				cluster_portal const *portal = TAG_BLOCK_GET_ELEMENT(&portals, number, cluster_portal const);
				if (portal->cluster_indices[0] != index && portal->cluster_indices[1] != index)
					return false;
			}
			for (long link = 0; link < cluster->instanced_geometry_indices.count; link++)
			{
				word number = *TAG_BLOCK_GET_ELEMENT(&cluster->instanced_geometry_indices, link, word const);
				if (number >= structure->instanced_geometry_instances.count)
					return false;
			}
		}
		return true;
	}

	template<typename T>
	bool contains(T const *address, long count) const
	{
		unsigned long offset = (unsigned long)address - m_base;
		return address && count > 0 && !((unsigned long)address % alignof(T)) &&
			offset >= sizeof(s_cache_file_structure_bsp_header) && offset < m_size &&
			(unsigned long)count <= (m_size - offset) / sizeof(T);
	}

private:
	template<typename T>
	bool block_valid(tag_block const &block) const
	{
		return !block.count || contains((T const *)block.address, block.count);
	}

	bool audibility_valid(tag_block const &block, long clusters) const
	{
		if (!block.count)
			return true;
		if (!block_valid<s_structure_audibility>(block))
			return false;

		s_structure_audibility const *sound = TAG_BLOCK_GET_ELEMENT(&block, 0, s_structure_audibility const);
		long doors = sound->door_occluder_count;
		if (doors < 0 || doors > k_maximum_door_occluders_per_structure_bsp)
			return false;

		/* One row per cluster and two per door. Each row starts on a 32-bit boundary. */
		long pairs = clusters * (clusters - 1) / 2;
		return sound->cluster_door_portal_encoded_pas.count >= clusters * BIT_VECTOR_SIZE_IN_LONGS(doors) &&
			block_valid<unsigned long>(sound->cluster_door_portal_encoded_pas) &&
			sound->door_portals_encoded_pas.count >= 2 * doors * BIT_VECTOR_SIZE_IN_LONGS(clusters) &&
			block_valid<unsigned long>(sound->door_portals_encoded_pas) &&
			sound->door_to_machine_door_index_mapping.count == doors &&
			block_valid<char>(sound->door_to_machine_door_index_mapping) &&
			sound->cluster_to_cluster_encoded_distances.count >= pairs &&
			block_valid<byte>(sound->cluster_to_cluster_encoded_distances) &&
			sound->ai_deafening_encoded_pas.count >= BIT_VECTOR_SIZE_IN_LONGS(pairs) &&
			block_valid<unsigned long>(sound->ai_deafening_encoded_pas);
	}

	bool weather_valid(structure_bsp const *structure) const
	{
		tag_block const &polyhedra = structure->weather_polyhedra;
		if (structure->weather_palette.count > MAXIMUM_WEATHER_PALETTE_ENTRIES_PER_STRUCTURE ||
			!block_valid<structure_weather_palette_entry>(structure->weather_palette) ||
			polyhedra.count > MAXIMUM_WEATHER_POLYHEDRA_PER_STRUCTURE || !block_valid<structure_weather_polyhedron>(polyhedra))
			return false;

		for (long index = 0; index < polyhedra.count; index++)
		{
			structure_weather_polyhedron const *polyhedron = TAG_BLOCK_GET_ELEMENT(&polyhedra, index, structure_weather_polyhedron const);
			if (!block_valid<real_plane3d>(polyhedron->planes))
				return false;
		}
		return true;
	}

	bool sound_clusters_valid(tag_block const &clusters) const
	{
		if (!block_valid<s_structure_sound_cluster>(clusters))
			return false;
		for (long index = 0; index < clusters.count; index++)
		{
			s_structure_sound_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&clusters, index, s_structure_sound_cluster const);
			if (!block_valid<short>(cluster->portal_designators))
				return false;
		}
		return true;
	}

	bool collision_valid(collision_bsp const &bsp) const
	{
		return block_valid<real_plane3d>(bsp.bsp3d.planes) && block_valid<collision_surface>(bsp.surfaces) &&
			block_valid<collision_edge>(bsp.edges) && block_valid<collision_vertex>(bsp.vertices);
	}

	bool geometry_valid(structure_bsp const *structure) const
	{
		tag_block const &definitions = structure->instanced_geometry_definitions;
		tag_block const &instances = structure->instanced_geometry_instances;
		if (!block_valid<structure_instanced_geometry_definition>(definitions) ||
			instances.count > k_maximum_instance_geometry_instances_per_structure_bsp ||
			!block_valid<structure_instanced_geometry_instance>(instances))
			return false;

		for (long index = 0; index < definitions.count; index++)
		{
			structure_instanced_geometry_definition const *definition =
				TAG_BLOCK_GET_ELEMENT(&definitions, index, structure_instanced_geometry_definition const);
			if (!collision_valid(definition->bsp))
				return false;
			if (definition->bsp.surfaces.count > 0 && (definition->bsp_physics.count != 1 ||
				!contains((long const *)definition->bsp_physics.address, k_collision_bsp_physics_definition_size / sizeof(long))))
				return false;
		}
		for (long index = 0; index < instances.count; index++)
		{
			structure_instanced_geometry_instance const *instance =
				TAG_BLOCK_GET_ELEMENT(&instances, index, structure_instanced_geometry_instance const);
			if (instance->definition_block_index < 0 || instance->definition_block_index >= definitions.count)
				return false;
		}
		return true;
	}

	unsigned long m_base;
	unsigned long m_size;
};

#endif
