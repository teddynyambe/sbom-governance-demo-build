/* libj1939dec: decodes SAE J1939 messages from raw CAN frames.
 *
 * Only EEC1 (PGN 61444) is decoded. Layout of its 8 data bytes, as used here:
 *   byte 2      SPN 512  driver's demand engine percent torque   1 %/bit, offset -125
 *   byte 3      SPN 513  actual engine percent torque            1 %/bit, offset -125
 *   bytes 4-5   SPN 190  engine speed, little endian             0.125 rpm/bit
 */
#include "j1939dec.h"

#ifndef VERSION
#define VERSION "unknown"
#endif

uint32_t j1939_pgn(uint32_t can_id) {
    uint32_t data_page = (can_id >> 24) & 0x03; /* extended data page and data page bits */
    uint32_t pdu_format = (can_id >> 16) & 0xFF;
    uint32_t pdu_specific = (can_id >> 8) & 0xFF;
    if (pdu_format < 240) /* PDU1: the specific byte is a destination address, not part of the PGN */
        return (data_page << 16) | (pdu_format << 8);
    return (data_page << 16) | (pdu_format << 8) | pdu_specific;
}

int j1939_source(uint32_t can_id) {
    return (int)(can_id & 0xFF);
}

/* One-byte percent torque: 0-250 are values, 251-255 mean error or not available. */
static int percent(uint8_t raw, int *value) {
    if (raw > 250)
        return 0;
    *value = (int)raw - 125;
    return 1;
}

int j1939_decode_eec1(uint32_t can_id, const uint8_t *data, size_t len, j1939_eec1_t *out) {
    if (j1939_pgn(can_id) != J1939_PGN_EEC1 || len < 5 || !data || !out)
        return -1;
    out->source_address = j1939_source(can_id);
    out->driver_demand_pct = 0;
    out->actual_torque_pct = 0;
    out->demand_valid = percent(data[1], &out->driver_demand_pct);
    out->torque_valid = percent(data[2], &out->actual_torque_pct);
    uint32_t raw = (uint32_t)data[3] | ((uint32_t)data[4] << 8);
    out->speed_valid = raw <= 0xFAFF; /* 0xFB00 and above: error or not available */
    out->engine_speed_rpm = out->speed_valid ? raw * 0.125 : 0.0;
    return 0;
}

const char *j1939dec_version(void) {
    return VERSION;
}
