def format_ble(d):
    return (
        f"id=0x{d['id']:08X}  "
        f"rssi={d['rssi']:4d}  "
        f"name={d['name']}"
    )

def format_wifi(d):
    return (
        f"{d['mac']}  "
        f"rssi={d['rssi']:4d}  "
        f"ch={d['channel']}"
    )

def format_rf(d):
    return (
        f"{d['freq']} | "
        f"{d['power']} dB | "
        f"{d['activity']}"
    )