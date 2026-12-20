# ESP-NOW Sensor Link

This project sends temperature and humidity readings from a DHT11 sensor to
another ESP32 using ESP-NOW.

ESP-NOW lets compatible ESP32 boards communicate directly, without a Wi-Fi
router or Internet connection.

```text
DHT11 -> ESP32 sender -> ESP-NOW -> ESP32-S3 receiver
```

The ESP32 reads the sensor and sends a text message. The ESP32-S3 receives it
and prints the message to the Serial Monitor.

## Hardware

- ESP32 development board
- ESP32-S3 board
- DHT11 temperature and humidity sensor
- Jumper wires
- USB cables
- Optional LED on GPIO 2

The receiver board is configured as `esp32-s3-devkitc-1` in `platformio.ini`.
The sender uses the `esp32dev` board target.

## Wiring

The DHT11 data pin is connected to GPIO 4 on the ESP32 sender.

| DHT11 | ESP32 sender |
| --- | --- |
| VCC | 3.3V or 5V, according to the module |
| GND | GND |
| DATA | GPIO 4 |

Check the pinout and supply voltage of your DHT11 module and ESP32 board
before connecting them.

## Code

`src/sender/main.cpp` reads the DHT11 every few seconds, calculates the
temperature, humidity, and heat index, and sends the result with
`esp_now_send()`. The callback `OnDataSent()` reports whether ESP-NOW marked the
packet as successful or failed.

`src/receiver/main.cpp` initializes ESP-NOW and receives the message in
`OnDataRecv()`. It prints the received byte count and message over serial.

Both files use this structure:

```cpp
typedef struct struct_message {
  char message[128];
} struct_message;
```

## PlatformIO Setup

Open the project in VS Code with the PlatformIO extension installed.
`platformio.ini` has two environments:

- `sender`: builds `src/sender/main.cpp`
- `receiver`: builds `src/receiver/main.cpp`

The sender depends on the Adafruit DHT sensor library:

- `adafruit/DHT sensor library@^1.4.3`

Build or upload the sender:

```bash
pio run -e sender -t upload
```

Build or upload the receiver:

```bash
pio run -e receiver -t upload
```

Open the monitor at 115200 baud:

```bash
pio device monitor --baud 115200
```

## ESP-NOW MAC Address

ESP-NOW needs the receiver MAC address in `src/sender/main.cpp`:

```cpp
uint8_t broadcastAddress[] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF};
```

The placeholder above should be replaced with the actual MAC address of the
ESP32-S3. The address can be printed temporarily from the receiver:

```cpp
Serial.println(WiFi.macAddress());
```

Replace the placeholder in the sender with the printed address in hexadecimal
byte format, for example:

```cpp
uint8_t broadcastAddress[] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF};
```

## Example Output

Sender:

```text
Temp Sensor Sender
Sent with success
Last Packet Send Status:	Delivery Success
```

Receiver:

```text
Bytes received: 128
Humidity: 60.0%  Temperature: 25.0°C 77.0°F  Heat index: 24.0°C 76.9°F
```

The actual readings will depend on the sensor and environment.

## Notes

- ESP-NOW is peer-to-peer communication and does not use the Internet.
- The ESP32 and ESP32-S3 must use matching peer MAC addresses.
- The DHT11 is intended for simple, low-frequency temperature and humidity
  readings.
- Range and reliability will vary depending on the environment.

## Project Page

- SYQNAL project: [SYQNAL PROJECT LINK]

## Credits

Some of the ESP-NOW and DHT11 implementation is adapted with reference to
Random Nerd Tutorials by Rui Santos and Sara Santos:

- [ESP-NOW ESP32 Arduino IDE Tutorial](https://randomnerdtutorials.com/esp-now-esp32-arduino-ide/)
- [DHT11/DHT22 Humidity and Temperature Sensor Guide](https://randomnerdtutorials.com/complete-guide-for-dht11dht22-humidity-and-temperature-sensor-with-arduino/)

The attribution notice in `src/receiver/main.cpp` is retained.

## License

This repository uses the MIT License. See [LICENSE](LICENSE).

