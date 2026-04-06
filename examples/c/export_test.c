/**
 * @file export_test.c
 * @brief Test service for the export host call (index 7, refine only).
 *
 * Payload protocol (payload[0] = command):
 *
 *   0x01  EXPORT_SMALL      - export payload[1..] as a segment
 *                              returns: segment index as u32 LE
 *   0x02  EXPORT_EXACT      - export payload[1..] (caller sends exactly 4104 bytes)
 *                              returns: segment index as u32 LE
 *   0x03  EXPORT_MULTIPLE   - export 3 hardcoded segments
 *                              returns: 3 x u32 LE segment indices (12 bytes)
 *   0x04  EXPORT_EMPTY      - export zero-length data
 *                              returns: segment index as u32 LE
 *
 *   other / empty           - returns [0xFF]
 *
 * Build:
 *   ajanta-build-tool build examples/c/refine/export_test.c -o build/export_test.pvm
 */

#include "jam_sdk.c"

static uint8_t _ret[512];

static jam_refine_result_t _ok(uint64_t len) {
    return (jam_refine_result_t){ (uint64_t)_ret, len };
}

static jam_refine_result_t _err(uint8_t code) {
    _ret[0] = code;
    return (jam_refine_result_t){ (uint64_t)_ret, 1 };
}

jam_refine_result_t jam_hook_refine(
    uint32_t item_index,
    uint32_t service_id,
    const uint8_t *payload,
    uint64_t payload_len,
    const uint8_t *work_package_hash
) {
    LOG_UINT("export_test: item_index", item_index);
    LOG_UINT("export_test: service_id", service_id);
    LOG_UINT("export_test: payload_len", payload_len);

    if (payload_len < 1) {
        LOG_WARN("export_test: empty payload");
        return _err(0xFF);
    }

    uint8_t cmd = payload[0];

    /* ---- 0x01: export small data ------------------------------------ */
    if (cmd == 0x01) {
        const uint8_t *data = payload + 1;
        uint64_t data_len = payload_len - 1;
        LOG_UINT("export_test 0x01: data_len", data_len);

        uint64_t idx = export_segment(data, data_len);
        if (host_is_error(idx)) {
            LOG_WARN("export_test 0x01: export failed");
            return _err(0xFE);
        }

        /* Return segment index as u32 LE */
        _ret[0] = (uint8_t)(idx);
        _ret[1] = (uint8_t)(idx >> 8);
        _ret[2] = (uint8_t)(idx >> 16);
        _ret[3] = (uint8_t)(idx >> 24);
        LOG_UINT("export_test 0x01: remaining_gas", gas());
        return _ok(4);
    }

    /* ---- 0x02: export exactly SEGMENT_SIZE bytes -------------------- */
    if (cmd == 0x02) {
        const uint8_t *data = payload + 1;
        uint64_t data_len = payload_len - 1;
        LOG_UINT("export_test 0x02: data_len", data_len);

        uint64_t idx = export_segment(data, data_len);
        if (host_is_error(idx)) {
            LOG_WARN("export_test 0x02: export failed");
            return _err(0xFE);
        }

        _ret[0] = (uint8_t)(idx);
        _ret[1] = (uint8_t)(idx >> 8);
        _ret[2] = (uint8_t)(idx >> 16);
        _ret[3] = (uint8_t)(idx >> 24);
        LOG_UINT("export_test 0x02: remaining_gas", gas());
        return _ok(4);
    }

    /* ---- 0x03: export 3 segments ------------------------------------ */
    if (cmd == 0x03) {
        static const uint8_t seg_a[] = "segment_A_data";
        static const uint8_t seg_b[] = "segment_B_data";
        static const uint8_t seg_c[] = "segment_C_data";

        uint64_t idx1 = export_segment(seg_a, 14);
        uint64_t idx2 = export_segment(seg_b, 14);
        uint64_t idx3 = export_segment(seg_c, 14);

        if (host_is_error(idx1) || host_is_error(idx2) || host_is_error(idx3)) {
            LOG_WARN("export_test 0x03: export failed");
            return _err(0xFE);
        }

        for (int i = 0; i < 4; i++) _ret[i]     = (uint8_t)(idx1 >> (i * 8));
        for (int i = 0; i < 4; i++) _ret[4 + i]  = (uint8_t)(idx2 >> (i * 8));
        for (int i = 0; i < 4; i++) _ret[8 + i]  = (uint8_t)(idx3 >> (i * 8));
        LOG_UINT("export_test 0x03: remaining_gas", gas());
        return _ok(12);

    }

    /* ---- 0x04: export zero-length data ------------------------------ */
    if (cmd == 0x04) {
        uint64_t idx = export_segment((const void*)0, 0);
        if (host_is_error(idx)) {
            LOG_WARN("export_test 0x04: export failed");
            return _err(0xFE);
        }
        _ret[0] = (uint8_t)(idx);
        _ret[1] = (uint8_t)(idx >> 8);
        _ret[2] = (uint8_t)(idx >> 16);
        _ret[3] = (uint8_t)(idx >> 24);
        LOG_UINT("export_test 0x04: remaining_gas", gas());
        return _ok(4);
    }

    /* ---- unknown command -------------------------------------------- */
    LOG_WARN("export_test: unknown command");
    return _err(0xFF);
}


void jam_hook_accumulate(uint32_t timeslot, uint32_t service_id, uint64_t num_inputs) {

}

void jam_hook_on_transfer(uint32_t sender, uint32_t receiver,
                          uint64_t amount, const uint8_t *memo, uint64_t memo_len) {

}

