import threading
from rf_detector import run_rf_scanner

class RFManager:
    def __init__(self, queue):
        self.q = queue
        self.thread = None
        self.stop_event = threading.Event()

    def start(self):
        if self.thread and self.thread.is_alive():
            return

        self.stop_event.clear()

        self.thread = threading.Thread(
            target=self._run,
            daemon=True
        )
        self.thread.start()

    def stop(self):
        self.stop_event.set()

    def _run(self):
        def on_data(data):
            self.q.put(("rf_data", data))

        try:
            run_rf_scanner(on_data, self.stop_event)
        except Exception as e:
            self.q.put(("rf_status", str(e)))