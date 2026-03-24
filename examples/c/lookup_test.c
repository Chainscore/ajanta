/**
 * @file lookup_test.c
 * @brief Test service for the lookup host call (index 2).
 *
 * The lookup host call reads a *preimage* stored in a service account's
 * preimage store.  The key is a 32-byte hash; the value is the raw blob
 * that was stored under that hash.
 *
 * Payload protocol (payload[0] = command):
 *   0x01  LOOKUP_SELF          – lookup own service preimage by hash
 *                                payload: [0x01][32-byte hash]
 *                                returns: preimage bytes, or [0xFE] if not found
 *
 *   0x02  LOOKUP_HOST_NONE     – same but passes (uint64_t)-1 as service_id
 *                                (means "self" per spec, must return same result)
 *                                payload: [0x02][32-byte hash]
 *
 *   0x03  LOOKUP_WITH_OFFSET   – lookup with out_offset=4 (skip first 4 bytes)
 *                                payload: [0x03][32-byte hash]
 *                                returns: preimage bytes starting at byte 4
 *
 *   0x04  LOOKUP_WRONG_SERVICE – lookup a service id that does not exist (id=9999)
 *                                payload: [0x04][32-byte hash]
 *                                returns: [0xFE] (HOST_NONE expected)
 *
 *   other / payload too short  – returns [0xFF] error byte
 *
 * Build:
 *   ajanta build examples/c/lookup_test.c -o lookup_test.pvm
 */

#include "jam_sdk.c"

#define OUT_BUF_SIZE 512
#define HASH_SIZE    32
#define HOST_NONE_U64 ((uint64_t)-1)

static uint8_t _ret[OUT_BUF_SIZE];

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
    LOG_UINT("lookup_test: item_index",  item_index);
    LOG_UINT("lookup_test: service_id",  service_id);
    LOG_UINT("lookup_test: payload_len", payload_len);

    /* Need at least cmd(1) + hash(32) = 33 bytes for all commands */
    if (payload_len < 1) {
        LOG_WARN("lookup_test: payload too short");
        return _err(0xFF);
    }

    uint8_t cmd = payload[0];

    /* ---- 0x01: lookup self by hash --------------------------------- */
    if (cmd == 0x01) {
        if (payload_len < 1 + HASH_SIZE) {
            LOG_WARN("lookup_test 0x01: payload too short for hash");
            return _err(0xFF);
        }
        const uint8_t *hash = payload + 1;
        LOG_HEX("lookup_test 0x01: hash", hash, HASH_SIZE);

        uint64_t result = lookup(service_id, hash, _ret, 0, OUT_BUF_SIZE);

        if (result == HOST_NONE) {
            LOG_WARN("lookup_test 0x01: HOST_NONE (preimage not found)");
            return _err(0xFE);
        }
        LOG_UINT("lookup_test 0x01: preimage total_len", result);
        uint64_t written = result < OUT_BUF_SIZE ? result : OUT_BUF_SIZE;
        return _ok(written);
    }

    /* ---- 0x02: lookup using HOST_NONE service id (self) ------------ */
    if (cmd == 0x02) {
        if (payload_len < 1 + HASH_SIZE) {
            LOG_WARN("lookup_test 0x02: payload too short for hash");
            return _err(0xFF);
        }
        const uint8_t *hash = payload + 1;
        LOG_HEX("lookup_test 0x02: hash", hash, HASH_SIZE);

        uint64_t result = lookup(HOST_NONE_U64, hash, _ret, 0, OUT_BUF_SIZE);

        if (result == HOST_NONE) {
            LOG_WARN("lookup_test 0x02: HOST_NONE returned");
            return _err(0xFE);
        }
        LOG_UINT("lookup_test 0x02: preimage total_len", result);
        uint64_t written = result < OUT_BUF_SIZE ? result : OUT_BUF_SIZE;
        return _ok(written);
    }

    /* ---- 0x03: lookup with out_offset=4 (skip first 4 bytes) ------- */
    if (cmd == 0x03) {
        if (payload_len < 1 + HASH_SIZE) {
            LOG_WARN("lookup_test 0x03: payload too short for hash");
            return _err(0xFF);
        }
        const uint8_t *hash = payload + 1;
        LOG_HEX("lookup_test 0x03: hash", hash, HASH_SIZE);

        uint64_t result = lookup(service_id, hash, _ret, 4, OUT_BUF_SIZE);

        if (result == HOST_NONE) {
            LOG_WARN("lookup_test 0x03: HOST_NONE returned");
            return _err(0xFE);
        }
        LOG_UINT("lookup_test 0x03: preimage total_len", result);
        uint64_t actual_in_buf = (result > 4) ? (result - 4) : 0;
        uint64_t written = actual_in_buf < OUT_BUF_SIZE ? actual_in_buf : OUT_BUF_SIZE;
        return _ok(written);
    }

    /* ---- 0x04: lookup non-existent service ------------------------- */
    if (cmd == 0x04) {
        if (payload_len < 1 + HASH_SIZE) {
            LOG_WARN("lookup_test 0x04: payload too short for hash");
            return _err(0xFF);
        }
        const uint8_t *hash = payload + 1;
        uint64_t result = lookup(9999, hash, _ret, 0, OUT_BUF_SIZE);

        if (result == HOST_NONE) {
            LOG_INFO("lookup_test 0x04: HOST_NONE as expected");
            return _err(0xFE);
        }
        /* Should not reach here */
        LOG_WARN("lookup_test 0x04: unexpected result");
        return _ok(1);
    }

    /* ---- unknown command ------------------------------------------- */
    LOG_WARN("lookup_test: unknown command");
    return _err(0xFF);
}

void jam_hook_accumulate(uint32_t timeslot, uint32_t service_id, uint64_t num_inputs) {
    // acuumulate hook can be left empty for this test since we're only testing lookup
}

void jam_hook_on_transfer(uint32_t sender, uint32_t receiver,
                          uint64_t amount, const uint8_t *memo, uint64_t memo_len) {
    //  on_transfer hook can be left empty for this test since we're only testing lookup
                          }