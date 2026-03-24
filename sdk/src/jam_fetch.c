/**
 * @file jam_fetch.c
 * @brief JAM Fetch Host Call (index 1) - typed helper implementations
 */

#include "jam_fetch.h"
#include "jam_pvm.h"

uint64_t fetch_constants(jam_constants_t *out) {
    return fetch(out, 0, JAM_CONSTANTS_SIZE, FETCH_CONSTANTS, 0, 0);
}

uint64_t fetch_entropy(uint8_t out[32]) {
    return fetch(out, 0, 32, FETCH_ENTROPY, 0, 0);
}

uint64_t fetch_trace(void *out, uint64_t out_len) {
    return fetch(out, 0, out_len, FETCH_TRACE, 0, 0);
}

uint64_t fetch_extrinsic(uint64_t set_index, uint64_t item_index,
                         void *out, uint64_t out_len) {
    return fetch(out, 0, out_len, FETCH_EXTRINSIC, set_index, item_index);
}

uint64_t fetch_item_extrinsic(uint64_t item_index, void *out, uint64_t out_len) {
    return fetch(out, 0, out_len, FETCH_ITEM_EXTRINSIC, item_index, 0);
}

uint64_t fetch_import_seg(uint64_t set_index, uint64_t seg_index,
                          void *out, uint64_t out_len) {
    return fetch(out, 0, out_len, FETCH_IMPORT_SEG, set_index, seg_index);
}

uint64_t fetch_item_import_seg(uint64_t seg_index, void *out, uint64_t out_len) {
    return fetch(out, 0, out_len, FETCH_ITEM_IMPORT_SEG, seg_index, 0);
}

uint64_t fetch_package(void *out, uint64_t out_len) {
    return fetch(out, 0, out_len, FETCH_PACKAGE, 0, 0);
}

uint64_t fetch_authorizer(void *out, uint64_t out_len) {
    return fetch(out, 0, out_len, FETCH_AUTHORIZER, 0, 0);
}

uint64_t fetch_authorization(void *out, uint64_t out_len) {
    return fetch(out, 0, out_len, FETCH_AUTHORIZATION, 0, 0);
}

uint64_t fetch_context(void *out, uint64_t out_len) {
    return fetch(out, 0, out_len, FETCH_CONTEXT, 0, 0);
}

uint64_t fetch_all_items(void *out, uint64_t out_len) {
    return fetch(out, 0, out_len, FETCH_ALL_ITEMS, 0, 0);
}

uint64_t fetch_item_summary(uint64_t item_index, void *out, uint64_t out_len) {
    return fetch(out, 0, out_len, FETCH_ITEM_SUMMARY, item_index, 0);
}

uint64_t fetch_item_payload(uint64_t item_index, void *out, uint64_t out_len) {
    return fetch(out, 0, out_len, FETCH_ITEM_PAYLOAD, item_index, 0);
}