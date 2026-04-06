// Runtime stubs for JAM PVM
#include <stdint.h>
#include <stddef.h>
#include "../src/polkavm_guest.h"
#include "../src/jam_pvm.h"


POLKAVM_IMPORT_WITH_INDEX(0, uint64_t, _gas);
uint64_t gas(void) { return _gas(); }

// ----- index 1: fetch ----
// r7=out_ptr  r8=offset  r9=out_len  r10=fetch_type  r11=aux1  r12=aux2
POLKAVM_IMPORT_WITH_INDEX(1, uint64_t, _fetch, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);             // This macro tells the PVM: "when I call _fetch, trigger ecalli 1"
uint64_t fetch(void *out, uint64_t offset, uint64_t out_len, uint64_t fetch_type, uint64_t aux1, uint64_t aux2) {       // This wrapper casts pointers to uint64_t (because registers are 64-bit numbers)
    return _fetch((uint64_t)out, offset, out_len, fetch_type, aux1, aux2);
}

// ----- index 2: lookup ----
// r7=service_id  r8=hash_ptr  r9=out_ptr  r10=out_offset  r11=out_len
POLKAVM_IMPORT_WITH_INDEX(2, uint64_t, _lookup, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
uint64_t lookup(uint64_t service_id, const void* hash, void* out, uint64_t out_offset, uint64_t out_len) {
    return _lookup(service_id, (uint64_t)hash, (uint64_t)out, out_offset, out_len);
}

// index 3: get_storage
POLKAVM_IMPORT_WITH_INDEX(3, uint64_t, _get_storage, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
uint64_t get_storage(uint64_t service_id, const void* key, uint64_t key_len, void* out, uint64_t out_offset, uint64_t out_len) {
    return _get_storage(service_id, (uint64_t)key, key_len, (uint64_t)out, out_offset, out_len);
}

// index 4: set_storage
POLKAVM_IMPORT_WITH_INDEX(4, uint64_t, _set_storage, uint64_t, uint64_t, uint64_t, uint64_t);
uint64_t set_storage(const void* key, uint64_t key_len, const void* value, uint64_t value_len) {
    return _set_storage((uint64_t)key, key_len, (uint64_t)value, value_len);
}

// ----- index 5: info ----
// r7=service_id  r8=out_ptr  r9=out_offset  r10=out_len
POLKAVM_IMPORT_WITH_INDEX(5, uint64_t, _info, uint64_t, uint64_t, uint64_t, uint64_t);
uint64_t info(uint64_t service_id, void* out, uint64_t out_offset, uint64_t out_len) {
    return _info(service_id, (uint64_t)out, out_offset, out_len);
}

// ----- index 6: historical_lookup (refine only) ----
// r7=service_id  r8=hash_ptr  r9=output_ptr(0=probe)  r10=out_offset  r11=out_len(0=rest)
POLKAVM_IMPORT_WITH_INDEX(6, uint64_t, _historical_lookup, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
uint64_t historical_lookup(uint64_t service_id, const void* hash, void* out, uint64_t out_offset, uint64_t out_len) {
    return _historical_lookup(service_id, (uint64_t)hash, (uint64_t)out, out_offset, out_len);
}

// ----- index 7: export ----
// r7=data_ptr  r8=data_len
POLKAVM_IMPORT_WITH_INDEX(7, uint64_t, _export, uint64_t, uint64_t);
uint64_t export_segment(const void* data, uint64_t data_len) {
    return _export((uint64_t)data, data_len);
}

// ----- index 8: machine (create child PVM) ----
// r7=program_ptr  r8=program_len  r9=initial_pc
POLKAVM_IMPORT_WITH_INDEX(8, uint64_t, _machine_create, uint64_t, uint64_t, uint64_t);
uint64_t machine_create(const void* program, uint64_t program_len, uint64_t initial_pc) {
    return _machine_create((uint64_t)program, program_len, initial_pc);
}

// ----- index 9: peek (read from child memory into parent) ----
// r7=machine_id  r8=dest_ptr(parent)  r9=src_addr(child)  r10=length
POLKAVM_IMPORT_WITH_INDEX(9, uint64_t, _machine_peek, uint64_t, uint64_t, uint64_t, uint64_t);
uint64_t machine_peek(uint64_t machine_id, void* dest, uint64_t src_addr, uint64_t length) {
    return _machine_peek(machine_id, (uint64_t)dest, src_addr, length);
}

// ----- index 10: poke (write from parent memory into child) ----
// r7=machine_id  r8=dest_addr(child)  r9=src_ptr(parent)  r10=length
POLKAVM_IMPORT_WITH_INDEX(10, uint64_t, _machine_poke, uint64_t, uint64_t, uint64_t, uint64_t);
uint64_t machine_poke(uint64_t machine_id, uint64_t dest_addr, const void* src, uint64_t length) {
    return _machine_poke(machine_id, dest_addr, (uint64_t)src, length);
}

// ----- index 11: pages (manage child memory page permissions) ----
// r7=machine_id  r8=start_page  r9=num_pages  r10=access_mode
// access_mode: 0=void+zero, 1=read+zero, 2=write+zero, 3=read+keep, 4=write+keep
POLKAVM_IMPORT_WITH_INDEX(11, uint64_t, _machine_pages, uint64_t, uint64_t, uint64_t, uint64_t);
uint64_t machine_pages(uint64_t machine_id, uint64_t start_page, uint64_t num_pages, uint64_t access_mode) {
    return _machine_pages(machine_id, start_page, num_pages, access_mode);
}

// ----- index 12: invoke (run child PVM) ----
// r7=machine_id  r8=regs_ptr (112 bytes: gas(8) + 13 registers(8 each))
// On return, the 112 bytes at regs_ptr are overwritten with the child's final gas+registers.
// r7 = exit status (HALT=0, PANIC=1, PAGE_FAULT=2, HOST=3, OUT_OF_GAS=4)
// r8 = host call number (if status=HOST) or page fault address (if status=PAGE_FAULT)
POLKAVM_IMPORT_WITH_INDEX(12, uint64_t, _machine_invoke, uint64_t, uint64_t);
uint64_t machine_invoke(uint64_t machine_id, void* regs) {
    return _machine_invoke(machine_id, (uint64_t)regs);
}


// ----- index 13: expunge (destroy child PVM) ----
// r7=machine_id
POLKAVM_IMPORT_WITH_INDEX(13, uint64_t, _machine_expunge, uint64_t);
uint64_t machine_expunge(uint64_t machine_id) {
    return _machine_expunge(machine_id);
}


// ----- index 14: bless (accumulate only) ----
// r7=manager_service  r8=assign_services_ptr  r9=validator_service
// r10=gas_pairs_ptr   r11=pair_count
POLKAVM_IMPORT_WITH_INDEX(14, uint64_t, _bless, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
uint64_t bless(
    uint64_t manager_service,
    const uint32_t* assign_services,
    uint64_t validator_service,
    const jam_bless_pair_t* gas_pairs,
    uint64_t pair_count
) {
    return _bless(manager_service, (uint64_t)assign_services, validator_service, (uint64_t)gas_pairs, pair_count);
}


POLKAVM_IMPORT_WITH_INDEX(100, void, _log, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
void log_raw(uint64_t level, const void* target, uint64_t target_len, const void* message, uint64_t message_len) {
    _log(level, (uint64_t)target, target_len, (uint64_t)message, message_len);
}

// Helper to get string length
static uint64_t _strlen(const char* s) {
    uint64_t len = 0;
    while (s[len]) len++;
    return len;
}

// Simple log - just message with info level
void log_msg(const char* message) {
    _log(2, 0, 0, (uint64_t)message, _strlen(message));
}

// Log with level
void log_msg_level(uint64_t level, const char* message) {
    _log(level, 0, 0, (uint64_t)message, _strlen(message));
}

// Entry point stub
void _start(void) {
    // This should never be called in PVM context
    while (1) {}
} 
