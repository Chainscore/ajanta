"""
Test for historical_lookup host call (index 6, refine only)
via historical_lookup_test.c.

historical_lookup reads a preimage pinned to the work package's
lookup_anchor_slot. Special features vs plain lookup (index 2):
  - Size probe:   output_ptr=0 returns length without writing
  - Rest-of-blob: out_len=0 means everything from offset onward

Build:
    uv run compile examples/c/historical_lookup_test.c -o build/historical_lookup_test.pvm

Run:
    cd playground && pytest tests/test_historical_lookup.py -s -v
"""

import hashlib
import os
import struct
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

# -- logging ------------------------------------------------------------------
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

# -- load .pvm ----------------------------------------------------------------
code_path = os.path.join(os.path.dirname(__file__), '../../build/historical_lookup_test.pvm')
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


def blake2b_32(data: bytes) -> bytes:
    return hashlib.blake2b(data, digest_size=32).digest()


def make_state(preimage_data: bytes = None):
    """
    Reset state. If preimage_data given, store it in the account's
    preimage store keyed by its blake2b-256 hash.
    Returns the 32-byte hash (or None).
    """
    state.delta.clear()
    acc = AccountData(service=meta)

    # Always store the PVM code under the zero code_hash so PsiR.execute()
    # can find it when initializing the program.
    acc.preimages[OpaqueHash(bytes(32))] = Bytes(code)

    preimage_hash = None
    if preimage_data is not None:
        preimage_hash = blake2b_32(preimage_data)
        acc.preimages[OpaqueHash(preimage_hash)] = Bytes(preimage_data)

    def _hist_lookup(timeslot, hash_key):
        return acc.preimages.get(hash_key)
    acc.historical_lookup = _hist_lookup

    state.delta[sid] = acc
    return preimage_hash


def run(payload: bytes) -> bytes:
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


# -- tests --------------------------------------------------------------------

def test_lookup_self_found():
    """0x01: historical_lookup(self, hash) returns exact preimage."""
    print('\n=== test_lookup_self_found ===')
    preimage = b'historical preimage data'
    phash = make_state(preimage_data=preimage)

    result = run(bytes([0x01]) + phash)
    print(f'preimage: {preimage}')
    print(f'result  : {result}')

    assert result == preimage, f'expected {preimage!r}, got {result!r}'
    print('PASS')


def test_lookup_host_none_equals_self():
    """0x02: historical_lookup(HOST_NONE, hash) same as self."""
    print('\n=== test_lookup_host_none_equals_self ===')
    preimage = b'host_none_historical'
    phash = make_state(preimage_data=preimage)

    r_self = run(bytes([0x01]) + phash)
    r_none = run(bytes([0x02]) + phash)

    print(f'self    : {r_self}')
    print(f'hostnone: {r_none}')

    assert r_self == preimage
    assert r_none == preimage
    assert r_self == r_none
    print('PASS')


def test_size_probe():
    """0x03: output_ptr=0 returns total length without writing data."""
    print('\n=== test_size_probe ===')
    preimage = b'probe_this_preimage_12345'
    phash = make_state(preimage_data=preimage)

    result = run(bytes([0x03]) + phash)
    print(f'result (8 bytes): {result.hex()}')

    total_len = struct.unpack_from('<Q', result)[0]
    print(f'probed total_len: {total_len}')

    assert total_len == len(preimage), f'expected {len(preimage)}, got {total_len}'
    print('PASS')


def test_with_offset():
    """0x04: offset=4 skips first 4 bytes."""
    print('\n=== test_with_offset ===')
    preimage = b'SKIPthe_real_data_here'
    phash = make_state(preimage_data=preimage)

    result = run(bytes([0x04]) + phash)
    expected = preimage[4:]
    print(f'preimage   : {preimage}')
    print(f'expected[4:]: {expected}')
    print(f'result      : {result}')

    assert result == expected, f'offset mismatch: expected {expected!r}, got {result!r}'
    print('PASS')


def test_rest_of_blob():
    """0x05: out_len=0, offset=4 returns everything from byte 4 onward."""
    print('\n=== test_rest_of_blob ===')
    preimage = b'HEADrest_of_the_data'
    phash = make_state(preimage_data=preimage)

    result = run(bytes([0x05]) + phash)
    expected = preimage[4:]
    print(f'preimage    : {preimage}')
    print(f'expected[4:]: {expected}')
    print(f'result      : {result}')

    assert result == expected, f'rest-of-blob mismatch: expected {expected!r}, got {result!r}'
    print('PASS')


def test_wrong_service():
    """0x06: service 9999 does not exist → 0xFE."""
    print('\n=== test_wrong_service ===')
    preimage = b'some data'
    phash = make_state(preimage_data=preimage)

    result = run(bytes([0x06]) + phash)
    print(f'result: {result.hex()}')
    assert result == bytes([0xFE]), f'expected 0xFE, got {result.hex()}'
    print('PASS')


def test_not_found():
    """0x01 with wrong hash → 0xFE."""
    print('\n=== test_not_found ===')
    make_state(preimage_data=b'something')

    wrong_hash = bytes([0xFF] * 32)  # no preimage stored under this hash
    result = run(bytes([0x01]) + wrong_hash)
    print(f'result: {result.hex()}')
    assert result == bytes([0xFE]), f'expected 0xFE, got {result.hex()}'
    print('PASS')


def test_empty_payload():
    """Empty → 0xFF."""
    print('\n=== test_empty_payload ===')
    make_state()
    result = run(b'')
    assert result == bytes([0xFF])
    print('PASS')


def test_unknown_command():
    """Unknown cmd → 0xFF."""
    print('\n=== test_unknown_command ===')
    make_state()
    result = run(bytes([0xAB]) + bytes(32))
    assert result == bytes([0xFF])
    print('PASS')
