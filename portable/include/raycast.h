#ifndef PORTABLE_RAYCAST_H
#define PORTABLE_RAYCAST_H

#include <stdint.h>
#include "beam_material.h"

/* Observe the VGA material sample and the reflector result. Coordinates
 * refer to the playfield, before the background row offset is applied. */
#ifdef EMPIRES_ROUTE_OBSERVERS
typedef void (*raycast_sample_observer)(int16_t x, int16_t y, uint8_t index, uint8_t hit);
void raycast_set_sample_observer(raycast_sample_observer observer);
void raycast_verify_board(const struct beam_plane *beam);
void raycast_verify_sample(const struct beam_plane *beam, int x, int y, int hit);
#endif

#endif
