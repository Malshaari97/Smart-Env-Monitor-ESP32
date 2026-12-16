# Smart Environmental Monitor · Edition 2

EE535 · University of Tripoli · M. Alshaari

The ESP32 reads temperature and relative humidity every two seconds. Five LEDs show the selected measurement. A failed read clears the current values and flashes all LEDs. The next valid reading restores the bar graph. Wi-Fi and MQTT are optional.

[Original project](https://github.com/Malshaari97/Smart-Env-Monitor-ESP32/tree/main) · [Changes](https://github.com/Malshaari97/Smart-Env-Monitor-ESP32/compare/main...edition-2)

## Try the dashboard

Open `dashboard.html` directly on a computer to explore a clearly labeled synthetic example. Change the chart window and export CSV. For readings from a board, use its HTTP address as described below. The web page and all chart code are embedded in the firmware. No filesystem upload or cloud service is needed.

## Choose the sensor before building

The original README listed DHT11 and the original firmware used DHT22. Edition 2 keeps the firmware default and offers a second PlatformIO environment for DHT11. The board target is ESP32 Dev Module, ESP32-WROOM-32.

| Sensor marking | Build command | Upload command |
|---|---|---|
| DHT22 (default) | `pio run -e esp32dev` | `pio run -e esp32dev -t upload` |
| DHT11 | `pio run -e dht11` | `pio run -e dht11 -t upload` |

Install PlatformIO, then run the appropriate build command from the project root. Uploading replaces the running firmware on the selected board. Use `pio device monitor -b 115200` for serial output. The first reading arrives after a two-second warmup.

## Original connections

| Part | ESP32 GPIO | Function |
|---|---|---|
| DHT data | 23 | Temperature and humidity |
| Potentiometer wiper | 34 | LED target, 20–35 °C or 30–80% RH |
| LEDs with individual resistors | 5, 18, 19, 21, 22 | Green, green, yellow, orange, red |
| Mode button | 25 | Temperature or humidity |
| Display button | 26 | Threshold or absolute |
| Power button | 27 | Eco or normal |

The three buttons are active low and use internal pull-ups. Connect each switch between its GPIO and GND. Use a common ground and 3.3 V logic. The potentiometer ends go to 3.3 V and GND. Use a DHT data pull-up to 3.3 V if your module lacks one. The LED outputs are active high. Match the actual sensor model on your board.

## Serial controls

Send one line per command at 115200 baud. Commands are case-insensitive.

| Command | Effect |
|---|---|
| `STATUS` | Print current JSON |
| `ON`, `OFF` | Start or pause sampling and the LED display |
| `MODE TEMP`, `MODE HUM` | Select an LED measurement |
| `LED REL`, `LED ABS` | Compare with the potentiometer or use fixed ranges |
| `LIMIT 30 70` | Alert at or above 30 °C or 70% RH. Saves both settings in flash. |
| `SLEEP` | Enter light sleep once for ten seconds |
| `ECO ON`, `ECO OFF` | Toggle repeated light sleep |

The potentiometer moves the LED target independently of the alert limits. Three LEDs mean within two units of the target in relative mode. In absolute mode the four transitions are 24, 28, 32 and 36 °C or 40, 50, 60 and 70% RH. Off, waiting, invalid or stale readings have null current values. The display flashes on errors and stale data. Eco mode suspends networking, wakes on a ten-second timer and leaves about 1.5 seconds to interact with the buttons before sleeping again. Use the power button during this window to exit.

## Local Wi-Fi and MQTT

1. Copy `include/settings.example.h` to `include/uot_env_private.h`. The private file is ignored by Git.
2. Enter your Wi-Fi SSID and password locally. For optional MQTT, set `MONITOR_BROKER` to your broker URI and choose a unique topic. An empty SSID keeps the monitor offline.
3. Rebuild and upload the matching environment. Use the dashboard IP printed on serial from a device on the same LAN. The dashboard is read-only. The HTTP endpoint is `GET /api/status`.
4. If configured, subscribe to the chosen topic, by default `uot/environment/lab1`. The board sends best-effort, non-retained QoS 0 JSON snapshots without the history array.

Use a trusted, isolated LAN. The included HTTP server and plain MQTT example have no authentication or transport encryption. Do not expose them to the Internet or distribute firmware compiled with real credentials.

The dashboard retains 120 samples in RAM, about four minutes at the normal rate. CSV timestamps are milliseconds since boot and wrap after about 49.7 days. A reboot clears the buffer. Gaps and invalid values are preserved in exports. The dashboard hides current values when the board is unreachable.

## Verification

Build both environments with `pio run -e esp32dev -e dht11`. For host logic tests use `g++ -std=c++11 -Iinclude test/logic.cpp -o logic` and run the resulting executable. Tests cover thresholds, fault handling, timer rollover, debounce and history order.

For a bench check, compare the displayed readings with a reference meter, test each button and the knob, verify a failed sensor read and recovery, check alert persistence after reset, and compare broker messages with serial output. Verify sleep timing and power draw on the actual board before making battery-life estimates.
