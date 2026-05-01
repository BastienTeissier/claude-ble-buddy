"""bleak-backed StatusWriter with reconnect supervisor and tap-event notify.

The supervisor task (`run_forever`) loops scan → connect → subscribe →
wait-for-disconnect → backoff. It survives macOS sleep/wake, board reflashes,
and BLE flakiness. Real-radio path — exercised only via the hardware
integration tests in tests/integration/.
"""

from __future__ import annotations

import asyncio
import contextlib
import logging
from collections.abc import Awaitable, Callable

from bleak import BleakClient, BleakScanner

# Mirrors firmware/src/ble.h.
SERVICE_UUID = "4b5adf6f-73dd-4c7b-b76c-52cc07a20001"
STATUS_CHAR_UUID = "4b5adf6f-73dd-4c7b-b76c-52cc07a20002"
EVENT_CHAR_UUID = "4b5adf6f-73dd-4c7b-b76c-52cc07a20003"

log = logging.getLogger(__name__)


class NotConnected(RuntimeError):
    """Raised when a write is attempted while the BLE link is down."""


EventCallback = Callable[[bytes], Awaitable[None] | None]
ConnectCallback = Callable[[], Awaitable[None] | None]


class BleakStatusWriter:
    """Writes Status payloads over BLE; supervises its own connection."""

    def __init__(
        self,
        device_name: str = "ClaudeBuddy",
        scan_timeout: float = 10.0,
        max_backoff: float = 30.0,
    ) -> None:
        self._device_name = device_name
        self._scan_timeout = scan_timeout
        self._max_backoff = max_backoff
        self._client: BleakClient | None = None
        self._stopping: bool = False
        self._disconnected: asyncio.Event = asyncio.Event()
        self._on_event: EventCallback | None = None
        self._on_connect: ConnectCallback | None = None

    @property
    def is_connected(self) -> bool:
        return self._client is not None and self._client.is_connected

    def set_event_callback(self, cb: EventCallback) -> None:
        """Called for every Event payload received from the Buddy."""
        self._on_event = cb

    def set_connect_callback(self, cb: ConnectCallback) -> None:
        """Called once after each successful (re)connect, before the
        supervisor waits for disconnect. Use to push an initial state."""
        self._on_connect = cb

    async def write(self, payload: bytes) -> None:
        if not self.is_connected or self._client is None:
            raise NotConnected("BLE link is down")
        await self._client.write_gatt_char(STATUS_CHAR_UUID, payload, response=False)

    async def await_connected(self, timeout: float = 12.0) -> None:
        """Block until `is_connected` or `timeout` seconds elapse. Useful in
        tests/scripts that launch `run_forever()` and need to send writes
        once the link is up."""
        loop = asyncio.get_running_loop()
        deadline = loop.time() + timeout
        while loop.time() < deadline:
            if self.is_connected:
                return
            await asyncio.sleep(0.1)
        raise TimeoutError(f"BleakStatusWriter not connected within {timeout}s")

    async def aclose(self) -> None:
        self._stopping = True
        self._disconnected.set()
        if self._client is not None and self._client.is_connected:
            await self._client.disconnect()
        self._client = None

    async def run_forever(self) -> None:
        """Connect / reconnect supervisor with exponential backoff (1, 2, 4,
        ..., max_backoff). Returns only when `aclose()` is called."""
        backoff = 1.0
        while not self._stopping:
            try:
                await self._connect_once()
            except Exception as exc:
                log.warning("connect failed: %r — retrying in %.1fs", exc, backoff)
                await asyncio.sleep(backoff)
                backoff = min(backoff * 2, self._max_backoff)
                continue

            backoff = 1.0  # reset after a successful connect
            try:
                await self._after_connect()
                await self._disconnected.wait()
            except Exception as exc:
                log.warning("session error: %r", exc)
            finally:
                if self._client is not None:
                    with contextlib.suppress(Exception):
                        await self._client.disconnect()
                self._client = None
                self._disconnected.clear()

            if self._stopping:
                break
            log.info("disconnected; reconnecting in %.1fs", backoff)
            await asyncio.sleep(backoff)

    # --- internals ----------------------------------------------------------

    async def _connect_once(self) -> None:
        device = await BleakScanner.find_device_by_name(
            self._device_name, timeout=self._scan_timeout
        )
        if device is None:
            raise RuntimeError(
                f"Buddy '{self._device_name}' not found in {self._scan_timeout}s"
            )
        self._client = BleakClient(device, disconnected_callback=self._on_bleak_disconnect)
        await self._client.connect()
        log.info("connected to %s", self._device_name)

    async def _after_connect(self) -> None:
        assert self._client is not None
        if self._on_event is not None:
            await self._client.start_notify(EVENT_CHAR_UUID, self._on_bleak_notify)
        if self._on_connect is not None:
            result = self._on_connect()
            if asyncio.iscoroutine(result):
                await result

    def _on_bleak_disconnect(self, _client: BleakClient) -> None:
        self._disconnected.set()

    def _on_bleak_notify(self, _sender: object, data: bytearray) -> None:
        cb = self._on_event
        if cb is None:
            return
        result = cb(bytes(data))
        if asyncio.iscoroutine(result):
            asyncio.create_task(result)
