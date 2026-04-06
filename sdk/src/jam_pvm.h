#ifndef JAM_PVM_H
#define JAM_PVM_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// --- Host Result Constants ------------------------------------------------
// These are the standard return values from JAM host calls.
// Values are defined as per the JAM specification.

#define HOST_OK     ((uint64_t)0)       // Success
#define HOST_NONE   ((uint64_t)-1)      // Item does not exist / Not found
#define HOST_WHAT   ((uint64_t)-2)      // Invalid argument / Unknown item
#define HOST_OOB    ((uint64_t)-3)      // Out of bounds
#define HOST_WHO    ((uint64_t)-4)      // Unknown service / Invalid service ID
#define HOST_FULL   ((uint64_t)-5)      // Storage full / No space
#define HOST_CORE   ((uint64_t)-6)      // Core error
#define HOST_CASH   ((uint64_t)-7)      // Insufficient balance
#define HOST_LOW    ((uint64_t)-8)      // Insufficient gas
#define HOST_HUH    ((uint64_t)-9)      // General error / Invalid state

// Helper to check if a host result is an error
static inline int host_is_error(uint64_t result) {
    return result >= HOST_HUH;  // All error codes are negative (large positive when unsigned)
}

// Helper to check if result is OK (success or length value)
static inline int host_is_ok(uint64_t result) {
    return result < HOST_HUH;
}

// Get human-readable name for host result
static inline const char* host_result_name(uint64_t result) {
    switch (result) {
        case HOST_OK:   return "OK";
        case HOST_NONE: return "NONE (not found)";
        case HOST_WHAT: return "WHAT (invalid argument)";
        case HOST_OOB:  return "OOB (out of bounds)";
        case HOST_WHO:  return "WHO (unknown service)";
        case HOST_FULL: return "FULL (storage full)";
        case HOST_CORE: return "CORE (core error)";
        case HOST_CASH: return "CASH (insufficient balance)";
        case HOST_LOW:  return "LOW (insufficient gas)";
        case HOST_HUH:  return "HUH (general error)";
        default:        return NULL;  // Not an error code, probably a length
    }
}

// --- Types ----------------------------------------------------------------

// Item produced by workers that accumulate will process.
typedef struct {
    uint8_t package_hash[32];
    const uint8_t *output;
    size_t out_len;
    uint8_t ok; // 1 if refine succeeded, 0 otherwise
} AccumulateItem;

// --- Host-call stubs -------------------------------------------------------
// The JAM runtime implements these functions. The SDK only provides
// declarations so that user code can link.

// Index 0: Gas
uint64_t gas(void);

// Index 1: Fetch
uint64_t fetch(void *out, uint64_t offset, uint64_t out_len, uint64_t fetch_type, uint64_t aux1, uint64_t aux2);


// Index 2: Lookup (preimage lookup)
// Looks up a preimage stored in a service's account by its 32-byte hash.
// service_id: target service (use (uint64_t)-1 for self)
// hash:       pointer to 32 bytes in PVM memory — the preimage hash key
// out:        pointer to output buffer
// out_offset: skip first N bytes of the preimage
// out_len:    max bytes to write
// returns:    total preimage length, or HOST_NONE if not found
uint64_t lookup(uint64_t service_id, const void* hash, void* out, uint64_t out_offset, uint64_t out_len);


// Index 3: Read
uint64_t get_storage(uint64_t service_id, const void* key, uint64_t key_len, void* out, uint64_t out_offset, uint64_t out_len);

// Index 4: Write
uint64_t set_storage(const void* key, uint64_t key_len, const void* value, uint64_t value_len);

// Index 5: Info
// Get account metadata for a service.
// service_id: target service (use (uint64_t)-1 for self)
// out:        pointer to output buffer
// out_offset: skip first N bytes
// out_len:    max bytes to write
// returns:    total info length, or HOST_NONE if service not found
uint64_t info(uint64_t service_id, void* out, uint64_t out_offset, uint64_t out_len);

// Index 6: Historical Lookup (refine only)
// Look up a preimage as it existed at the work package's lookup_anchor_slot.
// Guarantees deterministic results across all validators.
// service_id: target service (use (uint64_t)-1 for self)
// hash:       pointer to 32-byte hash in PVM memory
// out:        output pointer (NULL/0 = size probe — returns length without writing)
// out_offset: skip first N bytes of the preimage
// out_len:    max bytes to write (0 = "rest of blob from offset")
// returns:    total preimage length, or HOST_NONE if not found
uint64_t historical_lookup(uint64_t service_id, const void* hash, void* out, uint64_t out_offset, uint64_t out_len);

// Index 7: Export (refine only)
// Export a data segment (zero-padded to SEGMENT_SIZE = 4104 bytes).
// Other services can import these segments in future blocks.
// data:     pointer to segment data in PVM memory
// data_len: length of data (capped at 4104)
// returns:  segment index on success, or HOST_FULL if max exports reached
uint64_t export_segment(const void* data, uint64_t data_len);

// --- Child PVM Management (refine only, indices 8-13) ---------------------
// These host calls let a refine service create and manage isolated child PVM
// instances. The child has its own memory space, registers, and program.

// Page access modes for machine_pages()
#define PAGE_VOID       0   // zero memory + make inaccessible
#define PAGE_READ       1   // zero memory + read-only
#define PAGE_WRITE      2   // zero memory + read-write
#define PAGE_READ_KEEP  3   // keep data   + read-only
#define PAGE_WRITE_KEEP 4   // keep data   + read-write

// Child PVM exit status codes (returned by machine_invoke in r7)
#define PVM_HALT       0
#define PVM_PANIC      1
#define PVM_PAGE_FAULT 2
#define PVM_HOST       3
#define PVM_OUT_OF_GAS 4

// Index 8: Machine — create a child PVM from a .pvm blob in memory
// program:     pointer to .pvm bytecode in parent memory
// program_len: length of .pvm bytecode
// initial_pc:  instruction counter to start the child at
// returns:     machine ID (1, 2, 3...) on success, or HOST_HUH if .pvm invalid
uint64_t machine_create(const void* program, uint64_t program_len, uint64_t initial_pc);

// Index 9: Peek — read from child memory into parent memory
// machine_id: ID from machine_create()
// dest:       destination in parent memory
// src_addr:   source address in child memory
// length:     bytes to copy
// returns:    HOST_OK, HOST_WHO (bad ID), or HOST_OOB (child mem inaccessible)
uint64_t machine_peek(uint64_t machine_id, void* dest, uint64_t src_addr, uint64_t length);

// Index 10: Poke — write from parent memory into child memory
// machine_id: ID from machine_create()
// dest_addr:  destination address in child memory
// src:        source in parent memory
// length:     bytes to copy
// returns:    machine_id on success, HOST_WHO (bad ID), or HOST_OOB
uint64_t machine_poke(uint64_t machine_id, uint64_t dest_addr, const void* src, uint64_t length);

// Index 11: Pages — manage child memory page permissions
// machine_id:  ID from machine_create()
// start_page:  first page number (must be >= 16)
// num_pages:   number of pages to modify
// access_mode: PAGE_VOID / PAGE_READ / PAGE_WRITE / PAGE_READ_KEEP / PAGE_WRITE_KEEP
// returns:     HOST_OK on success, HOST_WHO (bad ID), or HOST_HUH (invalid range)
uint64_t machine_pages(uint64_t machine_id, uint64_t start_page, uint64_t num_pages, uint64_t access_mode);

// Index 12: Invoke — run the child PVM
// machine_id: ID from machine_create()
// regs:       pointer to 112 bytes (gas(u64) + 13 registers(u64 each))
//             On return, overwritten with child's final gas + registers.
// returns:    exit status in r7 (PVM_HALT / PVM_PANIC / PVM_HOST / PVM_OUT_OF_GAS / PVM_PAGE_FAULT)
//             r8 = host call number (if PVM_HOST) or fault address (if PVM_PAGE_FAULT)
uint64_t machine_invoke(uint64_t machine_id, void* regs);

// Index 13: Expunge — destroy a child PVM
// machine_id: ID from machine_create()
// returns:    machine_id on success, or HOST_WHO if not found
uint64_t machine_expunge(uint64_t machine_id);

// --- Accumulation Host Calls (indices 14-26) -----------------------------

// Packed record used by bless() for chi_z / always-accumulate entries.
// Each record must occupy exactly 12 bytes in memory:
//   [0..3]   service_id (u32 little-endian)
//   [4..11]  gas        (u64 little-endian)
typedef struct __attribute__((packed)) {
    uint32_t service_id;
    uint64_t gas;
} jam_bless_pair_t;

// Index 14: Bless (accumulate only)
// Update the privileged-service tuple chi = (chi_m, chi_a, chi_v, chi_z).
//
// NOTE:
// The graypaper draft 0.7.1 describes bless as [m, a, v, r, o, n], where `r`
// would update chi_r. The local playground runtime in this repository
// currently implements only [m, a, v, o, n] and does not model chi_r.
// This binding intentionally matches the local runtime so compiled services
// work with the repository's current accumulation engine.
//
// manager_service:   new chi_m service id
// assign_services:   pointer to CORE_COUNT x u32 service ids (chi_a)
// validator_service: new chi_v service id
// gas_pairs:         pointer to pair_count x jam_bless_pair_t records (chi_z)
// pair_count:        number of 12-byte records in gas_pairs
// returns:           HOST_OK on success, HOST_WHO for invalid ids,
//                    HOST_HUH for privilege mismatch
uint64_t bless(
    uint64_t manager_service,
    const uint32_t* assign_services,
    uint64_t validator_service,
    const jam_bless_pair_t* gas_pairs,
    uint64_t pair_count
);

// Index 100: Log (raw)
void log_raw(uint64_t level, const void* target, uint64_t target_len, const void* message, uint64_t message_len);

// Simple log helper - logs message with default level (info)
void log_msg(const char* message);

// Log with level
void log_msg_level(uint64_t level, const char* message);

// Additional hostcalls can be declared here (e.g., logging, reading storage).

#ifdef __cplusplus
} // extern "C"
#endif

#endif // JAM_PVM_H 
