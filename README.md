Ping Mobile Detection

Desktop app meant to detect wireless devices through Bluetooth, WiFi, and RF signal detection
GitHub Repo: https://github.com/xevanx2002/Ping_Final_Product

To setup nRF52832 Bluetooth Beacon: 

    - Download and Install 
    'https://www.silabs.com/software-and-tools/usb-to-uart-bridge-vcp-drivers?tab=overview'
    to enable communication between computer and feather beacon
    - In Arduino IDE download libraries and core for the Adafruit Bluefruit Sensors
    - Select nRF52832 for the board under tools --> board manager
    - Select bootloader under tools --> programmer
    - Make sure serial monitor and VScode are both closed
    - Run burn bootloader and wait for process to terminate
    - Newer version of bootloader should be uploaded now enabling upload sketches

To setup ESP32S3 WiFi Beacon: 

    - Open link 
    'https://lonelybinary.com/en-us/blogs/esp32-family-getting-started-guide/02_03_driver-installation-on-windows'
     and follow instructions download and install the necessary drivers to enable communication between computer and ESP32S3 beacon
    - In Arduino IDE download libraries and core for the ESP32S3 Dev Module Sensors
    - Select ESP32S3 for the board under tools --> board manager
    - Select USB CDC On Boot under tools --> Enabled

To setup Nooelec RF Beacon: 

    - Download and Install Zadig 2.9 from 
    'https://zadig.akeo.ie/'
    - Once installed, run the program and check for the new device added to list when plugging in the Nooelec RF Scanner
    - Once device is selected, select to install the WinUSB driver

- Environment: 
    - Arduino Programming can be done in the Arduino IDE for easy compiling and uploading
    - VScode will be used to implmenent UI using Python 
    

- MAC Address
    - Jeff2 MAC Address: D8:41:54:94:65:2D
    - Jeff1 MAC Address: D1:AC:9A:37:EE:0A


## How to Run Application 
- Make sure that the bluetooth board is powered on and that the wifi board, and the rf scanner are plugged into the computer via USB and or USB-C
- Download the following python libraries onto your device before running the main script by executing the following commands in powershell with admin enabled.
-- pip install bleak
-- pip install pyserial
-- pip install -m tkinter
-- pip intsall -U pyrtlsdr[lib] numpy
- Run index.py and hit the start button to start the script