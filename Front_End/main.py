import asyncio
import queue
import tkinter as tk

from index import App
from rf_manager import RFManager
from ble_manager import BLEManager
from wifi_manager import WiFiManager

BLUETOOTH_ADDRESS = "D8:41:54:94:65:2D"
# BLUETOOTH_ADDRESS = "D1:AC:9A:37:EE:0A"
WIFI_PORT = "COM3"
WIFI_BAUD = 115200

q = queue.Queue()

root = tk.Tk()
app = App(root, q)

ble = BLEManager(q, lambda msg: print(msg))
wifi = WiFiManager(q)
rf = RFManager(q)

# Start background tasks
async def start():
    asyncio.create_task(ble.start(BLUETOOTH_ADDRESS))
    wifi.start(WIFI_PORT, WIFI_BAUD)
    rf.start()

async def main():
    await start()
    while True:
        root.update()
        await asyncio.sleep(0.01)

asyncio.run(main())