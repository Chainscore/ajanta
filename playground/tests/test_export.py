"""
Test for export host call (index 7, refine only) via export_test.c.

The export host call pushes a data segment onto the export list.
Each segment is zero-padded to SEGMENT_SIZE (4104 bytes).

Register convention (from refine_fns.py):
    r7 = pointer to data in PVM memory
    r8 = data length (capped at SEGMENT_SIZE = 4104)
    returns in r7: segment index (success), or HOST_FULL

Build the .pvm first:
    uv run compile examples/c/export_test.c -o build/export_test.pvm

Then run:
    cd playground && pytest tests/test_export.py -s -v
"""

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

SEGMENT_SIZE = 4104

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
code_path = os.path.join(os.path.dirname(__file__), '../../build/export_test.pvm')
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


def make_state():
    state.delta.clear()
    acc = AccountData(service=meta)
    acc.historical_lookup = MagicMock(return_value=Bytes(code))
    state.delta[sid] = acc


def run(payload: bytes):
    """Execute refine and return (result_bytes, export_segments)."""
    make_state()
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
    res, segments, _ = psir.execute()
    return bytes(res._value), segments


def print_segment_padding(label: str, raw: bytes, padded: bytes):
    """Print a compact before/after view of segment padding."""

    print(f'{label} before padding ({len(raw)} bytes): {raw!r}')
    if len(raw) == len(padded):
        print(f'{label} after padding  ({len(padded)} bytes): unchanged')
        return

    zero_count = len(padded) - len(raw)
    prefix = padded[:len(raw)]
    tail = padded[len(raw):len(raw) + min(32, zero_count)]
    suffix = '...' if zero_count > 32 else ''
    print(
        f'{label} after padding  ({len(padded)} bytes): '
        f'prefix={prefix!r}, zero_tail={tail.hex()}{suffix} '
        f'({zero_count} zero bytes added)'
    )


# -- tests --------------------------------------------------------------------

def test_export_small():
    """
    0x01: export small data → segment index returned.
    The exported segment should be the data zero-padded to 4104 bytes.
    """
    print('\n=== test_export_small ===')
    data = b'hello_export'
    result, segments = run(bytes([0x01]) + data)

    seg_idx = struct.unpack_from('<I', result)[0]
    print(f'segment index: {seg_idx}')
    print(f'num segments : {len(segments)}')

    assert len(segments) == 1, f'expected 1 segment, got {len(segments)}'
    seg_bytes = bytes(segments[0])
    print_segment_padding('segment[0]', data, seg_bytes)
    assert seg_bytes[:len(data)] == data, f'segment data mismatch'
    assert seg_bytes[len(data):] == bytes(SEGMENT_SIZE - len(data)), 'zero padding wrong'
    print('PASS')


def test_export_exact_size():
    """
    0x02: export exactly SEGMENT_SIZE bytes → no padding needed.
    """
    print('\n=== test_export_exact_size ===')
    data = bytes(range(256)) * 16 + bytes(SEGMENT_SIZE - 256 * 16)
    assert len(data) == SEGMENT_SIZE
    result, segments = run(bytes([0x02]) + data)

    seg_idx = struct.unpack_from('<I', result)[0]
    print(f'segment index: {seg_idx}')
    print(f'num segments : {len(segments)}')

    assert len(segments) == 1
    print_segment_padding('segment[0]', data, bytes(segments[0]))
    assert bytes(segments[0]) == data, 'exact-size segment data mismatch'
    print('PASS')


def test_export_multiple():
    """
    0x03: export 3 segments → 3 indices returned, all sequential.
    """
    print('\n=== test_export_multiple ===')
    result, segments = run(bytes([0x03]))

    assert len(result) == 12, f'expected 12 bytes (3 x u32), got {len(result)}'
    idx1 = struct.unpack_from('<I', result, 0)[0]
    idx2 = struct.unpack_from('<I', result, 4)[0]
    idx3 = struct.unpack_from('<I', result, 8)[0]

    print(f'indices: {idx1}, {idx2}, {idx3}')
    print(f'num segments: {len(segments)}')

    assert len(segments) == 3, f'expected 3 segments, got {len(segments)}'
    assert idx1 < idx2 < idx3, f'indices should be sequential: {idx1}, {idx2}, {idx3}'

    # Verify segment content starts with the expected strings
    seg0 = bytes(segments[0])
    seg1 = bytes(segments[1])
    seg2 = bytes(segments[2])
    print_segment_padding('segment[0]', b'segment_A_data', seg0)
    print_segment_padding('segment[1]', b'segment_B_data', seg1)
    print_segment_padding('segment[2]', b'segment_C_data', seg2)
    assert seg0[:14] == b'segment_A_data'
    assert seg1[:14] == b'segment_B_data'
    assert seg2[:14] == b'segment_C_data'
    print('PASS')


def test_export_empty():
    """
    0x04: export zero-length data → all-zero segment of SEGMENT_SIZE.
    """
    print('\n=== test_export_empty ===')
    result, segments = run(bytes([0x04]))

    seg_idx = struct.unpack_from('<I', result)[0]
    print(f'segment index: {seg_idx}')
    print(f'num segments : {len(segments)}')

    assert len(segments) == 1
    seg_bytes = bytes(segments[0])
    print_segment_padding('segment[0]', b'', seg_bytes)
    assert seg_bytes == bytes(SEGMENT_SIZE), 'empty export should be all zeros'
    print('PASS')


def test_export_unknown_command():
    """Unknown command → 0xFF error."""
    print('\n=== test_export_unknown_command ===')
    result, segments = run(bytes([0xAB]))
    print(f'result: {result.hex()}')
    assert result == bytes([0xFF])
    assert len(segments) == 0
    print('PASS')


def test_export_empty_payload():
    """Empty payload → 0xFF error."""
    print('\n=== test_export_empty_payload ===')
    result, segments = run(b'')
    print(f'result: {result.hex()}')
    assert result == bytes([0xFF])
    assert len(segments) == 0
    print('PASS')
