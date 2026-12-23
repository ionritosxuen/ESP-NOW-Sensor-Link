# ESP-NOW Sensor Link

This project sends temperature and humidity readings from a DHT11 sensor to an
ESP32-S3 using ESP-NOW.

ESP-NOW lets compatible ESP32 boards communicate directly, without a Wi-Fi
router or Internet connection.

```text
DHT11 -> ESP32 sender -> ESP-NOW -> ESP32-S3 receiver -> ST7789 display
```

The ESP32 reads the sensor and sends floating-point temperature, humidity, and
heat-index values. The ESP32-S3 receives the packet and displays the weather
information on a 320x240 ST7789 TFT screen.

## Hardware

- ESP32 development board
- ESP32-S3 board
- DHT11 temperature and humidity sensor
- 2.0-inch ST7789 TFT display, 320x240
- Jumper wires
- USB cables
- LED on GPIO 2 on the sender (used to indicate a successful send)

The receiver board is configured as `esp32-s3-devkitc-1` in `platformio.ini`.
The sender uses the `esp32dev` board target.

## Wiring

### DHT11 sender

The DHT11 data pin is connected to GPIO 4 on the ESP32 sender.

| DHT11 | ESP32 sender |
| --- | --- |
| VCC | 3.3V or 5V, according to the module |
| GND | GND |
| DATA | GPIO 4 |

Check the pinout and supply voltage of your DHT11 module and ESP32 board
before connecting them.

### ST7789 receiver

The receiver firmware uses the following display pins:

| ST7789 | ESP32-S3 |
| --- | --- |
| VCC | 3.3V |
| GND | GND |
| CS | GPIO 10 |
| RESET | GPIO 7 |
| DC / A0 | GPIO 6 |
| MOSI / SDA | Board SPI MOSI |
| SCLK / SCK | Board SPI SCLK |

The code initializes the display as 240x320 and rotates it to a 320x240
landscape layout. The display's backlight and `LED` pins, if present, should be
connected according to the TFT module's wiring instructions.

## Code

`src/sender/main.cpp` reads the DHT11, calculates temperature, humidity, and
heat index, and sends the result with `esp_now_send()`. A successful send
lights the GPIO 2 LED briefly and prints a success message. The callback
`OnDataSent()` reports the ESP-NOW delivery status.

`src/receiver/main.cpp` initializes ESP-NOW and receives a sensor packet in
`OnDataRecv()`. It validates the packet size and updates the ST7789 weather
dashboard:

- Temperature
- Relative humidity
- Heat index
- ESP-NOW ONLINE/OFFLINE status
- "Updated" timestamp text

The receiver marks the link offline when no valid packet has arrived for 10
seconds. The UI redraws only values that change, reducing unnecessary TFT
updates.

The sender and receiver use the same structure:

```cpp
typedef struct {
  float temperature;
  float humidity;
  float heatIndexC;
} SensorData;
```

## PlatformIO Setup

Open the project in VS Code with the PlatformIO extension installed.
`platformio.ini` has two environments:

- `sender`: builds `src/sender/main.cpp`
- `receiver`: builds `src/receiver/main.cpp`

The sender depends on the Adafruit DHT sensor library:

- `adafruit/DHT sensor library@^1.4.3`

The receiver depends on:

- `adafruit/Adafruit GFX Library`
- `adafruit/Adafruit ST7735 and ST7789 Library`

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

ESP-NOW needs the receiver MAC address in `src/sender/main.cpp`. The sender
currently uses:

```cpp
uint8_t broadcastAddress[] = {0x30, 0x30, 0xF9, 0x1E, 0xFE, 0x04};
```

Replace this address with the actual ESP32-S3 MAC address if it differs.
The address can be printed temporarily in `src/receiver/main.cpp`:

```cpp
Serial.println(WiFi.macAddress());
```

Replace the address in the sender with the printed MAC address in hexadecimal
byte format.

## Example Output

Sender:

```text
Temp Sensor Sender
Humidity: 60.0%  Temperature: 25.0°C  Heat index: 24.0°C
Sent with success
Last Packet Send Status: Delivery Success
```

Receiver:

```text
Weather Tracker UI
```

The received values, status badge, and update age are drawn on the ST7789
display. Invalid ESP-NOW packet sizes are reported as `Invalid packet size`.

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

