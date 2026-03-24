/**
 * @file machine_test.c
 * @brief Test service for child PVM host calls (indices 8-13, refine only).
 *
 * Payload protocol (payload[0] = command):
 *
 *   0x01  CREATE_INVALID     – machine_create with garbage bytes → HOST_HUH
 *   0x02  CREATE_AND_EXPUNGE – payload: [0x02][child .pvm bytes...]
 *                               create child, verify ID > 0, expunge it
 *                               returns: [machine_id as u8]
 *   0x03  ERROR_WHO          – peek/poke/pages/expunge on non-existent ID 999
 *                               returns: 4 result bytes (each should be HOST_WHO)
 *   0x04  POKE_PEEK_ROUNDTRIP– payload: [0x04][child .pvm bytes...]
 *                               create, pages(writable), poke data, peek it back
 *                               returns: the 8 bytes read back via peek
 *   0x05  INVOKE_HALT        – payload: [0x05][child .pvm bytes...]
 *                               create, pages, invoke with gas, check exit status
 *                               returns: [exit_status as u8]
 *
 *   other / empty            – returns [0xFF]
 *
 * Build:
 *   uv run compile examples/c/machine_test.c -o build/machine_test.pvm
 */

#include "jam_sdk.c"

#define PAGE_START  16     /* first usable page in child memory */
#define PAGE_SIZE   4096
#define CHILD_ADDR  (PAGE_START * PAGE_SIZE)   /* 0x10000 = 65536 */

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
    LOG_UINT("machine_test: payload_len", payload_len);

    if (payload_len < 1) {
        LOG_WARN("machine_test: empty payload");
        return _err(0xFF);
    }

    uint8_t cmd = payload[0];

    /* ---- 0x01: create from garbage → HOST_HUH ---------------------- */
    if (cmd == 0x01) {
        LOG_INFO("machine_test 0x01: create_invalid");
        uint8_t garbage[] = { 0xDE, 0xAD, 0xBE, 0xEF };
        uint64_t r = machine_create(garbage, sizeof(garbage), 0);

        if (r == HOST_HUH) {
            LOG_INFO("machine_test 0x01: HOST_HUH as expected");
            _ret[0] = 0x01; /* success marker */
            return _ok(1);
        }
        LOG_WARN("machine_test 0x01: unexpected result");
        _ret[0] = 0x00;
        return _ok(1);
    }

    /* ---- 0x02: create valid + expunge ------------------------------ */
    if (cmd == 0x02) {
        LOG_INFO("machine_test 0x02: create_and_expunge");
        const uint8_t *pvm = payload + 1;
        uint64_t pvm_len = payload_len - 1;

        uint64_t mid = machine_create(pvm, pvm_len, 0);
        LOG_UINT("machine_test 0x02: machine_id", mid);

        if (mid == HOST_HUH) {
            LOG_WARN("machine_test 0x02: HOST_HUH, invalid program");
            return _err(0xFE);
        }

        /* Expunge */
        uint64_t er = machine_expunge(mid);
        LOG_UINT("machine_test 0x02: expunge result", er);

        _ret[0] = (uint8_t)mid;
        return _ok(1);
    }

    /* ---- 0x03: error_who on all child ops with bad ID --------------- */
    if (cmd == 0x03) {
        LOG_INFO("machine_test 0x03: error_who");
        uint64_t bad_id = 999;
        uint8_t dummy[8] = {0};

        uint64_t r_peek    = machine_peek(bad_id, dummy, 0, 8);
        uint64_t r_poke    = machine_poke(bad_id, 0, dummy, 8);
        uint64_t r_pages   = machine_pages(bad_id, PAGE_START, 1, PAGE_WRITE);
        uint64_t r_expunge = machine_expunge(bad_id);

        LOG_UINT("machine_test 0x03: peek",    r_peek);
        LOG_UINT("machine_test 0x03: poke",    r_poke);
        LOG_UINT("machine_test 0x03: pages",   r_pages);
        LOG_UINT("machine_test 0x03: expunge", r_expunge);

        /* encode: 1 byte each, 1=WHO, 0=not WHO */
        _ret[0] = (r_peek    == HOST_WHO) ? 1 : 0;
        _ret[1] = (r_poke    == HOST_WHO) ? 1 : 0;
        _ret[2] = (r_pages   == HOST_WHO) ? 1 : 0;
        _ret[3] = (r_expunge == HOST_WHO) ? 1 : 0;
        return _ok(4);
    }

    /* ---- 0x04: poke+peek roundtrip --------------------------------- */
    if (cmd == 0x04) {
        LOG_INFO("machine_test 0x04: poke_peek_roundtrip");
        const uint8_t *pvm = payload + 1;
        uint64_t pvm_len = payload_len - 1;

        /* Create child */
        uint64_t mid = machine_create(pvm, pvm_len, 0);
        if (mid == HOST_HUH) {
            LOG_WARN("machine_test 0x04: HOST_HUH");
            return _err(0xFE);
        }
        LOG_UINT("machine_test 0x04: machine_id", mid);

        /* Make page 16 writable in child */
        uint64_t pr = machine_pages(mid, PAGE_START, 1, PAGE_WRITE);
        LOG_UINT("machine_test 0x04: pages result", pr);

        /* Poke 8 bytes into child at CHILD_ADDR */
        uint8_t poke_data[8] = { 0xCA, 0xFE, 0xBA, 0xBE, 0xDE, 0xAD, 0xF0, 0x0D };
        uint64_t pk = machine_poke(mid, CHILD_ADDR, poke_data, 8);
        LOG_UINT("machine_test 0x04: poke result", pk);

        /* Peek 8 bytes back from child at same address */
        uint8_t peek_buf[8] = {0};
        uint64_t pe = machine_peek(mid, peek_buf, CHILD_ADDR, 8);
        LOG_UINT("machine_test 0x04: peek result", pe);

        /* Expunge */
        machine_expunge(mid);

        /* Return the peeked data */
        for (int i = 0; i < 8; i++) _ret[i] = peek_buf[i];
        return _ok(8);
    }

    /* ---- 0x05: invoke child with gas → check exit status ----------- */
    if (cmd == 0x05) {
        LOG_INFO("machine_test 0x05: invoke_halt");
        const uint8_t *pvm = payload + 1;
        uint64_t pvm_len = payload_len - 1;

        /* Create child */
        uint64_t mid = machine_create(pvm, pvm_len, 0);
        if (mid == HOST_HUH) {
            LOG_WARN("machine_test 0x05: HOST_HUH");
            return _err(0xFE);
        }
        LOG_UINT("machine_test 0x05: machine_id", mid);

        /* Make pages writable for child stack/heap */
        machine_pages(mid, PAGE_START, 4, PAGE_WRITE);

        /* Prepare invoke register block: 112 bytes = gas(8) + 13 regs(8 each) */
        uint8_t regs[112];
        for (int i = 0; i < 112; i++) regs[i] = 0;

        /* Set gas = 1000 (first 8 bytes, little-endian) */
        uint64_t child_gas = 1000;
        for (int i = 0; i < 8; i++) regs[i] = (uint8_t)(child_gas >> (i * 8));

        /* Invoke */
        uint64_t status = machine_invoke(mid, regs);
        LOG_UINT("machine_test 0x05: invoke status", status);

        /* Read remaining gas from regs[0..7] after invoke */
        uint64_t remaining_gas = 0;
        for (int i = 0; i < 8; i++) remaining_gas |= ((uint64_t)regs[i]) << (i * 8);
        LOG_UINT("machine_test 0x05: remaining_gas", remaining_gas);

        /* Expunge */
        machine_expunge(mid);

        /* Return exit status */
        _ret[0] = (uint8_t)status;
        return _ok(1);
    }

    /* ---- unknown command -------------------------------------------- */
    LOG_WARN("machine_test: unknown command");
    return _err(0xFF);
}

void jam_hook_accumulate(uint32_t timeslot, uint32_t service_id, uint64_t num_inputs) {
}

void jam_hook_on_transfer(uint32_t sender, uint32_t receiver,
                          uint64_t amount, const uint8_t *memo, uint64_t memo_len) {
}
