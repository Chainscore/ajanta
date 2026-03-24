"""
Test for child PVM host calls (indices 8-13, refine only) via machine_test.c.

Host calls tested:
    8:  machine_create  — create child PVM from .pvm bytes
    9:  machine_peek    — read from child memory into parent
    10: machine_poke    — write from parent memory into child
    11: machine_pages   — manage child memory page permissions
    12: machine_invoke  — run the child PVM
    13: machine_expunge — destroy child PVM

Build:
    uv run compile examples/c/machine_test.c -o build/machine_test.pvm

Then run:
    cd playground && pytest tests/test_machine.py -s -v
"""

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
code_path = os.path.join(os.path.dirname(__file__), '../../build/machine_test.pvm')
code = open(code_path, 'rb').read()

# Load a child .pvm that we'll pass in the payload.
# The parent's own .pvm is valid PVM bytecode, so we can reuse it as a child program.
# The child won't run meaningfully but it IS a valid program that machine_create can parse.
child_pvm = code  # reuse parent as child for now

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


def run(payload: bytes) -> bytes:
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
    res, _, _ = psir.execute()
    return bytes(res._value)


# -- tests --------------------------------------------------------------------

def test_create_invalid():
    """
    0x01: machine_create with garbage bytes → HOST_HUH.
    The C service sends 4 garbage bytes. The PVM parser rejects them.
    Returns 0x01 if HOST_HUH was received (expected).
    """
    print('\n=== test_create_invalid ===')
    result = run(bytes([0x01]))
    print(f'result: {result.hex()}')
    assert result == bytes([0x01]), f'expected 0x01 (HUH received), got {result.hex()}'
    print('PASS')


def test_create_and_expunge():
    """
    0x02: machine_create with a valid .pvm → returns machine ID > 0.
    Then expunge it. Returns machine_id as single byte.
    """
    print('\n=== test_create_and_expunge ===')
    result = run(bytes([0x02]) + child_pvm)
    print(f'result: {result.hex()} (machine_id = {result[0]})')
    assert len(result) == 1
    assert result[0] >= 1, f'expected machine_id >= 1, got {result[0]}'
    print('PASS')


def test_error_who():
    """
    0x03: peek/poke/pages/expunge on non-existent machine ID 999.
    All 4 should return HOST_WHO. C encodes [1,1,1,1] (1=WHO for each).
    """
    print('\n=== test_error_who ===')
    result = run(bytes([0x03]))
    print(f'result: {result.hex()} (4 bytes: peek,poke,pages,expunge)')

    assert len(result) == 4
    labels = ['peek', 'poke', 'pages', 'expunge']
    for i, label in enumerate(labels):
        assert result[i] == 1, f'{label} should be HOST_WHO (1), got {result[i]}'
        print(f'  {label}: HOST_WHO ok')
    print('PASS')


def test_poke_peek_roundtrip():
    """
    0x04: Create child, make pages writable, poke 8 bytes, peek them back.
    The 8 bytes read via peek must match the 8 bytes written via poke.
    """
    print('\n=== test_poke_peek_roundtrip ===')
    result = run(bytes([0x04]) + child_pvm)
    print(f'result ({len(result)} bytes): {result.hex()}')

    expected = bytes([0xCA, 0xFE, 0xBA, 0xBE, 0xDE, 0xAD, 0xF0, 0x0D])
    assert result == expected, f'roundtrip mismatch: expected {expected.hex()}, got {result.hex()}'
    print('PASS')


def test_invoke_child():
    """
    0x05: Create child, set up pages, invoke with 1000 gas.
    The child .pvm (parent reused) will likely HALT or PANIC.
    We just verify the exit status is a valid PVM status code (0-4).
    """
    print('\n=== test_invoke_child ===')
    result = run(bytes([0x05]) + child_pvm)
    print(f'result: {result.hex()} (exit_status = {result[0]})')

    assert len(result) == 1
    status = result[0]
    valid_statuses = {0, 1, 2, 3, 4}  # HALT, PANIC, PAGE_FAULT, HOST, OUT_OF_GAS
    assert status in valid_statuses, f'unexpected status {status}'
    print(f'  exit status: {status} ({"HALT PANIC PAGE_FAULT HOST OUT_OF_GAS".split()[status]})')
    print('PASS')


def test_unknown_command():
    """Unknown command → 0xFF."""
    print('\n=== test_unknown_command ===')
    result = run(bytes([0xAB]))
    assert result == bytes([0xFF])
    print('PASS')


def test_empty_payload():
    """Empty payload → 0xFF."""
    print('\n=== test_empty_payload ===')
    result = run(b'')
    assert result == bytes([0xFF])
    print('PASS')
