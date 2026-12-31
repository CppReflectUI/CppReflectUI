# Live data for the watch: Wi-Fi, the place, weather and map tiles

What was looked up for the watch on the ESP32-S3 board (`ports/esp32s3_amoled_175`), 2026-12-19. A mark says how a claim was checked: `measured` on the board or the desk, `source` read in the vendor's code or page, `summary` taken from a search summary and not opened, `recalled` from memory.

## The board

- The -G version carries a Quectel LC76G satellite receiver on the I2C bus the touch chip is on (SCL 14, SDA 15), at 0x50 for commands and 0x54 for answers, at 100 kHz. Its text is asked for in two steps: the bytes `08 00 51 AA 04 00 00 00`, a wait of 100 ms and four length bytes (low first); then `00 20 51 AA` with that length, a wait of 100 ms, and the NMEA text. `source`: Waveshare's board support package for the board, read 2026-12-19. `measured`, 2026-12-19: the receiver holds some nine kilobytes of text; asked for the text right after the length it gave none (0 sentences in five looks), and with 10 ms between the two it gave 118 sentences in five looks, 10 of them GGA. A fix was not seen indoors.
- **The receiver sleeps, and a written sentence wakes it.** After its first nine kilobytes were read, it acknowledged and reported a length of 0 for good, also after a power cycle; asking for its text did not start it, against its maker's note. A version query (`$PQTMVERNO*58`) written through 0x58 did: it then gave about 410 bytes each second, and two starts in a row read 259 and 171 sentences in ten looks. At other times it did not acknowledge 0x50 for over a minute, after a restart of the chip: one byte read from 0x54 ended that at once (seen once), as users report. `measured`, 2026-12-19.
- Indoors the receiver sends its satellite lists (GSV) with 0 satellites in each, and GGA with quality 0. `measured`, 2026-12-19. A run outdoors gave no fix in several minutes; what it heard there was not read.
- Outdoors on 2026-12-19 the receiver had a fix with 11 to 12 satellites, once 4.5 s after a restart; the line above about a run with no fix is one run, not the receiver's limit. `measured`, from the console of that day.
- Quectel's note for the module: a delay of about 10 ms before every transfer; its sample code asks again up to 20 times when the module does not acknowledge; the transmit buffer is 4,096 bytes; "If user does not read the data on time, the transmitter buffer will be full and the I2C transmitter will enter sleep state", and any command over I2C wakes it; a sentence is written with `0xAA531000` and its length to 0x50, then the text to 0x58, after reading the free room with `0xAA510004`. `source`: [LC26G (AB)&LC76G Series I2C Application Note V1.0](https://quectel.com/content/uploads/2024/02/Quectel_LC26GABLC76G_Series_I2C_Application_Note_V1.0.pdf), read 2026-12-19. A version 1.2 exists and was not read.
- Users report that the module stops answering after a pause of more than a minute and answers again after a write, and that after an aborted transfer one byte read from 0x54 and from 0x58 helps. `source`, not the maker's word: [Quectel forum, "LC76G No NMEA messages over I2C"](https://forums.quectel.com/t/lc76g-no-nmea-messages-over-i2c/27337), read 2026-12-19.
- The receiver did not answer a probe in the first half second of one start in several. `measured`, 2026-12-19.
- **Left unread, the receiver refuses the read of its answer, and has to be asked again.** `measured` on the board, 2026-12-25: with the processor held in its bootloader for three minutes (nobody reads the receiver), a build that tries each transfer once got 0 sentences in every ten looks afterwards, for as long as it ran, also after the plug was pulled and after a restart of the power: the question at 0x50 was acknowledged and the read at 0x54 was not (`ESP_ERR_INVALID_RESPONSE`), in every look. A build that asks again as the maker's note says (10 ms before every transfer, up to 20 tries) had a fix 1.3 to 1.4 s after its start, three times out of three after the same three minutes; its wake sentence was taken at the first try, so the transfer that needs the second ask is the read. The receiver had been silent since the afternoon's trial builds, each of which left it unread while an image was written. How many tries the read needs was not counted.
- The codec is an ES8311 at 0x18 with I2S on MCLK 42, BCLK 9, WS 45, DOUT 8, DIN 10, and the amplifier is switched by GPIO 46, high for on. `source`: the same package. `measured`: tones were heard, 2026-12-19.
- The ESP32-S3 has a 2.4 GHz radio only. `recalled`.

## Memory for Wi-Fi beside Bluetooth

- With Bluetooth (NimBLE), the codec and the receiver running, 32,884 bytes of the chip's own RAM were free, the largest piece 24,576: `esp_wifi_init` failed (`esf_buf_setup_static: alloc eb fail`), and the panel's transfers failed after it. `measured`, 2026-12-19.
- The display's two send buffers of 40 lines held 74,560 bytes of it. At 20 lines 70,456 bytes were free before Wi-Fi and 39,416 after it started as a station with 2 static receive, 4 static transmit, 8 dynamic receive and 8 management buffers, no AMPDU, no soft access point, and its code in flash. `measured`, 2026-12-19. The owner saw no slower slide with the smaller buffers; no frame time was measured.
- Wi-Fi's own store in NVS did not work in the port's 24 KB NVS partition, which holds the phone's pairing: the network is kept under a namespace of the board's instead, and Wi-Fi keeps its settings in RAM. `measured`, 2026-12-19.
- A fresh configuration from `sdkconfig.defaults` took 16 static receive buffers where an older build directory had 2: compare a fresh configuration before trusting the defaults. `measured`, 2026-12-19.
- One HTTPS request to Open-Meteo with ESP-IDF's certificate bundle took 3 KB of a task stack that lies in the external RAM and left 32,576 bytes of the chip's own RAM free. `measured`, 2026-12-19, with a place that is not the wearer's.
- The chip's AES and SHA units need its own RAM that DMA can reach: AES a copy of each TLS record (`esp_aes_process_dma_ext_ram`), SHA its context (`psa_crypto_driver_esp_sha.c`). The 14 KB that `MALLOC_CAP_INTERNAL` counts as free are not that RAM: of the kind DMA reaches 6 KB are free at rest, 768 bytes and less while a connection is made, and 8 bytes were the least ever seen in a minute with three connections. With the hardware on, and a screen open, the calendar's answer broke off with `esp-aes: Failed to allocate memory` in 3 of 3 starts. With `CONFIG_MBEDTLS_HARDWARE_AES=n` alone it came in 3 of 3, and in a fourth start of a later image the handshake failed with -0x008D (PSA: insufficient memory). With `CONFIG_MBEDTLS_HARDWARE_SHA=n` too it came in 6 of 6. The speed of the software was not measured. [measured, 2026-12-24]
- The panel cannot be sent to from the external RAM at this bus speed. The two send buffers are 37,280 bytes of the chip's own RAM (`sending`, `sending_too`: the largest symbols of the image by far; next are two tables of 3.5 and 3.3 KB), and ESP-IDF 6.3 can hand the bus a buffer in the external RAM (`psram_dma_direct` of `esp_lcd_panel_io_spi_config_t`, `SPI_TRANS_DMA_USE_PSRAM`; with no flash encryption the driver asks no alignment of it). A trial image chose the buffers by a console line: with the buffers in the external RAM the first frames of a map drag ended with `spi_master: DMA TX underflow detected` and the panel took no piece after it, at 80 MHz on four data lines with the external RAM at 80 MHz. Sending the kept frame itself was not reached. In the same run a whole frame of 466 lines took 15.5 ms from the scan pulse to the last piece with the buffers in the chip's own RAM, 9.1 ms of it the copy into them, so a frame fits one scan of 16.7 ms with about 1 ms to spare: one buffer instead of two, or a slower bus, would not. `measured`, 2026-12-25, one run, a driven finger.
- `measured` on the board, 2026-12-25: of the chip's free RAM about 7.8 KB is a part DMA cannot reach (11,540 bytes free in all against 3,752 that DMA reaches, with 2 KB held for a trial), and while a connection over Wi-Fi lasts the reachable part falls to 48 bytes, the largest piece 20. ESP-IDF's card driver takes one sector (512 bytes) of it for each read and write into memory the bus cannot reach, and fails when there is none (`allocate_dma_buf` in `sdmmc_cmd.c`; it moves one sector at a time unless the host names a chunk size): with the map open during a fetch 110 reads failed in 65 s and no fetched tile was stored. A buffer of one sector given to the host once (`sdmmc_host_t::dma_aligned_buffer`) ended it: three restarted runs with drags to ground not seen before had no card error and the tiles on the card grew from 237 to 272. The watch's RAM line and start check counted all free RAM until then, and so never showed it.
- Flash encryption in release mode and NVS encryption by HMAC each burn eFuses, which cannot be undone. `summary`, 2026-12-19. The network's password is therefore kept unencrypted until the owner decides otherwise.
- ESP-IDF 6 ships `esp_http_client`, `esp_wifi`, `esp-tls` and `mbedtls`, and no cJSON. `summary`, 2026-12-19; the first four `measured` by the build.

## The time of day: SNTP

- ESP-IDF's `esp_netif_sntp` asks a server over SNTP and sets the system clock; by default it asks again every hour, and first after a random wait of up to 5 s. `source`: `esp_netif_sntp.h` and lwIP's `Kconfig` in ESP-IDF, read 2026-12-23.
- SNTP gives the universal time and no time zone. `recalled`. The weather's answer with `timezone=auto` carries the zone of the place as `utc_offset_seconds`. `recalled`, 2026-12-23.
- The names of `pool.ntp.org` are not for a program's default: the project gives a vendor zone to those who ask, open source projects too. `summary`, 2026-12-23: [The NTP Pool for vendors](https://ntppool.org/vendors).
- `time.cloudflare.com` is a free public time server that any device may be pointed at. `summary`, 2026-12-23: [Cloudflare Time Services](https://www.cloudflare.com/time/). Its terms of use were not read.
- SNTP is not authenticated: whoever controls the network can tell the watch a wrong time. `recalled`.

## Weather: Open-Meteo

- `https://api.open-meteo.com/v1/forecast?latitude=..&longitude=..&current=temperature_2m,weather_code&daily=temperature_2m_max,temperature_2m_min&forecast_days=1&timezone=auto` answers about 550 bytes of JSON: `"current":{...,"temperature_2m":7.6,"weather_code":2}` and `"daily":{...,"temperature_2m_max":[9.6],"temperature_2m_min":[7.6]}`, each after a `..._units` object with the same keys. `measured` from a desk, 2026-12-19.
- The current weather has an interval of 900 seconds. `measured` in the same answer.
- Free for non-commercial use, 10,000 calls a day, data under CC BY 4.0; its logs with coordinates are kept 90 days. `summary`, 2026-12-19. The wording of the attribution it asks for is not confirmed: the page shows `OPEN-METEO.COM` until it is.
- The sky is a code of table 4677 of the World Meteorological Organization: 0 clear, 1 to 3 partly cloudy to overcast, 45 and 48 fog, 51 to 67 drizzle and rain, 71 to 77 snow, 80 to 82 showers, 85 and 86 snow showers, 95 to 99 thunderstorm. `recalled`.

## Map tiles: OpenStreetMap (no request sent yet)

From the [Tile Usage Policy](https://operations.osmfoundation.org/policies/tiles/) of the OpenStreetMap Foundation. `source`, read 2026-12-19; the page shows no date or version.

- The address is `https://tile.openstreetmap.org/{z}/{x}/{y}.png`, over HTTPS only; it should not be hard-coded where it cannot be changed without new software.
- The User-Agent names the application, distinct and stable; a contact address in it is optional. A library's default name is blocked, and so is the name of another application or of a browser. A native application sends no Referer.
- Caching: the server's caching headers are honoured (Cache-Control, Expires, ETag), or each tile is kept at least 7 days; no `no-cache` request by default; an expired tile is asked for with `If-None-Match` or `If-Modified-Since`; a view shown again comes from the local cache.
- Only tiles a person is viewing are fetched, with a modest look-ahead: no prefetch, no "download for offline", no background job, no archive of tiles. Offline use is not permitted on this server.
- The attribution "(c) OpenStreetMap contributors" is shown clearly on the map, typically at the bottom right, never hidden beneath the interface or behind a switch.
- The [Attribution Guidelines](https://osmfoundation.org/wiki/Licence/Attribution_Guidelines) of the Foundation (adopted 2021-06-25, page edited 2026-09-10) say more than the tile policy: "(c) OpenStreetMap" without "contributors" is an accepted form; any corner of the map will do, or a place beside the map, or a splash screen at the start; the line may fade or collapse after five seconds or at the first move of the map, if the licence can still be found (an "i" key, an About entry); it must be easily readable (font, size, colour, contrast); where no link is possible, the address `https://www.openstreetmap.org/copyright` is shown somewhere easy to find. No shorter form such as "OSM" is named, and there is no exception for a small screen. `source`, read through a summary of the page, 2026-12-20.
- No approval is needed, there is no guarantee, and access may be blocked without notice. No limit of connections or requests is stated; HTTP/2 is recommended.
- So for the watch: the nine tiles around the place are a view and its look-ahead; tiles kept only in RAM are asked for again after every restart, which the caching rule does not allow for long: a store that survives a restart (SD card or flash) is needed before the map is used daily.
- Since 2026-12-22 the watch stores each fetched tile on the card (`tiles/<zoom>/<x>/<y>.png`) and reads it from there before it asks the server. A tile fetched more than 7 days ago, or at a time the watch did not know, is asked for again at its next view with `If-None-Match` and the MD5 of the stored file (below). The store holds 256 MB, and the tile shown longest ago goes first; `tiles/INDEX.BIN` keeps both times and is made again from the files when it is missing.
- The re-check of a stored tile, `measured` 2026-12-29. With `If-Modified-Since` the tile server answered 200 and the whole file each time: on the board, a trial image whose tiles were due after one minute asked for the nine tiles in view and got nine answers of status 200 (9.8 to 30.8 KB each), none 304. From the desk, one tile's answer carried `etag`, `cache-control: max-age=..., stale-while-revalidate=604800` and `expires`, and no `last-modified`; `If-Modified-Since` with the time of the request got 200 and 31,149 bytes, `If-None-Match` with the tile's `etag` got 304 and no bytes. The `etag` was the MD5 of the file's bytes as 32 small hex digits in quotes (one tile compared; mod_tile, which serves these tiles, is not read for it: `recalled`). So the watch keeps no mark: it works the MD5 out of the stored file with the chip's ROM routine and sends it. The same trial with this change: 17 answers of status 304 with 0 bytes and one tile of status 200 (23.8 KB). If a server marks its files another way, the mark never matches and the tile comes whole, as before.
- Tiles follow the "slippy map" arithmetic (Web Mercator, 256 pixels, 2^zoom tiles each way); at latitude 52 a pixel of zoom 15 is about 2.94 m and of zoom 16 about 1.47 m. `summary`, 2026-12-19; the arithmetic `measured` against the formulas in `examples/watch/tests/tiles.cpp`.

## Decoding a tile on the board

`measured` 2026-12-19 on the ESP32-S3-Touch-AMOLED-1.75, five rounds, with Wi-Fi joined, Bluetooth on and the watch drawing.

- The file: an invented street map of 256 x 256 pixels, 14,398 bytes, eight bits with a palette of 64 colours, two IDAT chunks, the five filters in turn. A real tile was not used: no request has gone to OpenStreetMap.
- The decoder: the chunks are read in place, the inflate routine is `tinfl_decompress` of the chip's ROM (`esp_rom`, `miniz.h`), each row has its filter taken off and is written as RGB565 into the caller's rows.
- Time: 15.1 to 16.0 ms for the picture, in a task of the lowest priority above idle.
- Working memory: 44,360 bytes of external RAM while it runs (the window of 32 KB, the routine's state and two rows), all given back; 1,808 bytes of stack. The 131,072 bytes of pixels are the caller's.
- Flash: 2,242 bytes of code (the image grew by 16,640 bytes, of which 14,398 are the test file).
- The pixels equal the ones the script that made the file worked out (one sum over all bytes).
- LVGL's own PNG decoder was not measured: it makes the whole picture with four bytes a pixel (262,144 bytes) in LVGL's heap, which is 110,592 bytes on this board.
- So nine tiles decode in about 0.14 s, the network is the slow part, and a decoder that writes whole rows is the caller the picture's `row(y)` is for.

## A dark map from the same tiles

- The owner's decision, 2026-12-21: the dark map is made on the watch from the same tiles, with the lightness turned round and the hue kept. No other tile provider is asked.
- State on 2026-12-25 (`source`): nothing of it is wired. The menu of the map has no DARK key, `watch::settings` has no value for it, and `png_rows` of the port turns the palette into RGB565 itself.
- Turning the lightness of HSL round adds `255 - largest - smallest` to each channel, so the rule is whole numbers, and applied twice it gives the first colour again (`measured` over 636,056 colours, `tests/color_rule.cpp`). In a lightness that follows the eye, such as Oklab's, the result can leave sRGB and would have to be cut, so the way back is not exact. That form was not built.
- The tokens `map-ground` #f2efe9 and `map-check` #d9d0c9, the colours of the land and the buildings, become #16130d and #362d26, and the water #aad3df of our invented town #204955 (`measured`). White roads become black, darker than the land around them.
- The time the rule takes on the board was not measured. A tile has a palette (64 colours in the test file above), so the rule runs once for each of those and not for each of the 65,536 pixels.

## The first real tiles

`measured` 2026-12-20 on the board, indoors with no fix, so the place was the observatory of Greenwich and not the wearer's.

- The watch asked tile.openstreetmap.org for the nine tiles of zoom 15 around the place, as "ReflectWatch demo", over one connection, when the map was opened by hand. The owner's photo shows the nine tiles joined with no seam, the park and its street names readable, and the dot on the observatory.
- The console's lines of that fetch were not read (nothing listened then), so the bytes of the answers and the time the nine took are `not measured`.
- In ten minutes with Wi-Fi joined and no fetch, the link to the iPhone was not lost once. It has not been watched during a fetch.

## A request for a tile with no answer

`measured` 2026-12-21 on the board, from its console: indoors, Wi-Fi joined, the iPhone linked.

- The map was opened by hand about a minute after a restart. The connection to tile.openstreetmap.org was not made twice in a row, 40 s apart: ESP-IDF's `esp-tls` gave up each time after the 10 s a request may take ("select() timeout"). The third try, 30 s after the second, brought the nine tiles in 5.2 s.
- The station kept its address the whole time: the console has no "offline" line. On the same day, requests made 5 to 15 s after the network was joined were answered at once, three times.
- The cause is `not established`. The signal was not logged then, and whether the link to the phone was busy is not known; the watch has one radio for both, and a fetch has not been watched beside the phone's link. A miss with no answer now says how strongly the network is heard, for the next time.
- The map waited 30 s after each miss, so it showed its ground for 83 s. Since then a miss with no answer is asked for again after 2 s, then after twice as long each time up to 30 s, and a miss the server answered waits 30 s at once (`tile_misses` in `examples/watch/tiles.hpp`, checked in `examples/watch/tests/tiles.cpp`). The tile policy states no limit of requests; the short wait is ours, so that a connection which fails at once is not tried in a loop.

## A map that turns and zooms: what the board draws

`measured` 2026-12-20 on the board (ESP32-S3 at 240 MHz, panel of 466 x 466, the nine tiles of 256 px in external RAM), with a trial build that is in no branch. The frames are the whole frames the display handed its panel, counted over two seconds.

| What the map does | How | Frames a second |
|---|---|---|
| Slides | the sheet's `.x` and `.y` follow a state | about 21 |
| Zooms | each image's `.scale` follows a state, pivot at the sheet's centre | 5.6 to 7.3 |
| Turns | each image's `.rotation` follows a state, same pivot | 3.5 to 5.0 |
| Turns and zooms | both | 4.3 to 6.6 |

- LVGL's own transform of an image is four to six times too slow here for a map that follows two fingers.
- One frame of 466 x 466 composed straight from the nine tiles by a loop of our own (nearest pixel, fixed point of 16 bits, source and target in external RAM, nothing shown): 28.7 to 32.1 ms plain, 30.9 to 32.3 ms turned by 30 degrees, 25.9 to 26.5 ms at a scale of 1.5, 35.0 to 35.7 ms turned by 45 degrees at a scale of 0.78. Six runs each. That is the time of composing alone; handing the frame to the panel comes on top and was not measured with it.
- The nine tiles of zoom 15 were fetched, decoded and placed 4.4 s after the map was opened (one run, the console's times of "the map is open" and "the map is placed").

## The card slot of the board

From the [board's page at Waveshare](https://www.waveshare.com/wiki/ESP32-S3-Touch-AMOLED-1.75). `source` for the pins, read 2026-12-19; the rest of the page came as a `summary`.

- The pins, from the table of the example `07_LVGL_SD_Test`: CS on GPIO41, MOSI on GPIO1, MISO on GPIO3, SCK on GPIO2. The same example is said to drive the card with SDMMC, so the three lines may be the command, the data and the clock of a one-bit SDMMC bus: the schematic decides, and it has not been read.
- An ESP-IDF example `04_SD_MMC` mounts the FAT file system of the card. The page states no limit of the card's size and says nothing of exFAT.
- Nothing is stated about pins or a power switch shared with the I/O expander, the codec or the display; the summary has "power control initialization may also be required" for "specific chips" without naming one.
- Measured on the board, 2026-12-21, with a card the owner put in (14,832 MiB, FAT32): one-bit SDMMC with the clock on GPIO 2, the command on GPIO 1 and data line 0 on GPIO 3 mounts in 43 ms, with GPIO 41 (the card's fourth data line) held high. A test file of 64 KiB was written in 54 ms and read back in 35 ms, compared equal and deleted. Mark: measured. The watch never formats a card: when the mount fails the console says why and the card is formatted as FAT32 on a computer.


### The picture turned by a quarter

- The panel's controller turns the picture itself: the driver `esp_lcd_co5300` has `esp_lcd_panel_swap_xy` and `esp_lcd_panel_mirror` for the bus of the board since [v2.1.0](https://components.espressif.com/components/espressif/esp_lcd_co5300/versions/2.1.0/changelog). Exchanged and mirrored in x, the picture is upright with USB-C at 6 o'clock. Seen by the owner on the board: turned and not mirrored, and a page that slides moves smoothly. Mark: `measured`, 2026-12-24. The watch composes and sends a frame as before, so nothing is spent on the turn.
- The glass begins at column 6 of a memory of 480 columns, by the vendor's start-up commands (columns 6 to 471). Turned, the picture's lines go to these columns from the far end, so the gap of the lines is 480 - 466 - 6 = 8. With a gap of 6 a black line stood near the edge of the glass; with 8 the owner sees none, and touch follows the finger. Mark: `measured`, 2026-12-24.
- **Turned, a piece of a frame must not cross the last line of the controller's memory.** The memory has 466 lines and the glass begins at line 8 of it, so screen line 458 is the first past the memory's end. The controller takes a piece that begins there, but a piece that begins before it and ends after it goes on at its own first line: a strip of 20 lines from line 440 put what belonged to lines 458 and 459 on lines 440 and 441, and left 458 and 459 as they stood. On the torch page that was a dark line with a white middle some twenty lines above the lower edge (line 458 of the white disc is narrow), and a coloured line at the edge. `measured` with the laptop's camera, 2026-12-25: pairs of lines sent one by one from 380 to 465 all lay in place, the last three too; the whole screen sent in strips of 20 showed the first lines of the strip from 440 wrong; the owner's photos of the face and the torch show the two lines. The port now ends a piece at line 458 or begins it there (`lines_of_a_part`). Seen with the same camera on the torch page, one image after the other: without the cut the dark line with the white middle and the green line at the edge, with it neither.
- The case is why: its battery and its antenna lie at 9 and 3 o'clock, where USB-C, the card and the buttons were.

### Two fingers on the board's touch chip

Measured on the board, 2026-12-20, with a local trial build; mark: measured.

- The vendor's driver of the CST9217 (`waveshare/esp_lcd_touch_cst9217`, the version the port pins) keeps one point: `CST9217_MAX_TOUCH_POINTS` is 1, it reads 10 bytes of the report and cuts the count to 1. `esp_lcd_touch_get_data` asked for two points gave one in each of about 27 touches.
- The chip itself reports two. Read raw from register 0xD000 with room for two points (15 bytes: five bytes of the first point, the count in byte 5, the acknowledge 0xAB in byte 6, the second point from byte 7 in the layout of the first), the count was 2 while two fingers were down (25 changes between 1 and 2 in 90 s, never 3), and the second point had the status of a touch (6).
- The two points follow the fingers: in a pinch the distance went from about 175 px to about 350 px and back, several times, in steps of a few pixels between reports; in a twist the line between them turned from lying flat (-264, 7) to standing (-5, -277).
- The order of the two points is not fixed between touches: the same pair came as (-220, 64) and as (221, -70), so a gesture is worked out from the pair, not from "the first finger".
- Not measured: how near two fingers may be before the chip joins them, and the rate of the reports with two fingers.

What follows: two fingers on this board need the report read by the port itself, or a driver that keeps two points; the vendor's driver as pinned cannot give them.


## A widget the program paints, on the board

Measured on the board, 2026-12-21, with a local trial build that was never merged; mark: measured. A prototype painter drew the map's sheet in the draw event straight into LVGL's band of 80 lines of swapped RGB565 (format 27, 466 x 80), with the clock, the dot and the credit as widgets on top and nine real tiles. Each phase ran 4 s.

| Phase | Every pixel: frames a second (ms painting a frame) | Every second pixel, twice |
|---|---|---|
| still | 12.5 (52.7) | 21.9 (17.6) |
| pan | 12.5 (52.7) | 21.5 (17.7) |
| pinch, 128 to 512 | 12.7 (51.8) | 21.9 (17.5) |
| twist, a full turn | 10.6 (67.1) | 18.9 (25.8) |
| twist at size 160 | 10.4 (69.9) | 17.3 (30.7) |

- A frame costs about 28 ms beside the painting (the widgets on top and the send of six bands), so 15 frames a second leave the painter 38 ms.
- The prototype looked a tile up for each pixel and swapped the bytes in a second pass, so it is slower than the loop of 2026-12-20 (26 to 36 ms for a turned, scaled frame). Its timer began before the wait for LVGL's own tasks of the layer: the 52 ms are not known to be the row loop alone.
- The first run wrote four bytes a pixel into the band of two bytes and the board restarted in a loop. A feature that hands a program the rows must give them in a pixel type the program names and convert, or refuse.

## MP3 decoding on the board

- `esphome/micro-mp3` 0.6.1 (Apache 2.0, a fixed-point decoder from OpenCore) is the decoder the owner chose, from [Espressif's component registry](https://components.espressif.com/components/esphome/micro-mp3); it takes its state from the external RAM when the project asks (`CONFIG_MICRO_MP3_PREFER_PSRAM`). `source`: its `README.md`, `Kconfig` and header as downloaded by the build, read 2026-12-23.
- Its own benchmark gives 0.076 of real time on the ESP32-S3 at 240 MHz. Mark: `summary`, 2026-12-23. Not measured on this board yet: the console says the milliseconds of decoding per second of sound every ten seconds while a song plays.

## Joining a new Wi-Fi network

All of it from 2026-12-23.

- While the station joins a network, `esp_wifi_set_config` answers `ESP_ERR_WIFI_STATE` and `esp_wifi_scan_start` fails: "the connecting has higher priority than the scan" ([header](https://github.com/espressif/esp-idf/blob/v6.0/components/esp_wifi/include/esp_wifi.h), [station scenarios](https://github.com/espressif/esp-idf/blob/v6.0/docs/en/api-guides/wifi-driver/station-scenarios.rst)). Mark: `source`.
- Measured on the board: a program that connects again at once after every end loses the race against its own `esp_wifi_disconnect`. With 20 ms between the two calls, as a write to the flash takes, the new network was refused with 0x3006 three times out of three. Set in the event that tells the end, it was taken every time, and the event comes within 5 ms, also in the middle of a try. A try for a network that is absent takes 4.8 s and ends with reason 201.
- Measured on the board: a search takes 3.4 s and its list of 4 networks 150 bytes of the chip's own RAM, with 22 KB free and the largest piece at 14 KB. The link stays.
- Measured on the board, in the watch: a look before every join brings the watch online 9.5 s after a start, against 4.6 s when it joined its one network without a look. A look leaves 19 KB of the chip's own RAM, 11 KB at the lowest. Keeping the networks in the task of the events left 656 of its 2304 bytes of stack, so it has 3328 now.
- No RAM figure for an access point beside the station and Bluetooth was found. It is compiled out today. The access point follows the station to its channel ([overview](https://github.com/espressif/esp-idf/blob/v6.0/docs/en/api-guides/wifi-driver/overview.rst)). Mark: `source`.
- Espressif's `network_provisioning` over Bluetooth starts a NimBLE host of its own with no input or output capability, and ends the host afterwards ([protocomm_nimble.c](https://github.com/espressif/esp-idf/blob/v6.0/components/protocomm/src/transports/protocomm_nimble.c)): it does not fit beside the bonded link to the phone. Mark: `source`.
- Apple's [Wi-Fi Infrastructure](https://developer.apple.com/documentation/wifiinfrastructure) shares the iPhone's networks with an accessory through an app, from iOS 26.2, for an account registered in the EU and a device within it. Mark: `source`.
- Easy Connect names only "some Android smartphones with Android 10 or higher" ([Espressif](https://docs.espressif.com/projects/esp-idf/en/v6.0/esp32s3/api-reference/network/esp_dpp.html)). Mark: `source`. Nothing was found for the iPhone. Safari has no Web Bluetooth ([WebKit](https://bugs.webkit.org/show_bug.cgi?id=101034)). Mark: `summary`.
- An iPhone's hotspot has the switch "Maximize Compatibility" ([Apple](https://support.apple.com/en-us/111785)). Mark: `source`. That it means 2.4 GHz, which is all this chip hears: `summary`.
- Watches with a phone's app use the phone as the keyboard; Apple Watch also takes the password on the watch, and joins no network with a login page ([Apple](https://support.apple.com/guide/watch/connect-to-wi-fi-apdff5efc8fb/26/watchos)). Mark: `source`.

## The battery

- The power chip AXP2101 answers at 0x34 on the board's I2C bus. Its kind is 0x4A in register 0x03. Bit 3 of register 0x00 says that a battery is there, bits 7 to 5 of register 0x01 are 1 while it charges, 2 while it drains and 0 at rest, and register 0xA4 is the charge in percent. Sources: [AXP2101Constants.h](https://github.com/lewisxhe/XPowersLib/blob/master/src/REG/AXP2101Constants.h) and [XPowersAXP2101.hpp](https://github.com/lewisxhe/XPowersLib/blob/master/src/XPowersAXP2101.hpp) of XPowersLib. Mark: `source`, 2026-12-23; `summary` for register 0x03 and for how the library reads the percentage.
- XPowersLib gives no percentage when no battery is there. The range of the register is not stated there: the board takes more than 100 as no reading.
- The charge: register 0x62, bits 4 to 0, is the current in the constant phase (9 is 300 mA), and register 0x64, bits 2 to 0, the voltage it ends at (3 is 4.2 V). The [datasheet V1.0](https://files.waveshare.com/wiki/common/X-power-AXP2101_SWcharge_V1.0.pdf), 6.7.1, gives both as the defaults. The firmware writes them at every start all the same and reads them back, because 300 mA is what the cell must stand, and a default is nobody's promise. Mark: `source`, 2026-12-24.
- On the board the chip took both values: 0x62 read 0x09 and 0x64 read 0x03 (`measured`, 2026-12-24, with no battery). The start before had written them, so this says nothing about the defaults. No charge was watched yet.
- The battery's socket has two pins at a pitch of 1.25 mm, and the board's print beside it says "+" and "-": with the socket at the upper edge and USB-C at the right, seen from the back, plus is the left pin. Read from the numbered [photo of the product page](https://www.waveshare.com/esp32-s3-touch-amoled-1.75.htm). The schematic V1.1 shows no protection against a reversed cell, and the plugs sold as "JST 1.25" come wired either way: measure the plug before it goes in. Mark: `source`, 2026-12-24.
- Bit 1 of register 0x10 restarts what the chip feeds: "Restart the SoC System, POWOFF/POWON and reset the related registers", cleared by the chip itself; bit 0 is the soft power-off, and bit 2 lets 16 s on the power key shut the chip down (off by default). `source`: the [datasheet V1.0](https://files.waveshare.com/wiki/common/X-power-AXP2101_SWcharge_V1.0.pdf), 6.13.2.7 and 6.5.4.3, read 2026-12-25; XPowersLib writes the same bits in `reset()` and `shutdown()`. How long the outputs stay off is not stated. `measured` on the board, 2026-12-25, with USB power and no battery: 0.1 s after the bit was written the USB port was gone, 0.8 s later it was back, the watch started, and the motion chip had lost its count of steps, which a restart of the processor alone keeps. The limits of the charge in registers 0x62 and 0x64 stood as written before, so the chip's own registers are not all put back. The satellite receiver, silent before, was silent after.
- 300 mA is half the capacity of a 600 mAh cell in an hour, the usual standard charge. A smaller cell needs a smaller step. Mark: `estimate`, 2026-12-24.

## Steps

- The motion chip QMI8658 counts steps by itself. Its registers, the two commands that set the counter (0x0D, twice) and a setting for walking are in [SensorLib](https://github.com/lewisxhe/SensorLib/tree/master/src/sensor/imu/qmi8658) (MIT): 50 samples in a window, 100 mg from peak to peak, a peak of 116 mg, a step within 2 s and not before 0.3 s, 8 steps in a row before the count begins. The count is three bytes from 0x5A. Mark: `source`, 2026-12-23.
- SensorLib's example keeps the gyroscope on beside the accelerometer, as the vendor's code does. The board runs the accelerometer alone, at 125 samples a second and 4 g.
- Measured on the board, 2026-12-23: the chip answers with its kind 0x05, takes the setting, and counts on while the board restarts. At rest it reads 1.16 g, a constant offset that is not corrected. Whether it counts a walk was not measured yet.

## The wrist

Measured on the board, 2026-12-25, with the watch held in each pose (the motion chip's pull along its three axes in thousandths of g, read once a second; the chip's own offset is not corrected):

| Pose | x | y | z |
|---|---|---|---|
| Flat on a desk, glass up | -23 | -40 | -1158 |
| On the wrist, looked at | 45 to 135 | 180 to 240 | -1066 to -1105 |
| The arm hangs | 35 to 90 | -1092 to -1142 | -148 to -240 |
| Glass towards the floor, tilted | -253 to -296 | -378 to -453 | 749 to 798 |

- At rest an axis wanders by about 3 between two reads.
- The rule taken from it: the wrist is looked at when z is under -700 and turned away when it is over -450, and stays what it was between the two; the watch lies still when no axis has moved by more than 30 for a second (`ports/esp32s3_amoled_175/board/wrist_seen.hpp`). How long a watch must lie still before its screen rests is the program's (a minute on the watch).
- Driven over the console on the board, 2026-12-25: told that the arm is down, the screen was dim 0.2 s later and off 10.2 s after that; told that the wearer looks, it was lit 0.2 s later. The chip is read every 200 ms. Not measured yet: a real arm that is raised, and how much energy the rest saves.

## A route from a service, 2026-12-23

What the watch would need: one route at a time, a few times a day, on foot or by bike, with the turns and the names of the streets. The pages were read by an agent on 2026-12-23 (`summary`), and no route was asked for. The usage policy of FOSSGIS, which runs two of the three services, refuses programs; it was read on 2026-12-24 (below).

| | OSRM at FOSSGIS | Valhalla at FOSSGIS | openrouteservice |
|---|---|---|---|
| Read | [about page](https://routing.openstreetmap.de/about.html), [wiki](https://github.com/Project-OSRM/osrm-backend/wiki/Demo-server) | [README](https://github.com/valhalla/valhalla), [discussion 3373](https://github.com/valhalla/valhalla/discussions/3373) | Nothing: its pages of terms and plans showed no text |
| Key or account | None named | None named | Not found |
| Limit | One request a second, no heavy use, non-commercial | One call a second for each user and 100 in all (2021); "a lot stricter now", bursts of 10 (2026) | Not found |
| What it asks for | A valid User-Agent, the attribution, a link "fix the map" | For a program given to others: a note to the maintainers and a header `X-Client-Id` | Not found |
| On foot, by bike | Both, worldwide | Both (asked on 2026-12-24) | Not found |
| Turns with street names | Not checked for the server | Yes (asked on 2026-12-24) | Not found |
| What is kept | The request, in the server's log; for how long is not said | Not found | Not found |

A request holds the exact place and the destination. The rule of the watch is that the exact place does not leave it, so a service is named to the owner and approved before the first request.

**Decision of 2026-12-24.** The owner chose Valhalla at FOSSGIS (`valhalla1.openstreetmap.de`), for walking and cycling, with the place in the middle of the map as the destination.

What the [terms of use of FOSSGIS](https://www.fossgis.de/arbeitsgruppen/osm-server/nutzungsbedingungen/) ask of a program that uses its routing servers (`read`, from a copy the owner saved, 2026-12-24):

- One request a second at most, and two connections at most. No mass download.
- A User-Agent that names the program; the one of a library is not enough.
- The attribution, with a link to <https://www.openstreetmap.org/fixthemap>. Where a link is not possible, the text "Data: (c) OpenStreetMap contributors (ODbL), Graphics: CC-BY-SA", with the copyright sign, is sufficient.
- The address of the service should not be fixed in the program, because the service may move or end.
- Commercial use only where the service is no substantial part of the offer. The permission can be taken back at any time, and nothing promises that the server answers.
- A program in a store names an e-mail address of its operator there.

How long a request is kept is in the privacy policy, which was not read.

What the server answers (`measured`, 2026-12-24, three requests between public places in London): the request fits a plain GET, `/route?json=...`, and gives the same bytes as the POST of the documentation. A walk of 0.9 km came as 4.6 KB with 59 points and 18 maneuvers, a ride of 9.8 km as 10.0 KB with 862 points and 25 maneuvers. The line is an encoded polyline of six digits, and the kinds of maneuver are numbers ([API reference](https://valhalla.github.io/valhalla/api/route/api-reference/), read in the repository's `docs/docs/api/route/api-reference.md`). Many turns of a park or a crossing have no street. A street that turns into another one has names of its own for its beginning.

On the board (`measured`, 2026-12-24, places of the trial in central London, nothing of a real position): the server refuses TLS 1.2 with an alert (-0x7780; `openssl s_client -tls1_2` gets no cipher either), so the watch needs `CONFIG_MBEDTLS_SSL_PROTO_TLS1_3=y`. A walk of about 1 km came as 7,811 bytes with status 200, and a goal in the ocean as 129 bytes with status 400. The fetching task left 6,592 bytes of its 12 KB of stack unused.

## A route drawn over the map, on the board

`measured` on 2026-12-24 with `crui::collage_line` over the nine tiles of the map, the line 8 px wide with an edge of 2 px, and a finger and two fingers driven over the console (a drag of 190 px and a twist of a quarter, 2.5 s each, moments of rest included). The points of the line lay in the chip's own RAM in this run; since then they lie in the external RAM, and that was not measured yet.

| Line | Drag, frames a second | Twist |
|---|---|---|
| none | 17.2 | 13.9 |
| 200 points | 14.5 | 13.8 |
| 4000 points, each looked at for each band | 8.0 | 6.6 |
| 4000 points in blocks of 32 with the box each covers | 13.1 | 11.7 |

Two more findings of the same day:

- The place of 4000 points in the pixels of the map took 221 ms with `watch::point_of`, which counts in double: the chip has a unit for float only. A parabola around a point that is worked out exactly gives the same to within a pixel in 3 to 5 ms (`watch::points_of_a_way`).
- ESP-IDF moves only zeroed data to the external RAM (`extram_bss` in `linker.lf`). One member of the line with a default that is not zero put all of its 34 KB into `.data`: into the chip's own RAM, and as many bytes into the image.

## The chip's own RAM, 2026-12-26

Marks: `measured` on the board (Waveshare ESP32-S3-Touch-AMOLED-1.75, ESP-IDF 6.3), with the watch of main of that day.

| What | Number | Mark |
|---|---|---|
| The chip's own RAM that data and code share | 341,760 bytes | `measured` (`esp_idf_size` of `watch.map`) |
| Taken by the image before the settings below | 206,165 bytes, of which 105,831 are code that ESP-IDF keeps in RAM | `measured` |
| Free in use before | 4,088 bytes at least in a soak of 30 minutes | `measured` |
| Free in use after | 39,624 bytes at least in a soak of 30 minutes, 449 driven swipes, no restart | `measured` |

- Three settings move code out of the RAM: `CONFIG_BT_CTRL_RUN_IN_FLASH_ONLY`, `CONFIG_ESP_PHY_IRAM_OPT=n` and `CONFIG_SPI_FLASH_ROM_IMPL`. The image grows by about 120 KB of flash.
- `CONFIG_HEAP_PLACE_FUNCTION_INTO_FLASH` frees about 20 KB more and is not used: it turns `CONFIG_SPI_MASTER_ISR_IN_IRAM` off (the Kconfig of `esp_driver_spi` says so), and a whole frame of 466 lines then reached the panel in 17.5 ms in place of 15.6 ms. The panel shows a frame in 16.7 ms. `measured`, two images that differ in this setting alone, a drag of the map.
- Of the 15.6 ms, 9.1 ms are the copy of the frame from the external RAM into the two buffers the pieces are sent from.
- Not measured: the phone link while a setting is saved to flash, now that Bluetooth's controller runs from flash.
- LVGL's heap peaked at 52 KB of the 500 KB the board gives it (110 KB and four pools of 96 KB), over the face, the launcher and the map. `measured` (`lv_mem_monitor`).
- The main task used 5.5 KB of its 16 KB stack in that run. `measured` (`uxTaskGetSystemState`).


## Frames under a finger, 2026-12-30

Marks: `measured` on the board (Waveshare ESP32-S3-Touch-AMOLED-1.75, ESP-IDF 6.3) with the test image and the journey `motion_follows`: a driven finger, the frames the panel was handed, counted between the first and the last frame of each motion. Two runs of each image gave the same numbers.

| Motion | Frames a second | Frames | Mark |
|---|---|---|---|
| A page slides sideways, redrawn by LVGL (main of that day) | 21 | 6 | `measured` |
| A page slides sideways as pictures (pull request 542) | 52 | 14 | `measured` |
| The applications come up from the bottom edge, as pictures | 54 | 14 | `measured` |
| The grid of applications follows a drag | 28 to 32 | 23 to 26 | `measured` |
| The map of nine tiles follows a drag | 18 | 7 | `measured` |

- The first frame of a slide comes 97 ms after the swipe when LVGL redraws the pages, and 150 to 161 ms after it when two pictures are taken first.
- The pages did not slide as pictures on the watch although `display.slide_with` was set: a hidden pairing screen, the strip of the top edge and the navigator's strip for the way back stood beside the pages, and the rule counted widgets. Nothing said so. A print of the rule's inputs on the board (`usable 1 top 0 sys 0`, each level `3 (1 hidden)`) named it in one run.
- LVGL's period of 33 ms (`LV_DEF_REFR_PERIOD`, which nothing sets) is not the limit: the same image with 16 ms gave the same numbers. Sending a whole frame takes about 15 ms and never holds the drawing back. The grid and the map are limited by drawing: 33.9 ms between frames of the grid (215 changed lines), 46 to 54 ms for the map.
- A counter that divides the frames by the whole time of the gesture, with the wait before the first frame in it, said 18, 30 and 17: it errs low, and most for a short motion.
- The first frame of the applications coming up comes 185 ms after the swipe (two runs: 185 and 186 ms).
- A check for the fallback, `measured` on the desk and on the board: the journey expects `display.pictures_shown()` to rise in each page change. With the navigator's strip made visible again it fails on the desk (12 passed, 1 failed), and it passes on the board (16 passed, twice). A display of a plain frame lays the pictures into its frame (pull request 546), so the desk takes the same path.
- Not measured: the quick settings coming down from the top edge, which take the same path.

## The receiver's first fix after power, 2026-12-31

Asked because a route indoors waited for a fix (task: a hint of the time and the kept place).

- The LC76G's time to a first fix, from Quectel's specification of the module: cold 28 to 30 s with nothing given, 15 s with EASY (ephemeris the module predicts itself), 5 s with EPO (ephemeris fetched from a server); warm 2 s with EASY, hot 1 to 2 s. These are figures under open sky. `summary`, 2026-12-31, [LC76G Series GNSS Specification V1.1](https://quectel.com/content/uploads/2024/03/Quectel_LC76G_Series_GNSS_Specification_V1.1-1-1.pdf); the page itself was not read.
- Without power on the backup pin (V_BCKP) the module keeps neither its clock nor its ephemeris, and each power-up is a cold start. `summary`, 2026-12-31, from the hardware design of the L76, a sibling module ([manual](https://www.manualslib.com/manual/2527798/Quectel-L76.html?page=24)). Whether the board feeds the LC76G's backup pin was not established: the schematic is not downloaded.
- A reply on Quectel's forum says `$PAIR590` (a reference time) and `$PAIR600` (a reference place) help the first fix of an LC29H without a clock battery. Nothing confirms them for the LC76G; one user of an LC76G reports "Assist injection failed" for `$PAIR064` at power-up. `summary`, 2026-12-31, [forum, LC29HEA](https://forums.quectel.com/t/lc29hea-support-for-aiding-commands-to-improve-ttff-without-rtc-battery/55711), [forum, LC76G](https://forums.quectel.com/t/esp32-i-c-sending-pair-command-to-lc76g-ab-module-fails/51489). The exact fields are in the protocol specification of the LC26G, LC76G and LC86G ([V1.1](https://quectel.com/content/uploads/2024/02/Quectel_LC26GABLC76GLC86G_Series_GNSS_Protocol_Specification_V1.1.pdf)), which was not read.
- What follows for the watch: a hint of time and place cannot bring a fix indoors, where the receiver hears no satellite (measured 2026-12-19 and in the hardware check of 2026-12-30); outdoors it can save part of a 30 s cold start. The larger gain is EPO, which is a new outside service and needs the owner's word.
- The protocol specification V1.1 was read (2026-12-31, `fact`, [PDF](https://quectel.com/content/uploads/2024/02/Quectel_LC26GABLC76GLC86G_Series_GNSS_Protocol_Specification_V1.1.pdf)). It has no `$PAIR590`, no `$PAIR600` and no command that takes EPO data. What it has: `$PAIR010,<type>,<system>,<week>,<seconds>`, which the module sends at power-on to say which aid has run out (0 EPO, 1 time, 2 location); `$PAIR490,<0|1>` and `$PAIR491` for EASY and its state (0 not finished, 1 to 3 days of its own prediction); `$PAIR511`, which saves the navigation data from the clock's RAM to flash, "must be sent" after a change when the clock cannot stay powered; `$PAIR004` to `$PAIR007` for a hot, warm, cold and full cold start. How EPO data reaches the module is in an application note that Quectel's site did not give.
- The AGNSS application note V1.1 of 2024-12-25 was read (2026-12-31, `fact`, [PDF on Quectel's forum](https://forums.quectel.com/uploads/short-url/nqH6kIsArNWIwSxx6yurO2QzppT.pdf)). It names the LC76G (AB), which is the board's module (`$PQTMVERNO` answers `LC76GABNR12A05S`, 2025/09/25).
  - The host gives a time with `$PAIR590,<YYYY>,<MM>,<DD>,<hh>,<mm>,<ss>` (UTC, within 3 s) and a place with `$PAIR600,<Lat>,<Lon>,<Height>,<AccMaj>,<AccMin>,<Bear>,<AccVert>` (degrees with six decimals, metres; within 30 km); each is answered by `$PAIR001` and "needs to be sent every time after GNSS module reboots". All aid helps and none is mandatory.
  - EASY is on by default and GPS only: from the ephemeris the module received it predicts the orbits of the next 3 days, and the first fix then takes about 5 s in place of 30 (its figure 11). Its data is in the clock's RAM and reaches flash only with `$PAIR511`, which a module whose backup domain loses power must be sent.
  - EPO comes from `http://wpepodownload.mediatek.com/<file>?vendor=...&project=...&device_id=...`: the vendor, the project and a part of the device id are issued by Quectel's support, at most 20 requests a day for a device id, and "Quectel does not provide any Service Level Agreement for EPO files". A file of 6 hours (`QGPS.DAT`, `QG_R.DAT`) is sent as `$PAIR471` sentences (host EPO, lost at each restart); files of 3 to 14 days go into the module's flash by a binary protocol. So EPO needs an identity from Quectel first.
- At power-on the module says what it lacks (2026-12-31, `measured` on the board): `$PAIR010,1,-1` and `$PAIR010,2,-1`, a time and a place, at each power-on seen. It did not ask for EPO (type 0).
- The I2C application note V1.0 was read again for the writing (2026-12-31, `fact`): step 1 reads the free room of the module's receive buffer (`04 00 51 AA 04 00 00 00` to 0x50, four bytes from 0x54), step 2 announces the length with `00 10 53 AA` and writes the text to 0x58, with about 10 ms before each transfer; a message is at most 4096 bytes.
- Trials on the board (2026-12-31, `measured`, a local build that was never in the repository; four runs, each from a power restart):
  - The version query that the watch writes once at its start is answered each time (`$PQTMVERNO,...`).
  - Any sentence written later in the same run was acknowledged on the bus, got no answer, and ended the module's text: `$PAIR491`, `$PAIR470`, and the same version query. So it is not what the sentence says. It was so with and without the read of the free room (which said 4066 of 4096 bytes), written right after a read, after 3 s without a read, and after 15 s without one (the module was silent by then, and the write did not wake it).
  - From then on the module acknowledges 0x50 and neither 0x54 nor 0x58, across a restart of the chip, until the board's power is taken off and given back (console line `r`).
  - Not found: what makes the write at the start different from a later one. Until it is, the watch gives the receiver no aid, and its own wake of a silent receiver during a run (`wake()` in `board/place.cpp`) has to be doubted: it writes the same way.
