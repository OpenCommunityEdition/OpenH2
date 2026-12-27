/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"

/* ---------- constants */

static unsigned long const vertex_shader_code_simple[]=
{
#include "generated/vertex_shader_code_simple.inl"
};

static unsigned long const vertex_shader_code_convolution[]=
{
#include "generated/vertex_shader_code_convolution.inl"
};

static unsigned long const vertex_shader_code_debug[]=
{
#include "generated/vertex_shader_code_debug.inl"
};

static unsigned long const vertex_shader_code_decal[]=
{
#include "generated/vertex_shader_code_decal.inl"
};

static unsigned long const vertex_shader_code_effect[]=
{
#include "generated/vertex_shader_code_effect.inl"
};

static unsigned long const vertex_shader_code_particle_camera_facing[]=
{
#include "generated/vertex_shader_code_particle_camera_facing.inl"
};

static unsigned long const vertex_shader_code_particle_direction_facing[]=
{
#include "generated/vertex_shader_code_particle_direction_facing.inl"
};

static unsigned long const vertex_shader_code_particle_drawprim[]=
{
#include "generated/vertex_shader_code_particle_drawprim.inl"
};

static unsigned long const vertex_shader_code_particle_axis_aligned[]=
{
#include "generated/vertex_shader_code_particle_axis_aligned.inl"
};

static unsigned long const vertex_shader_code_dynamic_reflect_copy[]=
{
#include "generated/vertex_shader_code_dynamic_reflect_copy.inl"
};

static unsigned long const vertex_shader_code_lens_flare[]=
{
#include "generated/vertex_shader_code_lens_flare.inl"
};

static unsigned long const vertex_shader_code_fog_screen[]=
{
#include "generated/vertex_shader_code_fog_screen.inl"
};

static unsigned long const vertex_shader_code_screen[]=
{
#include "generated/vertex_shader_code_screen.inl"
};

static unsigned long const vertex_shader_code_screen2[]=
{
#include "generated/vertex_shader_code_screen2.inl"
};

static unsigned long const vertex_shader_code_tangent_space_rigid[]=
{
#include "generated/vertex_shader_code_tangent_space_rigid.inl"
};

static unsigned long const vertex_shader_code_tangent_space_rigid_boned[]=
{
#include "generated/vertex_shader_code_tangent_space_rigid_boned.inl"
};

static unsigned long const vertex_shader_code_tangent_space_skinned_1_node[]=
{
#include "generated/vertex_shader_code_tangent_space_skinned_1_node.inl"
};

static unsigned long const vertex_shader_code_tangent_space_skinned_2_nodes[]=
{
#include "generated/vertex_shader_code_tangent_space_skinned_2_nodes.inl"
};

static unsigned long const vertex_shader_code_tangent_space_skinned_3_nodes[]=
{
#include "generated/vertex_shader_code_tangent_space_skinned_3_nodes.inl"
};

static unsigned long const vertex_shader_code_tangent_space_skinned_4_nodes[]=
{
#include "generated/vertex_shader_code_tangent_space_skinned_4_nodes.inl"
};

static unsigned long const vertex_shader_code_tangent_space_worldspace[]=
{
#include "generated/vertex_shader_code_tangent_space_worldspace.inl"
};

static unsigned long const vertex_shader_code_bumpaccum_rigid[]=
{
#include "generated/vertex_shader_code_bumpaccum_rigid.inl"
};

static unsigned long const vertex_shader_code_bumpaccum_rigid_boned[]=
{
#include "generated/vertex_shader_code_bumpaccum_rigid_boned.inl"
};

static unsigned long const vertex_shader_code_bumpaccum_skinned_1_node[]=
{
#include "generated/vertex_shader_code_bumpaccum_skinned_1_node.inl"
};

static unsigned long const vertex_shader_code_bumpaccum_skinned_2_nodes[]=
{
#include "generated/vertex_shader_code_bumpaccum_skinned_2_nodes.inl"
};

static unsigned long const vertex_shader_code_bumpaccum_skinned_3_nodes[]=
{
#include "generated/vertex_shader_code_bumpaccum_skinned_3_nodes.inl"
};

static unsigned long const vertex_shader_code_bumpaccum_skinned_4_nodes[]=
{
#include "generated/vertex_shader_code_bumpaccum_skinned_4_nodes.inl"
};

static unsigned long const vertex_shader_code_bumpaccum_worldspace[]=
{
#include "generated/vertex_shader_code_bumpaccum_worldspace.inl"
};

static unsigned long const vertex_shader_code_normal_rigid[]=
{
#include "generated/vertex_shader_code_normal_rigid.inl"
};

static unsigned long const vertex_shader_code_normal_rigid_boned[]=
{
#include "generated/vertex_shader_code_normal_rigid_boned.inl"
};

static unsigned long const vertex_shader_code_normal_skinned_1_node[]=
{
#include "generated/vertex_shader_code_normal_skinned_1_node.inl"
};

static unsigned long const vertex_shader_code_normal_skinned_2_nodes[]=
{
#include "generated/vertex_shader_code_normal_skinned_2_nodes.inl"
};

static unsigned long const vertex_shader_code_normal_skinned_3_nodes[]=
{
#include "generated/vertex_shader_code_normal_skinned_3_nodes.inl"
};

static unsigned long const vertex_shader_code_normal_skinned_4_nodes[]=
{
#include "generated/vertex_shader_code_normal_skinned_4_nodes.inl"
};

static unsigned long const vertex_shader_code_normal_worldspace[]=
{
#include "generated/vertex_shader_code_normal_worldspace.inl"
};

static unsigned long const vertex_shader_code_lightaccum_rigid[]=
{
#include "generated/vertex_shader_code_lightaccum_rigid.inl"
};

static unsigned long const vertex_shader_code_lightaccum_rigid_boned[]=
{
#include "generated/vertex_shader_code_lightaccum_rigid_boned.inl"
};

static unsigned long const vertex_shader_code_lightaccum_worldspace[]=
{
#include "generated/vertex_shader_code_lightaccum_worldspace.inl"
};

static unsigned long const vertex_shader_code_lightaccum_spherical_rigid[]=
{
#include "generated/vertex_shader_code_lightaccum_spherical_rigid.inl"
};

static unsigned long const vertex_shader_code_lightaccum_spherical_rigid_boned[]=
{
#include "generated/vertex_shader_code_lightaccum_spherical_rigid_boned.inl"
};

static unsigned long const vertex_shader_code_lightaccum_spherical_worldspace[]=
{
#include "generated/vertex_shader_code_lightaccum_spherical_worldspace.inl"
};

static unsigned long const vertex_shader_code_lightaccum_utility_rigid[]=
{
#include "generated/vertex_shader_code_lightaccum_utility_rigid.inl"
};

static unsigned long const vertex_shader_code_lightaccum_utility_rigid_boned[]=
{
#include "generated/vertex_shader_code_lightaccum_utility_rigid_boned.inl"
};

static unsigned long const vertex_shader_code_lightaccum_utility_skinned_1_node[]=
{
#include "generated/vertex_shader_code_lightaccum_utility_skinned_1_node.inl"
};

static unsigned long const vertex_shader_code_lightaccum_utility_skinned_2_nodes[]=
{
#include "generated/vertex_shader_code_lightaccum_utility_skinned_2_nodes.inl"
};

static unsigned long const vertex_shader_code_lightaccum_utility_skinned_3_nodes[]=
{
#include "generated/vertex_shader_code_lightaccum_utility_skinned_3_nodes.inl"
};

static unsigned long const vertex_shader_code_lightaccum_utility_skinned_4_nodes[]=
{
#include "generated/vertex_shader_code_lightaccum_utility_skinned_4_nodes.inl"
};

static unsigned long const vertex_shader_code_lightaccum_utility_worldspace[]=
{
#include "generated/vertex_shader_code_lightaccum_utility_worldspace.inl"
};

static unsigned long const vertex_shader_code_lightaccum_utility_spherical_rigid[]=
{
#include "generated/vertex_shader_code_lightaccum_utility_spherical_rigid.inl"
};

static unsigned long const vertex_shader_code_lightaccum_utility_spherical_rigid_boned[]=
{
#include "generated/vertex_shader_code_lightaccum_utility_spherical_rigid_boned.inl"
};

static unsigned long const vertex_shader_code_lightaccum_utility_spherical_skinned_1_node[]=
{
#include "generated/vertex_shader_code_lightaccum_utility_spherical_skinned_1_node.inl"
};

static unsigned long const vertex_shader_code_lightaccum_utility_spherical_skinned_2_nodes[]=
{
#include "generated/vertex_shader_code_lightaccum_utility_spherical_skinned_2_nodes.inl"
};

static unsigned long const vertex_shader_code_lightaccum_utility_spherical_skinned_3_nodes[]=
{
#include "generated/vertex_shader_code_lightaccum_utility_spherical_skinned_3_nodes.inl"
};

static unsigned long const vertex_shader_code_lightaccum_utility_spherical_skinned_4_nodes[]=
{
#include "generated/vertex_shader_code_lightaccum_utility_spherical_skinned_4_nodes.inl"
};

static unsigned long const vertex_shader_code_lightaccum_utility_spherical_worldspace[]=
{
#include "generated/vertex_shader_code_lightaccum_utility_spherical_worldspace.inl"
};

static unsigned long const vertex_shader_code_lightaccum_utility_accumulated_bump_rigid[]=
{
#include "generated/vertex_shader_code_lightaccum_utility_accumulated_bump_rigid.inl"
};

static unsigned long const vertex_shader_code_lightaccum_utility_accumulated_bump_rigid_boned[]=
{
#include "generated/vertex_shader_code_lightaccum_utility_accumulated_bump_rigid_boned.inl"
};

static unsigned long const vertex_shader_code_lightaccum_utility_accumulated_bump_skinned_1_node[]=
{
#include "generated/vertex_shader_code_lightaccum_utility_accumulated_bump_skinned_1_node.inl"
};

static unsigned long const vertex_shader_code_lightaccum_utility_accumulated_bump_skinned_2_nodes[]=
{
#include "generated/vertex_shader_code_lightaccum_utility_accumulated_bump_skinned_2_nodes.inl"
};

static unsigned long const vertex_shader_code_lightaccum_utility_accumulated_bump_skinned_3_nodes[]=
{
#include "generated/vertex_shader_code_lightaccum_utility_accumulated_bump_skinned_3_nodes.inl"
};

static unsigned long const vertex_shader_code_lightaccum_utility_accumulated_bump_skinned_4_nodes[]=
{
#include "generated/vertex_shader_code_lightaccum_utility_accumulated_bump_skinned_4_nodes.inl"
};

static unsigned long const vertex_shader_code_lightaccum_utility_accumulated_bump_worldspace[]=
{
#include "generated/vertex_shader_code_lightaccum_utility_accumulated_bump_worldspace.inl"
};

static unsigned long const vertex_shader_code_lightaccum_utility_accumulated_bump_spherical_rigid[]=
{
#include "generated/vertex_shader_code_lightaccum_utility_accumulated_bump_spherical_rigid.inl"
};

static unsigned long const vertex_shader_code_lightaccum_utility_accumulated_bump_spherical_rigid_boned[]=
{
#include "generated/vertex_shader_code_lightaccum_utility_accumulated_bump_spherical_rigid_boned.inl"
};

static unsigned long const vertex_shader_code_lightaccum_utility_accumulated_bump_spherical_skinned_1_node[]=
{
#include "generated/vertex_shader_code_lightaccum_utility_accumulated_bump_spherical_skinned_1_node.inl"
};

static unsigned long const vertex_shader_code_lightaccum_utility_accumulated_bump_spherical_skinned_2_nodes[]=
{
#include "generated/vertex_shader_code_lightaccum_utility_accumulated_bump_spherical_skinned_2_nodes.inl"
};

static unsigned long const vertex_shader_code_lightaccum_utility_accumulated_bump_spherical_skinned_3_nodes[]=
{
#include "generated/vertex_shader_code_lightaccum_utility_accumulated_bump_spherical_skinned_3_nodes.inl"
};

static unsigned long const vertex_shader_code_lightaccum_utility_accumulated_bump_spherical_skinned_4_nodes[]=
{
#include "generated/vertex_shader_code_lightaccum_utility_accumulated_bump_spherical_skinned_4_nodes.inl"
};

static unsigned long const vertex_shader_code_lightaccum_utility_accumulated_bump_spherical_worldspace[]=
{
#include "generated/vertex_shader_code_lightaccum_utility_accumulated_bump_spherical_worldspace.inl"
};

static unsigned long const vertex_shader_code_self_illumination_rigid[]=
{
#include "generated/vertex_shader_code_self_illumination_rigid.inl"
};

static unsigned long const vertex_shader_code_self_illumination_rigid_boned[]=
{
#include "generated/vertex_shader_code_self_illumination_rigid_boned.inl"
};

static unsigned long const vertex_shader_code_self_illumination_worldspace[]=
{
#include "generated/vertex_shader_code_self_illumination_worldspace.inl"
};

static unsigned long const vertex_shader_code_environment_map_rigid[]=
{
#include "generated/vertex_shader_code_environment_map_rigid.inl"
};

static unsigned long const vertex_shader_code_environment_map_rigid_boned[]=
{
#include "generated/vertex_shader_code_environment_map_rigid_boned.inl"
};

static unsigned long const vertex_shader_code_environment_map_skinned_1_node[]=
{
#include "generated/vertex_shader_code_environment_map_skinned_1_node.inl"
};

static unsigned long const vertex_shader_code_environment_map_skinned_2_nodes[]=
{
#include "generated/vertex_shader_code_environment_map_skinned_2_nodes.inl"
};

static unsigned long const vertex_shader_code_environment_map_skinned_3_nodes[]=
{
#include "generated/vertex_shader_code_environment_map_skinned_3_nodes.inl"
};

static unsigned long const vertex_shader_code_environment_map_skinned_4_nodes[]=
{
#include "generated/vertex_shader_code_environment_map_skinned_4_nodes.inl"
};

static unsigned long const vertex_shader_code_environment_map_worldspace[]=
{
#include "generated/vertex_shader_code_environment_map_worldspace.inl"
};

static unsigned long const vertex_shader_code_environment_map_accumulated_bump_rigid[]=
{
#include "generated/vertex_shader_code_environment_map_accumulated_bump_rigid.inl"
};

static unsigned long const vertex_shader_code_environment_map_accumulated_bump_rigid_boned[]=
{
#include "generated/vertex_shader_code_environment_map_accumulated_bump_rigid_boned.inl"
};

static unsigned long const vertex_shader_code_environment_map_accumulated_bump_worldspace[]=
{
#include "generated/vertex_shader_code_environment_map_accumulated_bump_worldspace.inl"
};

static unsigned long const vertex_shader_code_fog_incident_radiosity_rigid[]=
{
#include "generated/vertex_shader_code_fog_incident_radiosity_rigid.inl"
};

static unsigned long const vertex_shader_code_fog_incident_radiosity_rigid_boned[]=
{
#include "generated/vertex_shader_code_fog_incident_radiosity_rigid_boned.inl"
};

static unsigned long const vertex_shader_code_fog_incident_radiosity_skinned_1_node[]=
{
#include "generated/vertex_shader_code_fog_incident_radiosity_skinned_1_node.inl"
};

static unsigned long const vertex_shader_code_fog_incident_radiosity_skinned_2_nodes[]=
{
#include "generated/vertex_shader_code_fog_incident_radiosity_skinned_2_nodes.inl"
};

static unsigned long const vertex_shader_code_fog_incident_radiosity_skinned_3_nodes[]=
{
#include "generated/vertex_shader_code_fog_incident_radiosity_skinned_3_nodes.inl"
};

static unsigned long const vertex_shader_code_fog_incident_radiosity_skinned_4_nodes[]=
{
#include "generated/vertex_shader_code_fog_incident_radiosity_skinned_4_nodes.inl"
};

static unsigned long const vertex_shader_code_fog_incident_radiosity_worldspace[]=
{
#include "generated/vertex_shader_code_fog_incident_radiosity_worldspace.inl"
};

static unsigned long const vertex_shader_code_fog_rigid[]=
{
#include "generated/vertex_shader_code_fog_rigid.inl"
};

static unsigned long const vertex_shader_code_fog_rigid_boned[]=
{
#include "generated/vertex_shader_code_fog_rigid_boned.inl"
};

static unsigned long const vertex_shader_code_fog_worldspace[]=
{
#include "generated/vertex_shader_code_fog_worldspace.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_constant_rigid[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_constant_rigid.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_constant_rigid_boned[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_constant_rigid_boned.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_constant_skinned_1_node[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_constant_skinned_1_node.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_constant_skinned_2_nodes[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_constant_skinned_2_nodes.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_constant_skinned_3_nodes[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_constant_skinned_3_nodes.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_constant_skinned_4_nodes[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_constant_skinned_4_nodes.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_constant_worldspace[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_constant_worldspace.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_texture_rigid[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_texture_rigid.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_texture_rigid_boned[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_texture_rigid_boned.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_texture_worldspace[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_texture_worldspace.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_section_texture_rigid[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_section_texture_rigid.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_section_texture_rigid_boned[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_section_texture_rigid_boned.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_section_texture_worldspace[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_section_texture_worldspace.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_bump_constant_rigid[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_bump_constant_rigid.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_bump_constant_rigid_boned[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_bump_constant_rigid_boned.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_bump_constant_skinned_1_node[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_bump_constant_skinned_1_node.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_bump_constant_skinned_2_nodes[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_bump_constant_skinned_2_nodes.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_bump_constant_skinned_3_nodes[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_bump_constant_skinned_3_nodes.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_bump_constant_skinned_4_nodes[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_bump_constant_skinned_4_nodes.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_bump_constant_worldspace[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_bump_constant_worldspace.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_bump_texture_rigid[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_bump_texture_rigid.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_bump_texture_rigid_boned[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_bump_texture_rigid_boned.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_bump_texture_skinned_1_node[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_bump_texture_skinned_1_node.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_bump_texture_skinned_2_nodes[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_bump_texture_skinned_2_nodes.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_bump_texture_skinned_3_nodes[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_bump_texture_skinned_3_nodes.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_bump_texture_skinned_4_nodes[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_bump_texture_skinned_4_nodes.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_bump_texture_worldspace[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_bump_texture_worldspace.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_bump_section_texture_rigid[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_bump_section_texture_rigid.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_bump_section_texture_rigid_boned[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_bump_section_texture_rigid_boned.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_bump_section_texture_skinned_1_node[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_bump_section_texture_skinned_1_node.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_bump_section_texture_skinned_2_nodes[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_bump_section_texture_skinned_2_nodes.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_bump_section_texture_skinned_3_nodes[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_bump_section_texture_skinned_3_nodes.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_bump_section_texture_skinned_4_nodes[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_bump_section_texture_skinned_4_nodes.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_bump_section_texture_worldspace[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_bump_section_texture_worldspace.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_accumulated_bump_constant_rigid[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_accumulated_bump_constant_rigid.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_accumulated_bump_constant_rigid_boned[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_accumulated_bump_constant_rigid_boned.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_accumulated_bump_constant_worldspace[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_accumulated_bump_constant_worldspace.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_accumulated_bump_texture_rigid[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_accumulated_bump_texture_rigid.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_accumulated_bump_texture_rigid_boned[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_accumulated_bump_texture_rigid_boned.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_accumulated_bump_texture_worldspace[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_accumulated_bump_texture_worldspace.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_accumulated_bump_section_texture_rigid[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_accumulated_bump_section_texture_rigid.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_accumulated_bump_section_texture_rigid_boned[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_accumulated_bump_section_texture_rigid_boned.inl"
};

static unsigned long const vertex_shader_code_lightmap_indirect_accumulated_bump_section_texture_worldspace[]=
{
#include "generated/vertex_shader_code_lightmap_indirect_accumulated_bump_section_texture_worldspace.inl"
};

static unsigned long const vertex_shader_code_stencilshadow_caps_rigid[]=
{
#include "generated/vertex_shader_code_stencilshadow_caps_rigid.inl"
};

static unsigned long const vertex_shader_code_stencilshadow_caps_rigid_boned[]=
{
#include "generated/vertex_shader_code_stencilshadow_caps_rigid_boned.inl"
};

static unsigned long const vertex_shader_code_stencilshadow_caps_worldspace[]=
{
#include "generated/vertex_shader_code_stencilshadow_caps_worldspace.inl"
};

static unsigned long const vertex_shader_code_stencilshadow_caps_projected_rigid[]=
{
#include "generated/vertex_shader_code_stencilshadow_caps_projected_rigid.inl"
};

static unsigned long const vertex_shader_code_stencilshadow_caps_projected_rigid_boned[]=
{
#include "generated/vertex_shader_code_stencilshadow_caps_projected_rigid_boned.inl"
};

static unsigned long const vertex_shader_code_stencilshadow_caps_projected_worldspace[]=
{
#include "generated/vertex_shader_code_stencilshadow_caps_projected_worldspace.inl"
};

static unsigned long const vertex_shader_code_stencilshadow_stitches_rigid[]=
{
#include "generated/vertex_shader_code_stencilshadow_stitches_rigid.inl"
};

static unsigned long const vertex_shader_code_stencilshadow_stitches_rigid_boned[]=
{
#include "generated/vertex_shader_code_stencilshadow_stitches_rigid_boned.inl"
};

static unsigned long const vertex_shader_code_stencilshadow_stitches_worldspace[]=
{
#include "generated/vertex_shader_code_stencilshadow_stitches_worldspace.inl"
};

static unsigned long const vertex_shader_code_stencilshadow_stitches_projected_rigid[]=
{
#include "generated/vertex_shader_code_stencilshadow_stitches_projected_rigid.inl"
};

static unsigned long const vertex_shader_code_stencilshadow_stitches_projected_rigid_boned[]=
{
#include "generated/vertex_shader_code_stencilshadow_stitches_projected_rigid_boned.inl"
};

static unsigned long const vertex_shader_code_stencilshadow_stitches_projected_worldspace[]=
{
#include "generated/vertex_shader_code_stencilshadow_stitches_projected_worldspace.inl"
};

static unsigned long const vertex_shader_code_texaccum_rigid[]=
{
#include "generated/vertex_shader_code_texaccum_rigid.inl"
};

static unsigned long const vertex_shader_code_texaccum_rigid_boned[]=
{
#include "generated/vertex_shader_code_texaccum_rigid_boned.inl"
};

static unsigned long const vertex_shader_code_texaccum_worldspace[]=
{
#include "generated/vertex_shader_code_texaccum_worldspace.inl"
};

static unsigned long const vertex_shader_code_transparent_generic_rigid[]=
{
#include "generated/vertex_shader_code_transparent_generic_rigid.inl"
};

static unsigned long const vertex_shader_code_transparent_generic_rigid_boned[]=
{
#include "generated/vertex_shader_code_transparent_generic_rigid_boned.inl"
};

static unsigned long const vertex_shader_code_transparent_generic_skinned_1_node[]=
{
#include "generated/vertex_shader_code_transparent_generic_skinned_1_node.inl"
};

static unsigned long const vertex_shader_code_transparent_generic_skinned_2_nodes[]=
{
#include "generated/vertex_shader_code_transparent_generic_skinned_2_nodes.inl"
};

static unsigned long const vertex_shader_code_transparent_generic_skinned_3_nodes[]=
{
#include "generated/vertex_shader_code_transparent_generic_skinned_3_nodes.inl"
};

static unsigned long const vertex_shader_code_transparent_generic_skinned_4_nodes[]=
{
#include "generated/vertex_shader_code_transparent_generic_skinned_4_nodes.inl"
};

static unsigned long const vertex_shader_code_transparent_generic_worldspace[]=
{
#include "generated/vertex_shader_code_transparent_generic_worldspace.inl"
};

static unsigned long const vertex_shader_code_transparent_generic_reflection_rigid[]=
{
#include "generated/vertex_shader_code_transparent_generic_reflection_rigid.inl"
};

static unsigned long const vertex_shader_code_transparent_generic_reflection_rigid_boned[]=
{
#include "generated/vertex_shader_code_transparent_generic_reflection_rigid_boned.inl"
};

static unsigned long const vertex_shader_code_transparent_generic_reflection_skinned_1_node[]=
{
#include "generated/vertex_shader_code_transparent_generic_reflection_skinned_1_node.inl"
};

static unsigned long const vertex_shader_code_transparent_generic_reflection_skinned_2_nodes[]=
{
#include "generated/vertex_shader_code_transparent_generic_reflection_skinned_2_nodes.inl"
};

static unsigned long const vertex_shader_code_transparent_generic_reflection_skinned_3_nodes[]=
{
#include "generated/vertex_shader_code_transparent_generic_reflection_skinned_3_nodes.inl"
};

static unsigned long const vertex_shader_code_transparent_generic_reflection_skinned_4_nodes[]=
{
#include "generated/vertex_shader_code_transparent_generic_reflection_skinned_4_nodes.inl"
};

static unsigned long const vertex_shader_code_transparent_generic_reflection_worldspace[]=
{
#include "generated/vertex_shader_code_transparent_generic_reflection_worldspace.inl"
};

static unsigned long const vertex_shader_code_transparent_generic_object_centered_rigid[]=
{
#include "generated/vertex_shader_code_transparent_generic_object_centered_rigid.inl"
};

static unsigned long const vertex_shader_code_transparent_generic_object_centered_rigid_boned[]=
{
#include "generated/vertex_shader_code_transparent_generic_object_centered_rigid_boned.inl"
};

static unsigned long const vertex_shader_code_transparent_generic_object_centered_skinned_1_node[]=
{
#include "generated/vertex_shader_code_transparent_generic_object_centered_skinned_1_node.inl"
};

static unsigned long const vertex_shader_code_transparent_generic_object_centered_skinned_2_nodes[]=
{
#include "generated/vertex_shader_code_transparent_generic_object_centered_skinned_2_nodes.inl"
};

static unsigned long const vertex_shader_code_transparent_generic_object_centered_skinned_3_nodes[]=
{
#include "generated/vertex_shader_code_transparent_generic_object_centered_skinned_3_nodes.inl"
};

static unsigned long const vertex_shader_code_transparent_generic_object_centered_skinned_4_nodes[]=
{
#include "generated/vertex_shader_code_transparent_generic_object_centered_skinned_4_nodes.inl"
};

static unsigned long const vertex_shader_code_transparent_generic_object_centered_worldspace[]=
{
#include "generated/vertex_shader_code_transparent_generic_object_centered_worldspace.inl"
};

/* ---------- globals */

vertex_shader_desc vertex_shader_table[NUMBER_OF_VERTEX_SHADERS]=
{
	{ NULL, vertex_shader_code_simple, (unsigned long)NONE, sizeof(vertex_shader_code_simple), NONE },
	{ NULL, vertex_shader_code_convolution, (unsigned long)NONE, sizeof(vertex_shader_code_convolution), NONE },
	{ NULL, vertex_shader_code_debug, (unsigned long)NONE, sizeof(vertex_shader_code_debug), NONE },
	{ NULL, vertex_shader_code_decal, (unsigned long)NONE, sizeof(vertex_shader_code_decal), NONE },
	{ NULL, vertex_shader_code_effect, (unsigned long)NONE, sizeof(vertex_shader_code_effect), NONE },
	{ NULL, vertex_shader_code_particle_camera_facing, (unsigned long)NONE, sizeof(vertex_shader_code_particle_camera_facing), NONE },
	{ NULL, vertex_shader_code_particle_direction_facing, (unsigned long)NONE, sizeof(vertex_shader_code_particle_direction_facing), NONE },
	{ NULL, vertex_shader_code_particle_drawprim, (unsigned long)NONE, sizeof(vertex_shader_code_particle_drawprim), NONE },
	{ NULL, vertex_shader_code_particle_axis_aligned, (unsigned long)NONE, sizeof(vertex_shader_code_particle_axis_aligned), NONE },
	{ NULL, vertex_shader_code_dynamic_reflect_copy, (unsigned long)NONE, sizeof(vertex_shader_code_dynamic_reflect_copy), NONE },
	{ NULL, vertex_shader_code_lens_flare, (unsigned long)NONE, sizeof(vertex_shader_code_lens_flare), NONE },
	{ NULL, vertex_shader_code_fog_screen, (unsigned long)NONE, sizeof(vertex_shader_code_fog_screen), NONE },
	{ NULL, vertex_shader_code_screen, (unsigned long)NONE, sizeof(vertex_shader_code_screen), NONE },
	{ NULL, vertex_shader_code_screen2, (unsigned long)NONE, sizeof(vertex_shader_code_screen2), NONE },
	{ NULL, vertex_shader_code_tangent_space_rigid, (unsigned long)NONE, sizeof(vertex_shader_code_tangent_space_rigid), NONE },
	{ NULL, vertex_shader_code_tangent_space_rigid_boned, (unsigned long)NONE, sizeof(vertex_shader_code_tangent_space_rigid_boned), NONE },
	{ NULL, vertex_shader_code_tangent_space_skinned_1_node, (unsigned long)NONE, sizeof(vertex_shader_code_tangent_space_skinned_1_node), NONE },
	{ NULL, vertex_shader_code_tangent_space_skinned_2_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_tangent_space_skinned_2_nodes), NONE },
	{ NULL, vertex_shader_code_tangent_space_skinned_3_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_tangent_space_skinned_3_nodes), NONE },
	{ NULL, vertex_shader_code_tangent_space_skinned_4_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_tangent_space_skinned_4_nodes), NONE },
	{ NULL, vertex_shader_code_tangent_space_worldspace, (unsigned long)NONE, sizeof(vertex_shader_code_tangent_space_worldspace), NONE },
	{ NULL, vertex_shader_code_bumpaccum_rigid, (unsigned long)NONE, sizeof(vertex_shader_code_bumpaccum_rigid), NONE },
	{ NULL, vertex_shader_code_bumpaccum_rigid_boned, (unsigned long)NONE, sizeof(vertex_shader_code_bumpaccum_rigid_boned), NONE },
	{ NULL, vertex_shader_code_bumpaccum_skinned_1_node, (unsigned long)NONE, sizeof(vertex_shader_code_bumpaccum_skinned_1_node), NONE },
	{ NULL, vertex_shader_code_bumpaccum_skinned_2_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_bumpaccum_skinned_2_nodes), NONE },
	{ NULL, vertex_shader_code_bumpaccum_skinned_3_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_bumpaccum_skinned_3_nodes), NONE },
	{ NULL, vertex_shader_code_bumpaccum_skinned_4_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_bumpaccum_skinned_4_nodes), NONE },
	{ NULL, vertex_shader_code_bumpaccum_worldspace, (unsigned long)NONE, sizeof(vertex_shader_code_bumpaccum_worldspace), NONE },
	{ NULL, vertex_shader_code_normal_rigid, (unsigned long)NONE, sizeof(vertex_shader_code_normal_rigid), NONE },
	{ NULL, vertex_shader_code_normal_rigid_boned, (unsigned long)NONE, sizeof(vertex_shader_code_normal_rigid_boned), NONE },
	{ NULL, vertex_shader_code_normal_skinned_1_node, (unsigned long)NONE, sizeof(vertex_shader_code_normal_skinned_1_node), NONE },
	{ NULL, vertex_shader_code_normal_skinned_2_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_normal_skinned_2_nodes), NONE },
	{ NULL, vertex_shader_code_normal_skinned_3_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_normal_skinned_3_nodes), NONE },
	{ NULL, vertex_shader_code_normal_skinned_4_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_normal_skinned_4_nodes), NONE },
	{ NULL, vertex_shader_code_normal_worldspace, (unsigned long)NONE, sizeof(vertex_shader_code_normal_worldspace), NONE },
	{ NULL, vertex_shader_code_lightaccum_rigid, (unsigned long)NONE, sizeof(vertex_shader_code_lightaccum_rigid), NONE },
	{ NULL, vertex_shader_code_lightaccum_rigid_boned, (unsigned long)NONE, sizeof(vertex_shader_code_lightaccum_rigid_boned), NONE },
	{ NULL, vertex_shader_code_lightaccum_worldspace, (unsigned long)NONE, sizeof(vertex_shader_code_lightaccum_worldspace), NONE },
	{ NULL, vertex_shader_code_lightaccum_spherical_rigid, (unsigned long)NONE, sizeof(vertex_shader_code_lightaccum_spherical_rigid), NONE },
	{ NULL, vertex_shader_code_lightaccum_spherical_rigid_boned, (unsigned long)NONE, sizeof(vertex_shader_code_lightaccum_spherical_rigid_boned), NONE },
	{ NULL, vertex_shader_code_lightaccum_spherical_worldspace, (unsigned long)NONE, sizeof(vertex_shader_code_lightaccum_spherical_worldspace), NONE },
	{ NULL, vertex_shader_code_lightaccum_utility_rigid, (unsigned long)NONE, sizeof(vertex_shader_code_lightaccum_utility_rigid), NONE },
	{ NULL, vertex_shader_code_lightaccum_utility_rigid_boned, (unsigned long)NONE, sizeof(vertex_shader_code_lightaccum_utility_rigid_boned), NONE },
	{ NULL, vertex_shader_code_lightaccum_utility_skinned_1_node, (unsigned long)NONE, sizeof(vertex_shader_code_lightaccum_utility_skinned_1_node), NONE },
	{ NULL, vertex_shader_code_lightaccum_utility_skinned_2_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_lightaccum_utility_skinned_2_nodes), NONE },
	{ NULL, vertex_shader_code_lightaccum_utility_skinned_3_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_lightaccum_utility_skinned_3_nodes), NONE },
	{ NULL, vertex_shader_code_lightaccum_utility_skinned_4_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_lightaccum_utility_skinned_4_nodes), NONE },
	{ NULL, vertex_shader_code_lightaccum_utility_worldspace, (unsigned long)NONE, sizeof(vertex_shader_code_lightaccum_utility_worldspace), NONE },
	{ NULL, vertex_shader_code_lightaccum_utility_spherical_rigid, (unsigned long)NONE, sizeof(vertex_shader_code_lightaccum_utility_spherical_rigid), NONE },
	{ NULL, vertex_shader_code_lightaccum_utility_spherical_rigid_boned, (unsigned long)NONE, sizeof(vertex_shader_code_lightaccum_utility_spherical_rigid_boned), NONE },
	{ NULL, vertex_shader_code_lightaccum_utility_spherical_skinned_1_node, (unsigned long)NONE, sizeof(vertex_shader_code_lightaccum_utility_spherical_skinned_1_node), NONE },
	{ NULL, vertex_shader_code_lightaccum_utility_spherical_skinned_2_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_lightaccum_utility_spherical_skinned_2_nodes), NONE },
	{ NULL, vertex_shader_code_lightaccum_utility_spherical_skinned_3_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_lightaccum_utility_spherical_skinned_3_nodes), NONE },
	{ NULL, vertex_shader_code_lightaccum_utility_spherical_skinned_4_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_lightaccum_utility_spherical_skinned_4_nodes), NONE },
	{ NULL, vertex_shader_code_lightaccum_utility_spherical_worldspace, (unsigned long)NONE, sizeof(vertex_shader_code_lightaccum_utility_spherical_worldspace), NONE },
	{ NULL, vertex_shader_code_lightaccum_utility_accumulated_bump_rigid, (unsigned long)NONE, sizeof(vertex_shader_code_lightaccum_utility_accumulated_bump_rigid), NONE },
	{ NULL, vertex_shader_code_lightaccum_utility_accumulated_bump_rigid_boned, (unsigned long)NONE, sizeof(vertex_shader_code_lightaccum_utility_accumulated_bump_rigid_boned), NONE },
	{ NULL, vertex_shader_code_lightaccum_utility_accumulated_bump_skinned_1_node, (unsigned long)NONE, sizeof(vertex_shader_code_lightaccum_utility_accumulated_bump_skinned_1_node), NONE },
	{ NULL, vertex_shader_code_lightaccum_utility_accumulated_bump_skinned_2_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_lightaccum_utility_accumulated_bump_skinned_2_nodes), NONE },
	{ NULL, vertex_shader_code_lightaccum_utility_accumulated_bump_skinned_3_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_lightaccum_utility_accumulated_bump_skinned_3_nodes), NONE },
	{ NULL, vertex_shader_code_lightaccum_utility_accumulated_bump_skinned_4_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_lightaccum_utility_accumulated_bump_skinned_4_nodes), NONE },
	{ NULL, vertex_shader_code_lightaccum_utility_accumulated_bump_worldspace, (unsigned long)NONE, sizeof(vertex_shader_code_lightaccum_utility_accumulated_bump_worldspace), NONE },
	{ NULL, vertex_shader_code_lightaccum_utility_accumulated_bump_spherical_rigid, (unsigned long)NONE, sizeof(vertex_shader_code_lightaccum_utility_accumulated_bump_spherical_rigid), NONE },
	{ NULL, vertex_shader_code_lightaccum_utility_accumulated_bump_spherical_rigid_boned, (unsigned long)NONE, sizeof(vertex_shader_code_lightaccum_utility_accumulated_bump_spherical_rigid_boned), NONE },
	{ NULL, vertex_shader_code_lightaccum_utility_accumulated_bump_spherical_skinned_1_node, (unsigned long)NONE, sizeof(vertex_shader_code_lightaccum_utility_accumulated_bump_spherical_skinned_1_node), NONE },
	{ NULL, vertex_shader_code_lightaccum_utility_accumulated_bump_spherical_skinned_2_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_lightaccum_utility_accumulated_bump_spherical_skinned_2_nodes), NONE },
	{ NULL, vertex_shader_code_lightaccum_utility_accumulated_bump_spherical_skinned_3_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_lightaccum_utility_accumulated_bump_spherical_skinned_3_nodes), NONE },
	{ NULL, vertex_shader_code_lightaccum_utility_accumulated_bump_spherical_skinned_4_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_lightaccum_utility_accumulated_bump_spherical_skinned_4_nodes), NONE },
	{ NULL, vertex_shader_code_lightaccum_utility_accumulated_bump_spherical_worldspace, (unsigned long)NONE, sizeof(vertex_shader_code_lightaccum_utility_accumulated_bump_spherical_worldspace), NONE },
	{ NULL, vertex_shader_code_self_illumination_rigid, (unsigned long)NONE, sizeof(vertex_shader_code_self_illumination_rigid), NONE },
	{ NULL, vertex_shader_code_self_illumination_rigid_boned, (unsigned long)NONE, sizeof(vertex_shader_code_self_illumination_rigid_boned), NONE },
	{ NULL, vertex_shader_code_self_illumination_worldspace, (unsigned long)NONE, sizeof(vertex_shader_code_self_illumination_worldspace), NONE },
	{ NULL, vertex_shader_code_environment_map_rigid, (unsigned long)NONE, sizeof(vertex_shader_code_environment_map_rigid), NONE },
	{ NULL, vertex_shader_code_environment_map_rigid_boned, (unsigned long)NONE, sizeof(vertex_shader_code_environment_map_rigid_boned), NONE },
	{ NULL, vertex_shader_code_environment_map_skinned_1_node, (unsigned long)NONE, sizeof(vertex_shader_code_environment_map_skinned_1_node), NONE },
	{ NULL, vertex_shader_code_environment_map_skinned_2_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_environment_map_skinned_2_nodes), NONE },
	{ NULL, vertex_shader_code_environment_map_skinned_3_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_environment_map_skinned_3_nodes), NONE },
	{ NULL, vertex_shader_code_environment_map_skinned_4_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_environment_map_skinned_4_nodes), NONE },
	{ NULL, vertex_shader_code_environment_map_worldspace, (unsigned long)NONE, sizeof(vertex_shader_code_environment_map_worldspace), NONE },
	{ NULL, vertex_shader_code_environment_map_accumulated_bump_rigid, (unsigned long)NONE, sizeof(vertex_shader_code_environment_map_accumulated_bump_rigid), NONE },
	{ NULL, vertex_shader_code_environment_map_accumulated_bump_rigid_boned, (unsigned long)NONE, sizeof(vertex_shader_code_environment_map_accumulated_bump_rigid_boned), NONE },
	{ NULL, vertex_shader_code_environment_map_accumulated_bump_worldspace, (unsigned long)NONE, sizeof(vertex_shader_code_environment_map_accumulated_bump_worldspace), NONE },
	{ NULL, vertex_shader_code_fog_incident_radiosity_rigid, (unsigned long)NONE, sizeof(vertex_shader_code_fog_incident_radiosity_rigid), NONE },
	{ NULL, vertex_shader_code_fog_incident_radiosity_rigid_boned, (unsigned long)NONE, sizeof(vertex_shader_code_fog_incident_radiosity_rigid_boned), NONE },
	{ NULL, vertex_shader_code_fog_incident_radiosity_skinned_1_node, (unsigned long)NONE, sizeof(vertex_shader_code_fog_incident_radiosity_skinned_1_node), NONE },
	{ NULL, vertex_shader_code_fog_incident_radiosity_skinned_2_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_fog_incident_radiosity_skinned_2_nodes), NONE },
	{ NULL, vertex_shader_code_fog_incident_radiosity_skinned_3_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_fog_incident_radiosity_skinned_3_nodes), NONE },
	{ NULL, vertex_shader_code_fog_incident_radiosity_skinned_4_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_fog_incident_radiosity_skinned_4_nodes), NONE },
	{ NULL, vertex_shader_code_fog_incident_radiosity_worldspace, (unsigned long)NONE, sizeof(vertex_shader_code_fog_incident_radiosity_worldspace), NONE },
	{ NULL, vertex_shader_code_fog_rigid, (unsigned long)NONE, sizeof(vertex_shader_code_fog_rigid), NONE },
	{ NULL, vertex_shader_code_fog_rigid_boned, (unsigned long)NONE, sizeof(vertex_shader_code_fog_rigid_boned), NONE },
	{ NULL, vertex_shader_code_fog_worldspace, (unsigned long)NONE, sizeof(vertex_shader_code_fog_worldspace), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_constant_rigid, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_constant_rigid), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_constant_rigid_boned, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_constant_rigid_boned), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_constant_skinned_1_node, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_constant_skinned_1_node), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_constant_skinned_2_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_constant_skinned_2_nodes), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_constant_skinned_3_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_constant_skinned_3_nodes), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_constant_skinned_4_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_constant_skinned_4_nodes), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_constant_worldspace, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_constant_worldspace), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_texture_rigid, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_texture_rigid), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_texture_rigid_boned, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_texture_rigid_boned), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_texture_worldspace, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_texture_worldspace), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_section_texture_rigid, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_section_texture_rigid), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_section_texture_rigid_boned, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_section_texture_rigid_boned), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_section_texture_worldspace, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_section_texture_worldspace), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_bump_constant_rigid, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_bump_constant_rigid), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_bump_constant_rigid_boned, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_bump_constant_rigid_boned), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_bump_constant_skinned_1_node, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_bump_constant_skinned_1_node), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_bump_constant_skinned_2_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_bump_constant_skinned_2_nodes), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_bump_constant_skinned_3_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_bump_constant_skinned_3_nodes), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_bump_constant_skinned_4_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_bump_constant_skinned_4_nodes), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_bump_constant_worldspace, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_bump_constant_worldspace), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_bump_texture_rigid, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_bump_texture_rigid), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_bump_texture_rigid_boned, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_bump_texture_rigid_boned), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_bump_texture_skinned_1_node, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_bump_texture_skinned_1_node), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_bump_texture_skinned_2_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_bump_texture_skinned_2_nodes), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_bump_texture_skinned_3_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_bump_texture_skinned_3_nodes), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_bump_texture_skinned_4_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_bump_texture_skinned_4_nodes), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_bump_texture_worldspace, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_bump_texture_worldspace), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_bump_section_texture_rigid, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_bump_section_texture_rigid), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_bump_section_texture_rigid_boned, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_bump_section_texture_rigid_boned), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_bump_section_texture_skinned_1_node, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_bump_section_texture_skinned_1_node), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_bump_section_texture_skinned_2_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_bump_section_texture_skinned_2_nodes), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_bump_section_texture_skinned_3_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_bump_section_texture_skinned_3_nodes), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_bump_section_texture_skinned_4_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_bump_section_texture_skinned_4_nodes), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_bump_section_texture_worldspace, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_bump_section_texture_worldspace), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_accumulated_bump_constant_rigid, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_accumulated_bump_constant_rigid), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_accumulated_bump_constant_rigid_boned, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_accumulated_bump_constant_rigid_boned), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_accumulated_bump_constant_worldspace, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_accumulated_bump_constant_worldspace), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_accumulated_bump_texture_rigid, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_accumulated_bump_texture_rigid), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_accumulated_bump_texture_rigid_boned, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_accumulated_bump_texture_rigid_boned), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_accumulated_bump_texture_worldspace, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_accumulated_bump_texture_worldspace), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_accumulated_bump_section_texture_rigid, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_accumulated_bump_section_texture_rigid), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_accumulated_bump_section_texture_rigid_boned, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_accumulated_bump_section_texture_rigid_boned), NONE },
	{ NULL, vertex_shader_code_lightmap_indirect_accumulated_bump_section_texture_worldspace, (unsigned long)NONE, sizeof(vertex_shader_code_lightmap_indirect_accumulated_bump_section_texture_worldspace), NONE },
	{ NULL, vertex_shader_code_stencilshadow_caps_rigid, (unsigned long)NONE, sizeof(vertex_shader_code_stencilshadow_caps_rigid), NONE },
	{ NULL, vertex_shader_code_stencilshadow_caps_rigid_boned, (unsigned long)NONE, sizeof(vertex_shader_code_stencilshadow_caps_rigid_boned), NONE },
	{ NULL, vertex_shader_code_stencilshadow_caps_worldspace, (unsigned long)NONE, sizeof(vertex_shader_code_stencilshadow_caps_worldspace), NONE },
	{ NULL, vertex_shader_code_stencilshadow_caps_projected_rigid, (unsigned long)NONE, sizeof(vertex_shader_code_stencilshadow_caps_projected_rigid), NONE },
	{ NULL, vertex_shader_code_stencilshadow_caps_projected_rigid_boned, (unsigned long)NONE, sizeof(vertex_shader_code_stencilshadow_caps_projected_rigid_boned), NONE },
	{ NULL, vertex_shader_code_stencilshadow_caps_projected_worldspace, (unsigned long)NONE, sizeof(vertex_shader_code_stencilshadow_caps_projected_worldspace), NONE },
	{ NULL, vertex_shader_code_stencilshadow_stitches_rigid, (unsigned long)NONE, sizeof(vertex_shader_code_stencilshadow_stitches_rigid), NONE },
	{ NULL, vertex_shader_code_stencilshadow_stitches_rigid_boned, (unsigned long)NONE, sizeof(vertex_shader_code_stencilshadow_stitches_rigid_boned), NONE },
	{ NULL, vertex_shader_code_stencilshadow_stitches_worldspace, (unsigned long)NONE, sizeof(vertex_shader_code_stencilshadow_stitches_worldspace), NONE },
	{ NULL, vertex_shader_code_stencilshadow_stitches_projected_rigid, (unsigned long)NONE, sizeof(vertex_shader_code_stencilshadow_stitches_projected_rigid), NONE },
	{ NULL, vertex_shader_code_stencilshadow_stitches_projected_rigid_boned, (unsigned long)NONE, sizeof(vertex_shader_code_stencilshadow_stitches_projected_rigid_boned), NONE },
	{ NULL, vertex_shader_code_stencilshadow_stitches_projected_worldspace, (unsigned long)NONE, sizeof(vertex_shader_code_stencilshadow_stitches_projected_worldspace), NONE },
	{ NULL, vertex_shader_code_texaccum_rigid, (unsigned long)NONE, sizeof(vertex_shader_code_texaccum_rigid), NONE },
	{ NULL, vertex_shader_code_texaccum_rigid_boned, (unsigned long)NONE, sizeof(vertex_shader_code_texaccum_rigid_boned), NONE },
	{ NULL, vertex_shader_code_texaccum_worldspace, (unsigned long)NONE, sizeof(vertex_shader_code_texaccum_worldspace), NONE },
	{ NULL, vertex_shader_code_transparent_generic_rigid, (unsigned long)NONE, sizeof(vertex_shader_code_transparent_generic_rigid), NONE },
	{ NULL, vertex_shader_code_transparent_generic_rigid_boned, (unsigned long)NONE, sizeof(vertex_shader_code_transparent_generic_rigid_boned), NONE },
	{ NULL, vertex_shader_code_transparent_generic_skinned_1_node, (unsigned long)NONE, sizeof(vertex_shader_code_transparent_generic_skinned_1_node), NONE },
	{ NULL, vertex_shader_code_transparent_generic_skinned_2_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_transparent_generic_skinned_2_nodes), NONE },
	{ NULL, vertex_shader_code_transparent_generic_skinned_3_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_transparent_generic_skinned_3_nodes), NONE },
	{ NULL, vertex_shader_code_transparent_generic_skinned_4_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_transparent_generic_skinned_4_nodes), NONE },
	{ NULL, vertex_shader_code_transparent_generic_worldspace, (unsigned long)NONE, sizeof(vertex_shader_code_transparent_generic_worldspace), NONE },
	{ NULL, vertex_shader_code_transparent_generic_reflection_rigid, (unsigned long)NONE, sizeof(vertex_shader_code_transparent_generic_reflection_rigid), NONE },
	{ NULL, vertex_shader_code_transparent_generic_reflection_rigid_boned, (unsigned long)NONE, sizeof(vertex_shader_code_transparent_generic_reflection_rigid_boned), NONE },
	{ NULL, vertex_shader_code_transparent_generic_reflection_skinned_1_node, (unsigned long)NONE, sizeof(vertex_shader_code_transparent_generic_reflection_skinned_1_node), NONE },
	{ NULL, vertex_shader_code_transparent_generic_reflection_skinned_2_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_transparent_generic_reflection_skinned_2_nodes), NONE },
	{ NULL, vertex_shader_code_transparent_generic_reflection_skinned_3_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_transparent_generic_reflection_skinned_3_nodes), NONE },
	{ NULL, vertex_shader_code_transparent_generic_reflection_skinned_4_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_transparent_generic_reflection_skinned_4_nodes), NONE },
	{ NULL, vertex_shader_code_transparent_generic_reflection_worldspace, (unsigned long)NONE, sizeof(vertex_shader_code_transparent_generic_reflection_worldspace), NONE },
	{ NULL, vertex_shader_code_transparent_generic_object_centered_rigid, (unsigned long)NONE, sizeof(vertex_shader_code_transparent_generic_object_centered_rigid), NONE },
	{ NULL, vertex_shader_code_transparent_generic_object_centered_rigid_boned, (unsigned long)NONE, sizeof(vertex_shader_code_transparent_generic_object_centered_rigid_boned), NONE },
	{ NULL, vertex_shader_code_transparent_generic_object_centered_skinned_1_node, (unsigned long)NONE, sizeof(vertex_shader_code_transparent_generic_object_centered_skinned_1_node), NONE },
	{ NULL, vertex_shader_code_transparent_generic_object_centered_skinned_2_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_transparent_generic_object_centered_skinned_2_nodes), NONE },
	{ NULL, vertex_shader_code_transparent_generic_object_centered_skinned_3_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_transparent_generic_object_centered_skinned_3_nodes), NONE },
	{ NULL, vertex_shader_code_transparent_generic_object_centered_skinned_4_nodes, (unsigned long)NONE, sizeof(vertex_shader_code_transparent_generic_object_centered_skinned_4_nodes), NONE },
	{ NULL, vertex_shader_code_transparent_generic_object_centered_worldspace, (unsigned long)NONE, sizeof(vertex_shader_code_transparent_generic_object_centered_worldspace), NONE }
};
