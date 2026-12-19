# Live data for the watch: Wi-Fi, the place, weather and map tiles

What was looked up for the watch on the ESP32-S3 board (`ports/esp32s3_amoled_175`), 2026-12-19. A mark says how a claim was checked: `measured` on the board or the desk, `source` read in the vendor's code or page, `summary` taken from a search summary and not opened, `recalled` from memory.

## The board

- The -G version carries a Quectel LC76G satellite receiver on the I2C bus the touch chip is on (SCL 14, SDA 15), at 0x50 for commands and 0x54 for answers, at 100 kHz. Its text is asked for in two steps: the bytes `08 00 51 AA 04 00 00 00`, a wait of 100 ms and four length bytes (low first); then `00 20 51 AA` with that length, a wait of 100 ms, and the NMEA text. `source`: Waveshare's board support package for the board, read 2026-12-19. `measured`, 2026-12-19: the receiver holds some nine kilobytes of text; asked for the text right after the length it gave none (0 sentences in five looks), and with 10 ms between the two it gave 118 sentences in five looks, 10 of them GGA. A fix was not seen indoors.
- The receiver did not answer a probe in the first half second of one start in several. `measured`, 2026-12-19.
- The codec is an ES8311 at 0x18 with I2S on MCLK 42, BCLK 9, WS 45, DOUT 8, DIN 10, and the amplifier is switched by GPIO 46, high for on. `source`: the same package. `measured`: tones were heard, 2026-12-19.
- The ESP32-S3 has a 2.4 GHz radio only. `recalled`.

## Memory for Wi-Fi beside Bluetooth

- With Bluetooth (NimBLE), the codec and the receiver running, 32,884 bytes of the chip's own RAM were free, the largest piece 24,576: `esp_wifi_init` failed (`esf_buf_setup_static: alloc eb fail`), and the panel's transfers failed after it. `measured`, 2026-12-19.
- The display's two send buffers of 40 lines held 74,560 bytes of it. At 20 lines 70,456 bytes were free before Wi-Fi and 39,416 after it started as a station with 2 static receive, 4 static transmit, 8 dynamic receive and 8 management buffers, no AMPDU, no soft access point, and its code in flash. `measured`, 2026-12-19. The owner saw no slower slide with the smaller buffers; no frame time was measured.
- Wi-Fi's own store in NVS did not work in the port's 24 KB NVS partition, which holds the phone's pairing: the network is kept under a namespace of the board's instead, and Wi-Fi keeps its settings in RAM. `measured`, 2026-12-19.
- A fresh configuration from `sdkconfig.defaults` took 16 static receive buffers where an older build directory had 2: compare a fresh configuration before trusting the defaults. `measured`, 2026-12-19.
- One HTTPS request to Open-Meteo with ESP-IDF's certificate bundle took 3 KB of a task stack that lies in the external RAM and left 32,576 bytes of the chip's own RAM free. `measured`, 2026-12-19, with a place that is not the wearer's.
- Flash encryption in release mode and NVS encryption by HMAC each burn eFuses, which cannot be undone. `summary`, 2026-12-19. The network's password is therefore kept unencrypted until the owner decides otherwise.
- ESP-IDF 6 ships `esp_http_client`, `esp_wifi`, `esp-tls` and `mbedtls`, and no cJSON. `summary`, 2026-12-19; the first four `measured` by the build.

## Weather: Open-Meteo

- `https://api.open-meteo.com/v1/forecast?latitude=..&longitude=..&current=temperature_2m,weather_code&daily=temperature_2m_max,temperature_2m_min&forecast_days=1&timezone=auto` answers about 550 bytes of JSON: `"current":{...,"temperature_2m":7.6,"weather_code":2}` and `"daily":{...,"temperature_2m_max":[9.6],"temperature_2m_min":[7.6]}`, each after a `..._units` object with the same keys. `measured` from a desk, 2026-12-19.
- The current weather has an interval of 900 seconds. `measured` in the same answer.
- Free for non-commercial use, 10,000 calls a day, data under CC BY 4.0; its logs with coordinates are kept 90 days. `summary`, 2026-12-19. The wording of the attribution it asks for is not confirmed: the page shows `OPEN-METEO.COM` until it is.
- The sky is a code of table 4677 of the World Meteorological Organization: 0 clear, 1 to 3 partly cloudy to overcast, 45 and 48 fog, 51 to 67 drizzle and rain, 71 to 77 snow, 80 to 82 showers, 85 and 86 snow showers, 95 to 99 thunderstorm. `recalled`.

## Map tiles: OpenStreetMap (nothing built yet)

- The tile usage policy asks for a User-Agent that names the application, no Referer from a native application, a cache of at least seven days, no bulk download, and a visible "(c) OpenStreetMap contributors". `summary`, 2026-12-19: read the policy itself before the first request.
- At latitude 52 a pixel of zoom 15 is about 2.94 m and of zoom 16 about 1.47 m. `summary`, 2026-12-19.
