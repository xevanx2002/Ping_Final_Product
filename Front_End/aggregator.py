def classify_activity(ble_data=None, wifi_data=None, rf_data=None):

    scores = []

    # --- BLE (device count based) ---
    if ble_data and "total" in ble_data:
        count = ble_data["total"]

        if count < 5:
            scores.append(0.2)
        elif count < 15:
            scores.append(0.5)
        else:
            scores.append(0.9)

    # --- WiFi (device count based) ---
    if wifi_data and "total" in wifi_data:
        count = wifi_data["total"]

        if count < 5:
            scores.append(0.2)
        elif count < 20:
            scores.append(0.5)
        else:
            scores.append(0.9)

    # --- RF (signal activity based) ---
    if rf_data and "delta" in rf_data:
        try:
            delta = float(rf_data.get("delta", 0))
        except (TypeError, ValueError):
            delta = 0

        if delta < 2:
            scores.append(0.2)
        elif delta < 6:
            scores.append(0.5)
        else:
            scores.append(0.9)

    # --- If no sensors available ---
    if not scores:
        return "LOW"

    # --- Combine ---
    avg_score = sum(scores) / len(scores)

    # --- Final classification ---
    if avg_score < 0.35:
        return "LOW"
    elif avg_score < 0.7:
        return "MEDIUM"
    else:
        return "HIGH"