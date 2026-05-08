import tkinter as tk
import queue
import os
from util import format_ble, format_wifi, format_rf
from aggregator import classify_activity

class App:
    def __init__(self, root, queue):
        self.root = root
        self.q = queue

        self.latest_ble = None
        self.latest_wifi = None
        self.latest_rf = None
        self.activity_var = tk.StringVar(value="Activity: waiting...")
        
        BASE_DIR = os.path.dirname(os.path.abspath(__file__))
        IMG_DIR = os.path.join(BASE_DIR, "images")
        # Box 4 Images
        self.activity_images = {
            "LOW": tk.PhotoImage(file=os.path.join(IMG_DIR, "LOW.png")),
            "MEDIUM": tk.PhotoImage(file=os.path.join(IMG_DIR, "MID.png")),
            "HIGH": tk.PhotoImage(file=os.path.join(IMG_DIR, "HIGH.png")),
        }

        self.health_var = tk.StringVar(value ="BLE: ONLINE\nWifi: Online\nRF: ONLINE")

        root.title("Ping - Mobile Device Detection!")
        root.geometry("900x550")
        root.configure(bg="#2c2f33")

        for i in range(3):
            root.columnconfigure(i, weight=1)
        for i in range(2):
            root.rowconfigure(i, weight=1)

        self.ble_var = tk.StringVar(value="BLE: waiting...")
        self.wifi_var = tk.StringVar(value="WiFi: waiting...")
        self.rf_var = tk.StringVar(value="RF: waiting...")

        # --- Create Boxes ---
        self.box1, self.ble_list = self.create_box("Bluetooth", "#7289da", self.ble_var)
        self.box2, self.wifi_list = self.create_box("WiFi", "#43b581", self.wifi_var)
        self.box3, self.rf_list = self.create_box("RF Scanner", "#99aab5", self.rf_var)
        self.box4, _ = self.create_box("Likelihood of Device", "#faa61a", self.activity_var, with_list=False)
        self.activity_label = tk.Label(self.box4, bg="#faa61a")
        self.activity_label.pack(expand=True)
        self.box5, _ = self.create_box("Device Health", "#f04747", self.health_var, with_list=False)

        # Layout
        self.box1.grid(row=0, column=0, padx=10, pady=10, sticky="nsew")
        self.box2.grid(row=0, column=1, padx=10, pady=10, sticky="nsew")
        self.box3.grid(row=0, column=2, padx=10, pady=10, sticky="nsew")

        self.box4.grid(row=1, column=0, padx=10, pady=10, sticky="nsew")
        self.box5.grid(row=1, column=1, columnspan=2, padx=10, pady=10, sticky="nsew")

        self.poll()

    def create_box(self, title, color, text_var=None, with_list=True):
        frame = tk.Frame(self.root, bg=color, bd=2, relief="ridge")

        # Header
        tk.Label(frame, text=title, bg=color, fg="white",
                 font=("Arial", 11, "bold")).pack(anchor="n", pady=(5, 0))

        # Summary text
        if text_var:
            tk.Label(frame, textvariable=text_var,
                     bg=color, fg="white",
                     font=("Consolas", 10)).pack()

        # Listbox (for devices)
        listbox = None

        if with_list:
            listbox = tk.Listbox(frame, font=("Consolas", 9))
            listbox.pack(fill="both", expand=True, padx=5, pady=5)

        return frame, listbox

    def poll(self):
        try:
            while True:
                kind, payload = self.q.get_nowait()

                # --- BLE ---
                if kind == "ble_count":
                    self.latest_ble = payload
                    self.ble_var.set(f"BLE Devices: {payload['total']}")

                    for d in payload["devices"]:
                        self.ble_list.insert(tk.END, format_ble(d))
                
                elif kind == "ble_device":
                    self.ble_list.insert(tk.END, format_ble(payload))

                if self.ble_list.size() > 20:
                    self.ble_list.delete(0)

                # --- WiFi ---
                elif kind == "wifi_count":
                    self.wifi_var.set(
                        f"WiFi Devices: {payload['total']}  "
                        f"ch={payload['channel']}"
                    )

                elif kind == "wifi_device":
                    self.latest_wifi = payload
                    self.wifi_list.insert(tk.END, format_wifi(payload))

                if self.wifi_list.size() > 20:
                    self.wifi_list.delete(0)
                
                # --- RF --- 
                elif kind == "rf_count":
                    self.rf_var.set(f"RF Signals: {payload['total']}")

                elif kind == "rf_device":
                    self.rf_list.insert(tk.END, format_rf(payload))

                elif kind == "rf_data":
                    self.latest_rf = payload
                    self.rf_var.set(f"RF Power: {payload['power']} dB")
                    self.rf_list.insert(tk.END, format_rf(payload))

                if self.rf_list.size() > 20:
                    self.rf_list.delete(0)

        except queue.Empty:
            pass
        except Exception as e:
            print("UI poll error:", repr(e))
        
        activity = classify_activity(
            self.latest_ble,
            self.latest_wifi,
            self.latest_rf
        )

        img = self.activity_images.get(activity)

        if img:
            self.activity_label.config(image=img)
            self.activity_label.image = img

        self.activity_var.set(f"Activity: {activity}")

        self.root.after(100, self.poll)