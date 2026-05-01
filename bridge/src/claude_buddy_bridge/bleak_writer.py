"""bleak-backed StatusWriter. Connects to the Buddy and writes the Status
characteristic. Real-radio path — exercised only via the hardware integration
tests in tests/integration/.
"""

from __future__ import annotations

from bleak import BleakClient, BleakScanner

# Mirrors firmware/src/ble.h.
SERVICE_UUID = "4b5adf6f-73dd-4c7b-b76c-52cc07a20001"
STATUS_CHAR_UUID = "4b5adf6f-73dd-4c7b-b76c-52cc07a20002"
EVENT_CHAR_UUID = "4b5adf6f-73dd-4c7b-b76c-52cc07a20003"


class BleakStatusWriter:
    def __init__(self, device_name: str = "ClaudeBuddy", scan_timeout: float = 10.0) -> None:
        self._device_name = device_name
        self._scan_timeout = scan_timeout
        self._client: BleakClient | None = None

    async def connect(self) -> None:
        device = await BleakScanner.find_device_by_name(
            self._device_name, timeout=self._scan_timeout
        )
        if device is None:
            raise RuntimeError(
                f"Buddy '{self._device_name}' not found within {self._scan_timeout}s"
            )
        self._client = BleakClient(device)
        await self._client.connect()

    async def write(self, payload: bytes) -> None:
        if self._client is None or not self._client.is_connected:
            raise RuntimeError("BleakStatusWriter: not connected — call connect() first")
        await self._client.write_gatt_char(STATUS_CHAR_UUID, payload, response=False)

    async def aclose(self) -> None:
        if self._client is not None and self._client.is_connected:
            await self._client.disconnect()
        self._client = None
