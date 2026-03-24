/**
 * @file fetch_test.c
 * @brief Test service for the fetch host call (index 1).
 *
 * Payload protocol (payload[0] = command):
 *   0x01  FETCH_ENTROPY        – return 32-byte entropy hash
 *   0x02  FETCH_CONSTANTS      – return 134-byte jam_constants_t struct
 *   0x03  FETCH_ITEM_PAYLOAD   – echo back this item's own payload via fetch
 *   0x04  FETCH_TRACE          – return auth trace bytes (up to 256 bytes)
 *   0x05  FETCH_AUTHORIZER     – return authorizer bytes (up to 256 bytes)
 *   0x06  FETCH_AUTHORIZATION  – return authorization bytes (up to 256 bytes)
 *   0x07  FETCH_CONTEXT        – return refine context bytes (up to 256 bytes)
 *   other / empty              – return single 0xFF error byte
 *
 * Build:
 *   uv run ajanta compile examples/c/fetch_test.c -o build/fetch_test.pvm
 */

#include "jam_sdk.c"

/* ------------------------------------------------------------------ */
/*  Static result buffer                                               */
/* ------------------------------------------------------------------ */

static uint8_t _ret[256];

static jam_refine_result_t _ok(uint64_t len) {
    return (jam_refine_result_t){ (uint64_t)_ret, len };
}

static jam_refine_result_t _err(uint8_t code) {
    _ret[0] = code;
    return (jam_refine_result_t){ (uint64_t)_ret, 1 };
}

/* ------------------------------------------------------------------ */
/*  Refine entry point                                                 */
/* ------------------------------------------------------------------ */

jam_refine_result_t jam_hook_refine(
    uint32_t item_index,
    uint32_t service_id,
    const uint8_t *payload,
    uint64_t payload_len,
    const uint8_t *work_package_hash
) {

    LOG_UINT("item_index", item_index);
    LOG_UINT("service_id", service_id);
    LOG_UINT("payload_len", payload_len);
    LOG_UINT("work_package_hash", work_package_hash[0]); // log first byte of hash for brevity

    if (payload_len == 0) {
        return _err(0xFF);
    }

    uint8_t cmd = payload[0];

    /* ---- 0x01: entropy ------------------------------------------- */
    if (cmd == 0x01) {
        uint64_t len = fetch_entropy(_ret);
        if (len == HOST_NONE) {
            LOG_WARN("fetch_entropy: HOST_NONE");
            return _err(0xFE);
        }
        LOG_INFO("fetch_entropy: ok");
        LOG_HEX("entropy", _ret, 32);
        return _ok(32);
    }

    /* ---- 0x02: constants ----------------------------------------- */
    if (cmd == 0x02) {
        jam_constants_t *c = (jam_constants_t *)_ret;
        uint64_t len = fetch_constants(c);
        if (len == HOST_NONE) {
            LOG_WARN("fetch_constants: HOST_NONE");
            return _err(0xFE);
        }
        LOG_UINT("constants: core_count",    c->c);
        LOG_UINT("constants: epoch_length",  c->e);
        LOG_UINT("constants: refine_gas",    c->g_r);
        LOG_UINT("constants: validators",    c->v);
        LOG_UINT("constants: memo_size",     c->w_t);
        LOG_INFO("fetch_constants: ok");
        return _ok(JAM_CONSTANTS_SIZE);
    }

    /* ---- 0x03: item payload (echo via fetch) ---------------------- */
    if (cmd == 0x03) {
        uint64_t len = fetch_item_payload(item_index, _ret, sizeof(_ret));
        if (len == HOST_NONE) {
            LOG_WARN("fetch_item_payload: HOST_NONE");
            return _err(0xFE);
        }
        uint64_t write_len = len < sizeof(_ret) ? len : sizeof(_ret);
        LOG_UINT("fetch_item_payload: total_len", len);
        return _ok(write_len);
    }

    /* ---- 0x04: auth trace ---------------------------------------- */
    if (cmd == 0x04) {
        uint64_t len = fetch_trace(_ret, sizeof(_ret));
        if (len == HOST_NONE) {
            LOG_WARN("fetch_trace: HOST_NONE");
            return _err(0xFE);
        }
        uint64_t write_len = len < sizeof(_ret) ? len : sizeof(_ret);
        LOG_UINT("fetch_trace: total_len", len);
        return _ok(write_len);
    }

    /* ---- 0x05: authorizer ---------------------------------------- */
    if (cmd == 0x05) {
        uint64_t len = fetch_authorizer(_ret, sizeof(_ret));
        if (len == HOST_NONE) {
            LOG_WARN("fetch_authorizer: HOST_NONE");
            return _err(0xFE);
        }
        uint64_t write_len = len < sizeof(_ret) ? len : sizeof(_ret);
        LOG_UINT("fetch_authorizer: total_len", len);
        return _ok(write_len);
    }

    /* ---- 0x06: authorization ------------------------------------- */
    if (cmd == 0x06) {
        uint64_t len = fetch_authorization(_ret, sizeof(_ret));
        if (len == HOST_NONE) {
            LOG_WARN("fetch_authorization: HOST_NONE");
            return _err(0xFE);
        }
        uint64_t write_len = len < sizeof(_ret) ? len : sizeof(_ret);
        LOG_UINT("fetch_authorization: total_len", len);
        return _ok(write_len);
    }

    /* ---- 0x07: refine context ------------------------------------ */
    if (cmd == 0x07) {
        uint64_t len = fetch_context(_ret, sizeof(_ret));
        if (len == HOST_NONE) {
            LOG_WARN("fetch_context: HOST_NONE");
            return _err(0xFE);
        }
        uint64_t write_len = len < sizeof(_ret) ? len : sizeof(_ret);
        LOG_UINT("fetch_context: total_len", len);
        return _ok(write_len);
    }

    /* ---- unknown command ----------------------------------------- */
    return _err(0xFF);
}

void jam_hook_accumulate(uint32_t timeslot, uint32_t service_id, uint64_t num_inputs) {}


void jam_hook_on_transfer(uint32_t sender, uint32_t receiver,
                          uint64_t amount, const uint8_t *memo, uint64_t memo_len) {                  }