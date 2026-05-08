import time
import numpy as np
from rtlsdr import RtlSdr

CENTER_FREQ_HZ = 433.92e6
SAMPLE_RATE_HZ = 1.024e6
GAIN = 'auto'
# GAIN = 20.7
SAMPLES_PER_READ = 64 * 1024
BASELINE_ALPHA = 0.02
INCREASE_THRESHOLD_DB = 4.0
DECREASE_THRESHOLD_DB = -4.0
PRINT_INTERVAL_SEC = 0.5

def power_db(samples: np.ndarray) -> float:
    window = np.hanning(len(samples))
    xw = samples * window

    spectrum = np.fft.fftshift(np.fft.fft(xw))
    powerSpectrum = np.abs(spectrum) ** 2
    avgPower = np.mean(powerSpectrum) + 1e-12

    return 10 * np.log10(avgPower)

def getActivity(delta_db):
    if delta_db >= INCREASE_THRESHOLD_DB:
        return "INCREASED"
    
    if delta_db <= DECREASE_THRESHOLD_DB:
        return "DECREASED"
    
    return "STABLE"

def run_rf_scanner(on_data = None, stop_event = None):
    sdr = None
    baseline_db = None

    try:
        sdr = RtlSdr()
        sdr.sample_rate = SAMPLE_RATE_HZ
        sdr.center_freq = CENTER_FREQ_HZ
        sdr.gain = GAIN

        if on_data:
            on_data({
                "freq": f"{CENTER_FREQ_HZ / 1e6:.3f}MHz",
                "power": "--",
                "baseline": "--",
                "delta": "--",
                "activity": "STARTED"
            })

        while stop_event is None or not stop_event.is_set():
            samples = sdr.read_samples(SAMPLES_PER_READ)
            current_db = power_db(samples)

            if baseline_db is None:
                baseline_db = current_db

            delta_db = current_db - baseline_db
            activity = getActivity(delta_db)

            data = {
                "freq": f"{CENTER_FREQ_HZ/1e6:.3f}MHz",
                "power": f"{current_db:.2f}",
                "baseline": f"{baseline_db:.2f}",
                "delta": f"{delta_db:.2f}",
                "activity": f"{activity}"
            }

            if on_data:
                on_data(data)
            else:
                print(
                    f"RF_SUMMARY|{data['freq']}|{data['power']}|{data['baseline']}|{data['delta']}|{data['activity']}"
                )

            baseline_db = (((1 - BASELINE_ALPHA) * baseline_db) + (BASELINE_ALPHA * current_db))
            time.sleep(PRINT_INTERVAL_SEC)

    finally:
        if sbr is not None:
            sdr.close()

if __name__ == "__main__":
    try:
        run_rf_scanner()
    except KeyboardInterrupt:
        print("Stopping RF scanner...")