/* libj1939dec: decodes SAE J1939 messages from raw CAN frames. */
#ifndef J1939DEC_H
#define J1939DEC_H

#include <stddef.h>
#include <stdint.h>

#define J1939_PGN_EEC1 61444 /* 0xF004, Electronic Engine Controller 1 */

/* One decoded EEC1 message. A *_valid field is 0 when the sender marked the value
 * "not available" or "error". */
typedef struct {
    int source_address;       /* who sent it; 0 is engine #1 */
    int speed_valid;
    double engine_speed_rpm;  /* SPN 190 */
    int demand_valid;
    int driver_demand_pct;    /* SPN 512, driver's demand engine percent torque */
    int torque_valid;
    int actual_torque_pct;    /* SPN 513, actual engine percent torque */
} j1939_eec1_t;

/* The parameter group number carried in a 29-bit CAN identifier. */
uint32_t j1939_pgn(uint32_t can_id);

/* The source address carried in a 29-bit CAN identifier. */
int j1939_source(uint32_t can_id);

/* Decode an EEC1 frame. Returns 0 on success, -1 if the frame is not EEC1 or is too short. */
int j1939_decode_eec1(uint32_t can_id, const uint8_t *data, size_t len, j1939_eec1_t *out);

const char *j1939dec_version(void);

#endif
