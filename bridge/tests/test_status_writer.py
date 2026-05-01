import pytest

from claude_buddy_bridge.status_writer import encode_status


def test_encode_code_only() -> None:
    assert encode_status(0x07) == bytes([0x07])


def test_encode_code_with_message() -> None:
    assert encode_status(0x03, "npm test") == b"\x03npm test"


def test_encode_unicode_message() -> None:
    assert encode_status(0x05, "café") == b"\x05caf\xc3\xa9"


def test_encode_rejects_out_of_range() -> None:
    with pytest.raises(ValueError):
        encode_status(-1)
    with pytest.raises(ValueError):
        encode_status(256)
