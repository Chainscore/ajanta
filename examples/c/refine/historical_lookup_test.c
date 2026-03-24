/**
 * @file historical_lookup_test.c
 * @brief Test service for historical_lookup host call (index 6, refine only).
 *
 * historical_lookup reads a preimage pinned to the work package's
 * lookup_anchor_slot timeslot, ensuring deterministic results.
 *
 * Special features vs plain lookup (index 2):
 *   - Size probe:  output_ptr = 0 → just return total length, don't write
 *   - Rest-of-blob: out_len = 0 → return everything from out_offset onward
 *
 * Payload protocol (payload[0] = command, followed by 32-byte hash):
 *   0x01  LOOKUP_SELF       – historical_lookup(self, hash, buf, 0, 512)
 *                              returns: preimage bytes, or [0xFE] if not found
 *
 *   0x02  LOOKUP_HOST_NONE  – historical_lookup(HOST_NONE, hash, buf, 0, 512)
 *                              HOST_NONE = (uint64_t)-1 = self
 *
 *   0x03  SIZE_PROBE        – historical_lookup(self, hash, NULL, 0, 0)
 *                              returns: 8-byte LE total length
 *
 *   0x04  WITH_OFFSET       – historical_lookup(self, hash, buf, 4, 512)
 *                              returns: preimage bytes starting at byte 4
 *
 *   0x05  REST_OF_BLOB      – historical_lookup(self, hash, buf, 4, 0)
 *                              out_len=0 means "rest from offset 4"
 *
 *   0x06  WRONG_SERVICE     – historical_lookup(9999, hash, buf, 0, 512)
 *                              returns: [0xFE] (HOST_NONE expected)
 *
 *   other / empty           – returns [0xFF]
 *
 * Build:
 *   uv run compile examples/c/historical_lookup_test.c -o build/historical_lookup_test.pvm
 */

#include "jam_sdk.c"

#define OUT_BUF_SIZE  512
#define HASH_SIZE     32
#define HOST_NONE_U64 ((uint64_t)-1)

static uint8_t _ret[OUT_BUF_SIZE];

static jam_refine_result_t _ok(uint64_t len) {
    return (jam_refine_result_t){ (uint64_t)_ret, len };
}

static jam_refine_result_t _err(uint8_t code) {
    _ret[0] = code;
    return (jam_refine_result_t){ (uint64_t)_ret, 1 };
}

static void put_u64_le(uint8_t *buf, uint64_t val) {
    for (int i = 0; i < 8; i++) buf[i] = (uint8_t)(val >> (i * 8));
}

jam_refine_result_t jam_hook_refine(
    uint32_t item_index,
    uint32_t service_id,
    const uint8_t *payload,
    uint64_t payload_len,
    const uint8_t *work_package_hash
) {
    LOG_UINT("hlookup_test: payload_len", payload_len);

    if (payload_len < 1) {
        LOG_WARN("hlookup_test: empty payload");
        return _err(0xFF);
    }

    uint8_t cmd = payload[0];

    /* All commands except size probe need at least cmd(1) + hash(32) = 33 bytes */
    if (cmd >= 0x01 && cmd <= 0x06 && payload_len < 1 + HASH_SIZE) {
        LOG_WARN("hlookup_test: payload too short for hash");
        return _err(0xFF);
    }

    const uint8_t *hash = payload + 1;

    /* ---- 0x01: lookup self ------------------------------------------ */
    if (cmd == 0x01) {
        LOG_INFO("hlookup_test 0x01: lookup_self");
        LOG_HEX("hlookup_test 0x01: hash", hash, HASH_SIZE);

        uint64_t r = historical_lookup(service_id, hash, _ret, 0, OUT_BUF_SIZE);

        if (r == HOST_NONE) {
            LOG_WARN("hlookup_test 0x01: HOST_NONE");
            return _err(0xFE);
        }
        LOG_UINT("hlookup_test 0x01: total_len", r);
        uint64_t written = r < OUT_BUF_SIZE ? r : OUT_BUF_SIZE;
        return _ok(written);
    }

    /* ---- 0x02: lookup via HOST_NONE (self alias) -------------------- */
    if (cmd == 0x02) {
        LOG_INFO("hlookup_test 0x02: lookup_host_none");

        uint64_t r = historical_lookup(HOST_NONE_U64, hash, _ret, 0, OUT_BUF_SIZE);

        if (r == HOST_NONE) {
            LOG_WARN("hlookup_test 0x02: HOST_NONE");
            return _err(0xFE);
        }
        LOG_UINT("hlookup_test 0x02: total_len", r);
        uint64_t written = r < OUT_BUF_SIZE ? r : OUT_BUF_SIZE;
        return _ok(written);
    }

    /* ---- 0x03: size probe (output_ptr = NULL) ----------------------- */
    if (cmd == 0x03) {
        LOG_INFO("hlookup_test 0x03: size_probe");

        /* Pass NULL (0) as output pointer — should just return length */
        uint64_t total_len = historical_lookup(service_id, hash, (void*)0, 0, 0);

        LOG_UINT("hlookup_test 0x03: probed total_len", total_len);

        if (total_len == HOST_NONE) {
            LOG_WARN("hlookup_test 0x03: HOST_NONE");
            return _err(0xFE);
        }

        /* Return the length as 8-byte LE */
        put_u64_le(_ret, total_len);
        return _ok(8);
    }

    /* ---- 0x04: lookup with offset=4 -------------------------------- */
    if (cmd == 0x04) {
        LOG_INFO("hlookup_test 0x04: with_offset");

        uint64_t r = historical_lookup(service_id, hash, _ret, 4, OUT_BUF_SIZE);

        if (r == HOST_NONE) {
            LOG_WARN("hlookup_test 0x04: HOST_NONE");
            return _err(0xFE);
        }
        LOG_UINT("hlookup_test 0x04: total_len", r);
        uint64_t available = (r > 4) ? (r - 4) : 0;
        uint64_t written = available < OUT_BUF_SIZE ? available : OUT_BUF_SIZE;
        return _ok(written);
    }

    /* ---- 0x05: rest of blob (out_len=0, offset=4) ------------------- */
    if (cmd == 0x05) {
        LOG_INFO("hlookup_test 0x05: rest_of_blob");

        uint64_t r = historical_lookup(service_id, hash, _ret, 4, 0);

        if (r == HOST_NONE) {
            LOG_WARN("hlookup_test 0x05: HOST_NONE");
            return _err(0xFE);
        }
        LOG_UINT("hlookup_test 0x05: total_len", r);
        uint64_t available = (r > 4) ? (r - 4) : 0;
        uint64_t written = available < OUT_BUF_SIZE ? available : OUT_BUF_SIZE;
        return _ok(written);
    }

    /* ---- 0x06: wrong service (9999) --------------------------------- */
    if (cmd == 0x06) {
        LOG_INFO("hlookup_test 0x06: wrong_service");

        uint64_t r = historical_lookup(9999, hash, _ret, 0, OUT_BUF_SIZE);

        if (r == HOST_NONE) {
            LOG_INFO("hlookup_test 0x06: HOST_NONE as expected");
            return _err(0xFE);
        }
        LOG_WARN("hlookup_test 0x06: unexpected result");
        return _ok(1);
    }

    /* ---- unknown command -------------------------------------------- */
    LOG_WARN("hlookup_test: unknown command");
    return _err(0xFF);
}
