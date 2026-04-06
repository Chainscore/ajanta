
"""
Test for fetch host call (index 1) via fetch_test.c.

Build the .pvm first:
    ajanta build examples/c/fetch_test.c -o fetch_test.pvm

Then run:
    cd playground && pytest tests/test_fetch.py -s -v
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
code_path = os.path.join(os.path.dirname(__file__), '../../fetch_test.pvm')
code = open(code_path, 'rb').read()

service_id = ServiceId(0)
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
    num_o=Uint[64](0)
)


def make_state():
    """Reset state and install a fresh account for each run."""
    state.delta.clear()
    acc = AccountData(service=meta)
    acc.historical_lookup = MagicMock(return_value=Bytes(code))
    state.delta[service_id] = acc


def run(payload: bytes, auth_trace: bytes = b'') -> bytes:
    """Execute refine for fetch_test.pvm with the given payload."""
    make_state()
    wi = WorkItem(
        service=service_id,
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
    psir = PsiR(item_index=0, p=wp, auth_trace=auth_trace, i_segments=[], e_offset=0)
    res, _, _ = psir.execute()
    return bytes(res._value)


# ── JAM constants layout (must match jam_fetch.h) ─────────────────────────────
# Packed LE: b_i(8) b_l(8) b_s(8) c(2) d(4) e(4)
#            g_a(8) g_i(8) g_r(8) g_t(8)
#            h(2) i(2) j(2) k(2) l(4)
#            n(2) o(2) p(2) q(2) r(2) t(2) u(2) v(2)
#            w_a(4) w_b(4) w_c(4) w_e(4) w_m(4) w_p(4) w_r(4) w_t(4) w_x(4) y(4)
CONSTANTS_FMT = '<QQQ H II QQQQ HHHH I HHHHHHHH IIIIIIIIII'
CONSTANTS_SIZE = struct.calcsize(CONSTANTS_FMT)  # must be 134


def parse_constants(data: bytes) -> dict:
    fields = struct.unpack_from(CONSTANTS_FMT, data)
    names = [
        'b_i', 'b_l', 'b_s', 'c', 'd', 'e',
        'g_a', 'g_i', 'g_r', 'g_t',
        'h', 'i', 'j', 'k', 'l',
        'n', 'o', 'p', 'q', 'r', 't', 'u', 'v',
        'w_a', 'w_b', 'w_c', 'w_e', 'w_m', 'w_p', 'w_r', 'w_t', 'w_x', 'y',
    ]
    return dict(zip(names, fields))


# ── tests ─────────────────────────────────────────────────────────────────────

def test_fetch_entropy():
    """0x01: fetch_entropy() returns exactly 32 bytes."""
    print('\n=== test_fetch_entropy ===')
    result = run(bytes([0x01]))
    print(f'entropy ({len(result)} bytes): {result.hex()}')
    # Playground passes entropy=OpaqueHash(bytes(32)) — all-zero is valid in test env
    assert len(result) == 32, f'expected 32 bytes, got {len(result)}'
    print('PASS')


def test_fetch_constants_size():
    """0x02: fetch_constants() returns exactly JAM_CONSTANTS_SIZE (134) bytes."""
    print('\n=== test_fetch_constants_size ===')
    result = run(bytes([0x02]))
    print(f'constants ({len(result)} bytes)')
    assert len(result) == CONSTANTS_SIZE, (
        f'expected {CONSTANTS_SIZE} bytes, got {len(result)}'
    )
    print('PASS')


def test_fetch_constants_values():
    """0x02: parsed constants match known playground values."""
    print('\n=== test_fetch_constants_values ===')
    result = run(bytes([0x02]))
    c = parse_constants(result)
    print(f'  core_count  (c)  = {c["c"]}')
    print(f'  epoch_len   (e)  = {c["e"]}')
    print(f'  refine_gas  (g_r)= {c["g_r"]}')
    print(f'  validators  (v)  = {c["v"]}')
    print(f'  memo_size   (w_t)= {c["w_t"]}')

    # Values from playground/utils/constants.py (mock ChainConfig)
    assert c['c']   == 2,          f'core_count: expected 2, got {c["c"]}'
    assert c['e']   == 600,        f'epoch_length: expected 600, got {c["e"]}'
    assert c['g_r'] == 10_000_000, f'refine_gas: expected 10000000, got {c["g_r"]}'
    assert c['v']   == 6,          f'validators: expected 6, got {c["v"]}'
    assert c['w_t'] == 128,        f'memo_size: expected 128, got {c["w_t"]}'
    print('PASS')


def test_fetch_item_payload_echo():
    """0x03: fetch_item_payload() echoes back the exact payload sent."""
    print('\n=== test_fetch_item_payload_echo ===')
    # The full payload sent to the service is bytes([0x03]) + b'hello'
    # fetch_item_payload should return that same payload unchanged.
    sent = bytes([0x03]) + b'hello'
    result = run(sent)
    print(f'sent   : {sent.hex()}')
    print(f'echoed : {result.hex()}')
    assert result == sent, f'echo mismatch: got {result.hex()}'
    print('PASS')


def test_fetch_trace():
    """0x04: fetch_trace() returns the auth_trace we provided."""
    print('\n=== test_fetch_trace ===')
    trace = b'trace_data_test'
    result = run(bytes([0x04]), auth_trace=trace)
    print(f'trace sent   : {trace.hex()}')
    print(f'trace fetched: {result.hex()}')
    assert result == trace, f'trace mismatch: got {result.hex()}'
    print('PASS')


def test_fetch_authorizer():
    """0x05: fetch_authorizer() returns non-empty bytes."""
    print('\n=== test_fetch_authorizer ===')
    result = run(bytes([0x05]))
    print(f'authorizer ({len(result)} bytes): {result.hex()}')
    assert len(result) > 0, 'authorizer result should not be empty'
    print('PASS')


def test_fetch_authorization():
    """0x06: fetch_authorization() returns the authorization bytes we set."""
    print('\n=== test_fetch_authorization ===')
    result = run(bytes([0x06]))
    print(f'authorization ({len(result)} bytes): {result.hex()}')
    # WorkPackage.authorization = Bytes(b'test_auth')
    assert result == b'test_auth', f'expected b"test_auth", got {result}'
    print('PASS')


def test_fetch_context():
    """0x07: fetch_context() returns non-empty bytes."""
    print('\n=== test_fetch_context ===')
    result = run(bytes([0x07]))
    print(f'context ({len(result)} bytes): {result.hex()}')
    assert len(result) > 0, 'context result should not be empty'
    print('PASS')


def test_unknown_command():
    """Unknown command returns 0xFF error byte."""
    print('\n=== test_unknown_command ===')
    result = run(bytes([0xAB]))
    print(f'result: {result.hex()}')
    assert result == bytes([0xFF]), f'expected 0xFF, got {result.hex()}'
    print('PASS')


def test_empty_payload():
    """Empty payload returns 0xFF error byte."""
    print('\n=== test_empty_payload ===')
    result = run(b'')
    print(f'result: {result.hex()}')
    assert result == bytes([0xFF]), f'expected 0xFF, got {result.hex()}'
    print('PASS')