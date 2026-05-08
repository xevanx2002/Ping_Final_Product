import asyncio
import struct
from bleak import BleakClient

SERVICE_UUID  = "f3641400-00b0-4240-ba50-05ca45bf8abc"
COUNT_CHAR    = "f3641401-00b0-4240-ba50-05ca45bf8abc"
DEV_CHAR      = "f3641402-00b0-4240-ba50-05ca45bf8abc"

class BleReader:
    def __init__(self, address="D1:AC:9A:37:EE:0A", on_count=None, on_device=None):
        self.address = address
        self.on_count = on_count
        self.on_device = on_device
        self.window_devices = []
        self._stop = asyncio.Event()

    def handle_count(self, sender, data: bytearray):
        if len(data) < 6:
            print(f"[COUNT] malformed packet length: {len(data)}")
            return
        
        timestamp, total = struct.unpack("<IH", data[:6])
       
        if self.on_count:
            self.on_count({
                "timestamp": timestamp,
                "total": total,
                "devices": list(self.window_devices),
            })
        
        self.window_devices.clear()

    def handle_device(self, sender, data: bytearray):
        if len(data) <12:
            print("[DEV] malformed packet (wrong length)")
            return

        dev_id, rssi, manu_id, manu_prefix, name_len = struct.unpack("<IbH4sB", data[:12])
        
        if name_len == 0xFF and dev_id == 0:
            return
        
        name_bytes = data[12:12 + name_len]
        name = name_bytes.decode("utf-8", errors="replace") if name_len else ""

        rec = {
            "id": dev_id,
            "rssi": rssi,
            "manu_id": manu_id,
            "manu_prefix": manu_prefix.hex().upper(),
            "name": name
        }
        self.window_devices.append(rec)

        if self.on_device:
            self.on_device(rec)


    async def run(self):
        async with BleakClient(self.address) as client:
            print(f"Connecting to {self.address}...")
            await client.start_notify(COUNT_CHAR, self.handle_count)
            await client.start_notify(DEV_CHAR, self.handle_device)

            print("Connected. Waiting for window updates...")

            while not self._stop.is_set():
                await asyncio.sleep(1)
            
            await client.stop_notify(COUNT_CHAR)
            await client.stop_notify(DEV_CHAR)
    
    def stop(self):
        self._stop.set()

def run_ble_reader(address: str, on_count=None, on_device=None, stop_event=None):
    reader = BleReader(address, on_count=on_count, on_device=on_device)
    
    async def _runner():
        if stop_event is None:
            await reader.run()
            return
        
        task = asyncio.create_task(reader.run())
        while not stop_event.is_set():
            await asyncio.sleep(0.1)
        reader.stop()
        await task

    loop = asyncio.new_event_loop()
    asyncio.set_event_loop(loop)
    loop.run_until_complete(_runner)
    loop.close()