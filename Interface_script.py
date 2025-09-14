import serial
import time

# Replace 'COM_PORT_ESP32' and 'COM_PORT_STM' with your actual COM ports
ESP32_PORT = 'COM5'  # e.g., 'COM3' or '/dev/ttyUSB0'
STM_PORT = 'COM16'        # e.g., 'COM4' or '/dev/ttyUSB1'

# Open serial connections
esp32_serial = serial.Serial(ESP32_PORT, 115200, timeout=1)
stm_serial = serial.Serial(STM_PORT, 115200, timeout=1)

# Allow some time for the connections to establish
time.sleep(2)

try:
    while True:
        # Read from ESP32
        if esp32_serial.in_waiting > 0:
            esp32_data = esp32_serial.readline().decode('utf-8').strip()
            print(f"Received from ESP32: {esp32_data}")

            if esp32_data.startswith("queue_message"):
                # Send the received string to STM
                stm_serial.write((esp32_data + '\r\n').encode('utf-8'))
                print(f"Sent to STM: {esp32_data}")

        if stm_serial.in_waiting > 0:
            stm_data = stm_serial.readline().decode('utf-8').strip()
            print(f"Received from STM: {stm_data}")

except KeyboardInterrupt:
    print("Exiting...")

finally:
    # Close serial connections
    esp32_serial.close()
    stm_serial.close()
