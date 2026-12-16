# The watch and the iPhone: the link between them

Status: draft for the owner's read, 2026-12-16. Nothing of it is built.

Marks: **measured** (on the board, 2026-12-16), **summary** (read from a source's summary, not checked against the text), **recalled** (from memory, to be checked before code).

## What the demo shows, and where each piece comes from

| On the watch | Source | Needs our app |
|---|---|---|
| Time and date | The iPhone's Current Time Service (summary) | no |
| Notifications | Apple's ANCS (summary) | no |
| Music: title, artist, play, pause, skip, volume | Apple's AMS (summary) | no |
| Today's and tomorrow's agenda | The app reads the calendar with EventKit (recalled) | yes |
| Weather, in place of the heart rate | The app, from WeatherKit (recalled) | yes |
| Turn-by-turn navigation | The app, from a MapKit route and the phone's location (recalled) | yes |
| Music from the SD card | The watch alone | no |

## The connection

One Bluetooth LE link. The watch advertises and the iPhone connects. After pairing, the watch reads ANCS, AMS and the time from the iPhone, and offers one service of its own to our app. All four on one link is untested.

Bluetooth LE only: the ESP32-S3 has no Classic Bluetooth, so the watch cannot play the phone's sound (summary).

## Our service

Two characteristics, both only for a bonded phone:

| Characteristic | Direction | Carries |
|---|---|---|
| `down` | app writes | agenda, weather, route |
| `up` | watch notifies | what the watch asks for: a refresh, stop navigation |

One message is a header and a body. The header is the kind (1 byte), the version of the protocol (1 byte), a sequence number (2 bytes) and the body's length (2 bytes), little-endian. A message longer than one packet goes in parts, in order. A packet holds up to 244 bytes (summary).

| Kind | Body | Sent when |
|---|---|---|
| hello | the protocol version and the app's time zone | on connect |
| agenda | day, then up to 12 events: start, end, title (40 bytes), place (24 bytes), colour | on connect and on a change |
| weather | temperature, condition, high, low, the next 6 hours | every 30 minutes and on request |
| route step | the turn, the distance to it, the street (32 bytes), the time of arrival | on each change while navigating |
| route end | nothing | arrival or cancel |

Lengths are limits the watch enforces. A message that breaks one, or has an unknown kind or version, is refused as a value (`std::expected`), never a contract: it is input from outside.

Text is UTF-8, cut by the app at a whole character. The watch keeps the last agenda and weather and shows their age when the phone is away.

## What the phone app has to live with

- It runs in the background with the `bluetooth-central` mode; navigation with a locked phone also needs background location (recalled). Both are tried on a real phone before anything is built on them.
- iOS may suspend the app. Notifications, music and time still work, because the watch reads them from iOS itself.

## Memory

The port with no radio has 147 KB of the chip's own RAM free (measured). Bluetooth sized for one phone took about 58 KB of it before any connection (measured, on a build with the same heap placement). Pairing and the four services will take more: not measured. The SD card player needs about 16 KB more (an estimate).

## Order of work

1. Pair, and show the time. It proves the link and the memory.
2. Notifications (ANCS), then music (AMS).
3. The app with `hello` and the agenda.
4. Weather.
5. Navigation, the part with the most risk on the phone's side.

Each step is its own pull request, and each ends with the free memory on the board.

## Decisions for the owner

None is open. Decided on 2026-12-17:

- **The app's repository:** `ReflectWatch`, public, in the CppReflectUI organisation.
- **Which notifications:** all that the iPhone shows.

Decided on 2026-12-16: the watch's fonts draw ASCII and the Polish letters (ą, ć, ę, ł, ń, ó, ś, ź, ż and their capitals). Other scripts and emoji show as nothing.
