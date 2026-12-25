#ifndef __SIMULATION_ENCODING_H__
#define __SIMULATION_ENCODING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

class c_bitstream;
struct player_action;
struct simulation_update;
union real_point3d;

/* ---------- prototypes */

void simulation_update_encode(c_bitstream *packet, struct simulation_update const *update);
bool simulation_update_decode(c_bitstream *packet, struct simulation_update *update);
bool simulation_update_compare(struct simulation_update const *update1, struct simulation_update *update2);
void player_action_encode(c_bitstream *packet, player_action const *action);
bool player_action_decode(c_bitstream *packet, player_action *action);
bool player_action_compare(player_action const *action1, player_action *action2);
void simulation_write_quantized_position(c_bitstream *packet, real_point3d const *position, long axis_encoding_bit_count, bool fixup_quantized_position_inside_bsp);
void simulation_read_quantized_position(c_bitstream *packet, real_point3d *position, long axis_encoding_bit_count);
bool simulation_compare_quantized_positions(real_point3d const *position_a, real_point3d const *position_b, long axis_encoding_bit_count);
void simulation_write_quantized_node_space_position(c_bitstream *packet, real_point3d const *position, long axis_encoding_bit_count);
void simulation_read_quantized_node_space_position(c_bitstream *packet, real_point3d *position, long axis_encoding_bit_count);

#endif // __SIMULATION_ENCODING_H__
