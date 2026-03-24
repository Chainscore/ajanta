"""
Test for lookup host call (index 2) via lookup_test.c.

The lookup host call reads a preimage stored in a service account's
preimage store.  The key is a 32-byte hash; the value is the raw blob.

Register convention (from general_fns.py):
    r7  = service_id  (or 2^64-1 = HOST_NONE = self)
    r8  = pointer to 32-byte hash in PVM memory
    r9  = output pointer
    r10 = out_offset (skip first N bytes of preimage)
    r11 = out_len    (max bytes to write)
    returns in r7: total preimage length, or HOST_NONE if not found

Build the .pvm first:
    uv run compile examples/c/lookup_test.c -o build/lookup_test.pvm

Then run:
    cd playground && pytest tests/test_lookup.py -s -v
"""

import hashlib
import os
import logging
import sys
from unittest.mock import MagicMock

from tsrkit_types import Bytes, Uint
from playground.execution.invocations.refine import PsiR
from playground.types.work.package import WorkPackage, Authorizer, WorkItems
from playground.types.work.item import WorkItem, ImportSpecs, ExtrinsicSpecs
from playground.types.protocol.core import ServiceId, Gas, Balance, TimeSlot
from playground.types.protocol.crypto import OpaqueHash
from playground.types.state.state import state
from playground.types.state.delta import AccountData, AccountMetadata
from playground.types.work.report import RefineContext

# ── logging ──────────────────────────────────────────────────────────────────
root = logging.getLogger()
root.setLevel(logging.DEBUG)
for h in root.handlers[:]:
    root.removeHandler(h)
handler = logging.StreamHandler(sys.stdout)
handler.setLevel(logging.DEBUG)
handler.setFormatter(logging.Formatter('%(levelname)s: %(message)s'))
root.addHandler(handler)
logging.getLogger("jam").setLevel(logging.DEBUG)
logging.getLogger("pvm").setLevel(logging.DEBUG)

# ── load .pvm ─────────────────────────────────────────────────────────────────
code_path = os.path.join(os.path.dirname(__file__), '../../build/lookup_test.pvm')
code = open(code_path, 'rb').read()

sid = ServiceId(0)
meta = AccountMetadata(
    code_hash=Bytes[32](32),
    balance=Balance(10**12),
    gratis_offset=Balance(100),
    gas_limit=Gas(0),
    min_gas=Gas(0),
    created_at=TimeSlot(0),
    accumulated_at=TimeSlot(0),
    parent_service=ServiceId(1),
    num_i=Uint[32](0),
    num_o=Uint[64](0),
)

# ── helpers ───────────────────────────────────────────────────────────────────

def blake2b_32(data: bytes) -> bytes:
    """Blake2b-256 (32-byte output) — matches JAM spec."""
    return hashlib.blake2b(data, digest_size=32).digest()


def make_state(preimage_data: bytes = None):
    """
    Reset state and install a fresh account.
    If preimage_data is given, store it in the account's preimage store
    keyed by its blake2b-256 hash.
    Returns the 32-byte hash used as key (or None).
    """
    state.delta.clear()
    acc = AccountData(service=meta)
    acc.historical_lookup = MagicMock(return_value=Bytes(code))

    preimage_hash = None
    if preimage_data is not None:
        preimage_hash = blake2b_32(preimage_data)
        acc.preimages[OpaqueHash(preimage_hash)] = Bytes(preimage_data)

    state.delta[sid] = acc
    return preimage_hash


def run(payload: bytes) -> bytes:
    """Execute refine for lookup_test.pvm with the given payload."""
    wi = WorkItem(
        service=sid,
        code_hash=OpaqueHash(bytes(32)),
        refine_gas_limit=Gas(10_000_000),
        accumulate_gas_limit=Gas(10_000_000),
        export_count=Uint(0),
        payload=Bytes(payload),
        import_segments=ImportSpecs([]),
        extrinsic=ExtrinsicSpecs([]),
    )
    wp = WorkPackage(
        auth_code_host=ServiceId(0),
        authorization=Bytes(b'test_auth'),
        authorizer=Authorizer(
            code_hash=OpaqueHash(bytes(32)),
            params=Bytes(b'test_params'),
        ),
        context=RefineContext.empty(),
        items=WorkItems([wi]),
    )
    psir = PsiR(item_index=0, p=wp, auth_trace=b'', i_segments=[], e_offset=0)
    res, _, _ = psir.execute()
    return bytes(res._value)


# ── tests ──────────────────────────────────────────────────────────────────────

def test_lookup_self_found():
    """
    0x01: lookup(self, hash) returns the exact preimage bytes.
    Stores a known preimage, sends its hash, expects the data back.
    """
    print('\n=== test_lookup_self_found ===')
    preimage = b'hello from preimage store'
    phash = make_state(preimage_data=preimage)

    payload = bytes([0x01]) + phash
    result = run(payload)

    print(f'preimage      : {preimage}')
    print(f'hash (32B)    : {phash.hex()}')
    print(f'result        : {result}')

    assert result == preimage, f'expected {preimage!r}, got {result!r}'
    print('PASS')


def test_lookup_host_none_equals_self():
    """
    0x02: lookup(HOST_NONE, hash) must return the same result as lookup(self).
    HOST_NONE = (uint64_t)-1 is the spec's way of saying "my own service".
    """
    print('\n=== test_lookup_host_none_equals_self ===')
    preimage = b'host_none_preimage_data'
    phash = make_state(preimage_data=preimage)

    result_self     = run(bytes([0x01]) + phash)
    result_hostnone = run(bytes([0x02]) + phash)

    print(f'result via self     : {result_self}')
    print(f'result via HOST_NONE: {result_hostnone}')

    assert result_self     == preimage, f'self lookup failed: {result_self!r}'
    assert result_hostnone == preimage, f'HOST_NONE lookup failed: {result_hostnone!r}'
    assert result_self == result_hostnone, 'self and HOST_NONE should return same data'
    print('PASS')


def test_lookup_not_found_returns_host_none():
    """
    0x01 with a hash that has no preimage stored → service returns 0xFE.
    The host call returns HOST_NONE into r7; C code checks and returns 0xFE.
    """
    print('\n=== test_lookup_not_found_returns_host_none ===')
    make_state()  # no preimage stored

    wrong_hash = bytes(32)  # all-zero hash, nothing stored under it
    payload = bytes([0x01]) + wrong_hash
    result = run(payload)

    print(f'result: {result.hex()}')
    assert result == bytes([0xFE]), f'expected 0xFE (HOST_NONE), got {result.hex()}'
    print('PASS')


def test_lookup_with_offset():
    """
    0x03: lookup with out_offset=4 skips the first 4 bytes of the preimage.
    Total length returned in r7 is still the FULL preimage length.
    The written bytes start at preimage[4:].
    """
    print('\n=== test_lookup_with_offset ===')
    preimage = b'SKIP_this_is_the_real_data'
    phash = make_state(preimage_data=preimage)

    payload = bytes([0x03]) + phash
    result = run(payload)

    expected = preimage[4:]
    print(f'full preimage : {preimage}')
    print(f'expected[4:]  : {expected}')
    print(f'result        : {result}')

    assert result == expected, f'offset read failed: expected {expected!r}, got {result!r}'
    print('PASS')


def test_lookup_wrong_service_returns_host_none():
    """
    0x04: lookup(9999, hash) where service 9999 does not exist → 0xFE.
    """
    print('\n=== test_lookup_wrong_service_returns_host_none ===')
    preimage = b'some data'
    phash = make_state(preimage_data=preimage)

    payload = bytes([0x04]) + phash
    result = run(payload)

    print(f'result: {result.hex()}')
    assert result == bytes([0xFE]), f'expected 0xFE for unknown service, got {result.hex()}'
    print('PASS')


def test_lookup_empty_payload():
    """Empty payload → 0xFF error from C service."""
    print('\n=== test_lookup_empty_payload ===')
    make_state()

    result = run(b'')
    print(f'result: {result.hex()}')
    assert result == bytes([0xFF]), f'expected 0xFF, got {result.hex()}'
    print('PASS')


def test_lookup_unknown_command():
    """Unknown command → 0xFF error from C service."""
    print('\n=== test_lookup_unknown_command ===')
    make_state()

    payload = bytes([0xAB]) + bytes(32)
    result = run(payload)
    print(f'result: {result.hex()}')
    assert result == bytes([0xFF]), f'expected 0xFF, got {result.hex()}'
    print('PASS')


def test_lookup_large_preimage():
    """Lookup a preimage larger than the C buffer cap (512 bytes) — returns first 512 bytes."""
    print('\n=== test_lookup_large_preimage ===')
    preimage = bytes(range(256)) * 3   # 768 bytes
    phash = make_state(preimage_data=preimage)

    payload = bytes([0x01]) + phash
    result = run(payload)

    print(f'preimage size : {len(preimage)}')
    print(f'result size   : {len(result)}')

    # C buf = 512, so first 512 bytes expected
    assert result == preimage[:512], 'large preimage truncation failed'
    print('PASS')