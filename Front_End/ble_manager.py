import asyncio
# from util import format_ble
from ble_reader import BleReader

class BLEManager:
    def __init__(self, queue, status_callback):
        self.q = queue
        self.reader = None
        self.status_callback = status_callback

    def on_count(self, payload):
        self.q.put(("ble_count", {
            "timestamp": payload["timestamp"],
            "total": payload["total"],
            "devices": payload["devices"]
        }))

    def on_device(self, device):
        self.q.put(("ble_device", device))

    async def start(self, address):
        self.reader = BleReader(
            address,
            on_count=self.on_count,
            on_device=self.on_device
        )
        self.status_callback(f"Connecting to BLE {address}")
        await self.reader.run()

    def stop(self):
        if self.reader:
            self.reader.stop()