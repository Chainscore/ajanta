/**
 * @file jam_fetch.h
 * @brief JAM Fetch Host Call (index 1) - typed helpers for reading work package data
 *
 * Register convention (set before the host call):
 *   w7  = output pointer
 *   w8  = offset into data (skip first N bytes)
 *   w9  = max bytes to write
 *   w10 = fetch_type (0-13)
 *   w11 = aux arg 1
 *   w12 = aux arg 2
 *
 * Return value (w7 after call):
 *   Total length of the requested data, or HOST_NONE if not available.
 */

#ifndef JAM_FETCH_H
#define JAM_FETCH_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* -------------------------------------------------------------------------
 * Fetch type constants
 * ---------------------------------------------------------------------- */

#define FETCH_CONSTANTS       0   /* All JAM protocol constants                  */
#define FETCH_ENTROPY         1   /* 32-byte entropy hash                        */
#define FETCH_TRACE           2   /* Authorization trace bytes                   */
#define FETCH_EXTRINSIC       3   /* Extrinsic [w11][w12]                        */
#define FETCH_ITEM_EXTRINSIC  4   /* Extrinsic for current item [item_idx][w11]  */
#define FETCH_IMPORT_SEG      5   /* Import segment [w11][w12]                   */
#define FETCH_ITEM_IMPORT_SEG 6   /* Import segment for current item [item][w11] */
#define FETCH_PACKAGE         7   /* Full work-package encoding                  */
#define FETCH_AUTHORIZER      8   /* Authorizer code_hash + params               */
#define FETCH_AUTHORIZATION   9   /* Authorization bytes                         */
#define FETCH_CONTEXT         10  /* Refine context encoding                     */
#define FETCH_ALL_ITEMS       11  /* Summaries of all work items                 */
#define FETCH_ITEM_SUMMARY    12  /* Summary of a single work item [w11]         */
#define FETCH_ITEM_PAYLOAD    13  /* Payload of a work item [w11]                */



#define JAM_CONSTANTS_SIZE 134

typedef struct {
    uint64_t b_i;  /* Additional minimum balance per service state item      */
    uint64_t b_l;  /* Additional minimum balance per octet of service state  */
    uint64_t b_s;  /* Basic minimum balance every service requires           */
    uint16_t c;    /* Total number of cores                                  */
    uint32_t d;    /* Timeslots after which unreferenced preimage is expunged */
    uint32_t e;    /* Epoch length in timeslots                              */
    uint64_t g_a;  /* Gas allocated for accumulation logic                   */
    uint64_t g_i;  /* Gas allocated for is-authorized logic                  */
    uint64_t g_r;  /* Gas allocated for refine logic                         */
    uint64_t g_t;  /* Total gas across all accumulation in a block           */
    uint16_t h;    /* Number of recent blocks kept in history                */
    uint16_t i;    /* Max work items per package                             */
    uint16_t j;    /* Max dependency items per work-report                   */
    uint16_t k;    /* Max tickets submitted per extrinsic                    */
    uint32_t l;    /* Max lookup anchor age in timeslots                     */
    uint16_t n;    /* Ticket entries per validator                           */
    uint16_t o;    /* Max items in the authorizations pool                   */
    uint16_t p;    /* Slot period in seconds                                 */
    uint16_t q;    /* Max items in the authorizations queue                  */
    uint16_t r;    /* Validator-core assignment rotation period (timeslots)  */
    uint16_t t;    /* Max extrinsics per work-package                        */
    uint16_t u;    /* Timeslots before unavailable work may be replaced      */
    uint16_t v;    /* Total validator count                                  */
    uint32_t w_a;  /* Max is-authorized code size in octets                  */
    uint32_t w_b;  /* Max encoded work-package size in octets                */
    uint32_t w_c;  /* Max service code size in octets                        */
    uint32_t w_e;  /* Basic erasure-coded piece size in octets               */
    uint32_t w_m;  /* Max imports per work-package                           */
    uint32_t w_p;  /* Erasure-coded pieces per segment                       */
    uint32_t w_r;  /* Max total unbounded blob size in a work-report (bytes) */
    uint32_t w_t;  /* Transfer memo size in octets                           */
    uint32_t w_x;  /* Max exports per work-package                           */
    uint32_t y;    /* Slots into epoch where ticket submission ends          */
} __attribute__((packed)) jam_constants_t;

/* -------------------------------------------------------------------------
 * Typed fetch helpers
 *
 * All functions return the TOTAL data length on success,
 * or HOST_NONE ((uint64_t)-1) when data is not available.
 * ---------------------------------------------------------------------- */

/** Fetch all JAM protocol constants (type 0). */
uint64_t fetch_constants(jam_constants_t *out);

/** Fetch the 32-byte entropy hash (type 1). */
uint64_t fetch_entropy(uint8_t out[32]);

/** Fetch authorization trace bytes (type 2). */
uint64_t fetch_trace(void *out, uint64_t out_len);

/** Fetch a specific extrinsic by set_index and item_index (type 3). */
uint64_t fetch_extrinsic(uint64_t set_index, uint64_t item_index,
                         void *out, uint64_t out_len);

/** Fetch an extrinsic for the current work item by index (type 4). */
uint64_t fetch_item_extrinsic(uint64_t item_index, void *out, uint64_t out_len);

/** Fetch an import segment by set_index and seg_index (type 5). */
uint64_t fetch_import_seg(uint64_t set_index, uint64_t seg_index,
                          void *out, uint64_t out_len);

/** Fetch an import segment for the current work item (type 6). */
uint64_t fetch_item_import_seg(uint64_t seg_index, void *out, uint64_t out_len);

/** Fetch the full encoded work package (type 7). */
uint64_t fetch_package(void *out, uint64_t out_len);

/** Fetch the authorizer: code_hash (32 bytes) + params (type 8). */
uint64_t fetch_authorizer(void *out, uint64_t out_len);

/** Fetch the authorization bytes (type 9). */
uint64_t fetch_authorization(void *out, uint64_t out_len);

/** Fetch the encoded refine context (type 10). */
uint64_t fetch_context(void *out, uint64_t out_len);

/** Fetch summaries of all work items in the package (type 11). */
uint64_t fetch_all_items(void *out, uint64_t out_len);

/** Fetch the summary of a single work item (type 12). */
uint64_t fetch_item_summary(uint64_t item_index, void *out, uint64_t out_len);

/** Fetch the payload of a work item (type 13). */
uint64_t fetch_item_payload(uint64_t item_index, void *out, uint64_t out_len);

#ifdef __cplusplus
}
#endif

#endif /* JAM_FETCH_H */