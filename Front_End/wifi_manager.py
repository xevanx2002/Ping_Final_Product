import threading
import serial

class WiFiManager:
    def __init__(self, queue):
        self.q = queue
        self.thread = None
        self.stop_event = threading.Event()

    def start(self, port, baud):
        if self.thread and self.thread.is_alive():
            return

        self.stop_event.clear()
        self.thread = threading.Thread(
            target=self.reader_loop,
            args=(port, baud),
            daemon=True
        )
        self.thread.start()

    def stop(self):
        self.stop_event.set()

    def reader_loop(self, port, baud):
        current_devices = []

        try:
            ser = serial.Serial(port, baud, timeout=1)
            self.q.put(("wifi_status", f"Connected on {port}"))

        except Exception as e:
            self.q.put(("wifi_status", str(e)))
            return

        while not self.stop_event.is_set():
            line = ser.readline().decode(errors="ignore").strip()

            if line.startswith("WIFI_COUNT|"):
                parts = line.split("|")
                current_devices = []
                self.q.put(("wifi_count", {
                    "timestamp": int(parts[1]),
                    "total": int(parts[2]),
                    "packets": int(parts[3]),
                    "channel": int(parts[4]),
                }))

            elif line.startswith("WIFI_DEVICE|"):
                parts = line.split("|")
                device = {
                    "mac": parts[1],
                    "rssi": int(parts[2]),
                    "channel": int(parts[3]),
                    "age_ms": int(parts[4]),
                }
                current_devices.append(device)
                self.q.put(("wifi_device", device))

        ser.close()