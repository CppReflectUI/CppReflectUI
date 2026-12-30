# Speech on the watch's board

What the two microphones of the Waveshare ESP32-S3-Touch-AMOLED-1.75 can do: a wake word, spoken commands, transcription. Looked up on 2026-12-30. Nothing here was built or measured on the board.

## The short answer

- A wake word and a fixed list of spoken commands run on the chip, with Espressif's ESP-SR. Commands are English or Chinese only.
- Transcription of free speech does not run on the chip in a usable form. It needs the audio sent to a phone or a service.
- Polish has no ready model in ESP-SR, neither as a wake word nor as commands.

## ESP-SR: what it is

| Claim | Link | Mark |
|---|---|---|
| ESP-SR 3.0.0 is the latest version; it needs ESP-IDF 5.0 or newer and depends on `espressif/cjson`, `espressif/dl_fft` and `espressif/esp-dl` 3.3.17. Its archive is about 156 MB. | [component registry](https://components.espressif.com/components/espressif/esp-sr) | `source` 2026-12-30 |
| The licence is "ESPRESSIF MIT License": the permission is "for use on all ESPRESSIF SYSTEMS products". No separate licence for the models is stated. | [LICENSE](https://github.com/espressif/esp-sr/blob/master/LICENSE) | `source` 2026-12-30 |
| Its parts: an audio front end (AFE: echo cancellation with the playback as reference, separation of two to four microphones, noise suppression, voice activity), WakeNet (wake word) and MultiNet (commands). | [AFE page](https://docs.espressif.com/projects/esp-sr/en/latest/audio_front_end/README.html) | `source` 2026-12-30 |
| The front end takes interleaved 16-bit PCM, usually 16 kHz. | same page | `source` 2026-12-30 |
| Models live in a flash partition named `model`; the example row is 6000K, "replace with your custom partition size according to the selected models". The build writes `srmodels.bin`. | [model loading](https://docs.espressif.com/projects/esp-sr/en/latest/flash_model/README.html) | `source` 2026-12-30 |
| The model files in the repository: MultiNet 7 English 2,751,129 bytes, MultiNet 5 Q8 English 2,177,064, MultiNet 6 English 3,778,267; WakeNet 10 "Hi ESP" 991,942, WakeNet 9 "Hi ESP" 290,982; voice activity (`vadnet1_medium`) 287,909; noise suppression (`nsnet2`) 337,790; the echo model (`aecnet1`) 1,395,464. | sizes from GitHub's listing of [`model/`](https://github.com/espressif/esp-sr/tree/master/model), files not downloaded | `source` 2026-12-30 |

## Commands (MultiNet)

| Claim | Link | Mark |
|---|---|---|
| On the ESP32-S3: "Chinese and English speech commands recognition". "Mixed Chinese and English is not supported in command words." | [speech commands](https://docs.espressif.com/projects/esp-sr/en/latest/speech_command_recognition/README.html) | `source` 2026-12-30 |
| "up to 300 speech commands, including customized commands, are supported." | same page | `source` 2026-12-30 |
| Commands are text, not a trained model: they can be added, deleted and changed while the program runs, and take effect after `esp_mn_commands_update()`. MultiNet 7 takes plain English text, with phonemes from `tool/multinet_g2p.py` recommended. No digits or special characters in a command. | same page | `source` 2026-12-30 |
| "Speech command recognition must be used with WakeNet. After wake-up, MultiNet detection can start." No start by a button is described. | same page | `source` 2026-12-30 |

## Wake word (WakeNet)

| Claim | Link | Mark |
|---|---|---|
| Ready words of WakeNet 10 include "Hi ESP", "Alexa", and one each in Japanese, French, German, Spanish, Portuguese and Russian. | [esp-sr README](https://github.com/espressif/esp-sr) | `source` 2026-12-30 |
| A word of one's own: "Espressif charges only a one-time customization fee." No price on the page. Languages offered: Chinese, English, French, Japanese, German, Spanish, Portuguese, Russian. Training takes two to three weeks once the recordings exist; a route from synthetic voices alone needs no recordings. | [customization](https://docs.espressif.com/projects/esp-sr/en/latest/wake_word_engine/ESP_Wake_Words_Customization.html) | `source` 2026-12-30 |
| A model holds up to 5 wake words. | [wake word engine](https://docs.espressif.com/projects/esp-sr/en/latest/wake_word_engine/README.html) | `source` 2026-12-30 |

## What it costs on an ESP32-S3

Espressif's own tables, at 240 MHz. The front end's rows include WakeNet 10 and the voice activity model.

| Part | The chip's own RAM | External RAM | Processor |
|---|---|---|---|
| Front end, far field, 1 microphone | 21.4 KB | 558 KB | 40 percent of one core |
| Front end, far field, 2 microphones | 21.5 KB | 943 KB | 70 percent of one core |
| Front end with the echo model, 2 microphones | 35.2 KB | 1,644 KB | 86 percent of one core |
| MultiNet 7 (commands), while it listens after the wake word | 18 KB | 2,920 KB | 11 ms of each 32 ms frame |
| MultiNet 5 Q8 | 16 KB | 2,310 KB | 12 ms of each 32 ms frame |

Sources: [AFE page](https://docs.espressif.com/projects/esp-sr/en/latest/audio_front_end/README.html), [speech commands](https://docs.espressif.com/projects/esp-sr/en/latest/speech_command_recognition/README.html). `source` 2026-12-30.

What it means for the watch (our numbers are in [watch-live-data.md](watch-live-data.md) and the resource report):

- **The chip's own RAM is the limit.** Two microphones with commands need about 40 KB of it. The watch's soak left 39,624 bytes free at its lowest. They do not fit beside everything else without taking something away.
- **External RAM fits on paper.** About 3.9 MB for two microphones and MultiNet 7; the watch places 3.3 MB of the 8 MB at link time. What the watch takes from it at run time was not added up here.
- **The processor is shared with drawing.** The board has no graphics processor: both cores work out the pixels. A front end at 70 percent of one core while the map is dragged will cost frames. One microphone costs 40 percent.
- **Flash: about 4 MB of models.** MultiNet 7, WakeNet 10 and the voice activity model are 3.84 MB together (3.18 MB with WakeNet 9), in a partition of their own, plus the library's code in the program, which was not measured. 12 MB of the chip are in no partition, so there is room; a new partition table is more than the program's region, which the owner approves before it is written.

## Transcription

| Claim | Link | Mark |
|---|---|---|
| A speech-to-text model of the Whisper kind was run on an ESP32-S3: the model is 16.9 MB, above the 16 MB of flash, shrunk to 14.5 MB; a command takes about 7 to 12 seconds; about 78 percent of short English colour commands were right on clean audio. | [Better Stack guide](https://betterstack.com/community/guides/ai/offline-voice-assistant/), [stork.ai](https://www.stork.ai/blog/a-10-chip-just-learned-to-hear) | `summary` 2026-12-30 |
| The usual design: a small model on the device hears the wake word, and the audio then goes to a recogniser elsewhere. | [CNX Software on ESP-SR](https://www.cnx-software.com/2023/07/17/espressif-esp-sr-enables-on-device-speech-recognition-framework-on-esp32-s3-and-esp32-wisocs) | `summary` 2026-12-30 |

So "the two microphones can do transcription" is true of the microphones and not of the chip. On the watch, free speech would be recorded and sent: to the phone (the companion application would need to exist and to transcribe), or over Wi-Fi to a service. Either is a new outside party that hears the wearer's voice, which the owner decides.

## Polish

| Claim | Link | Mark |
|---|---|---|
| No page of ESP-SR read names Polish: not for commands, not among ready wake words, not among the languages a custom wake word is offered in. | the pages above | `source` 2026-12-30 |
| Picovoice's Porcupine has a Polish library for Arduino, for `mbed_nano` and `stm32`; ESP32 is not among its architectures. | [porcupine_pl](https://reference.arduino.cc/reference/en/libraries/porcupine_pl) | `summary` 2026-12-30 |
| microWakeWord runs on the ESP32-S3; its ready words are English. Edge Impulse trains a keyword model from one's own or synthetic recordings in any language. | [ESPHome micro_wake_word](https://esphome.io/components/micro_wake_word.html), [Hackster](https://www.hackster.io/dmitrywat/keyword-spotting-with-synthetic-data-in-any-language-c85c67) | `summary` 2026-12-30 |
| A 2026 preprint on Polish keyword spotting on a microcontroller (RP2350) finds near pairs such as "ptak" and "tak" hard to tell apart at low spectral resolution. | [preprint](https://www.preprints.org/manuscript/202607.0424/v1) | `summary` 2026-12-30 |

A few Polish words on the chip would mean training a small keyword model of our own. That is a project of its own, not a setting.

## The board

| Claim | Link | Mark |
|---|---|---|
| The board has two microphones on an ES7210. Waveshare's examples for it are a spectrum analyser and a recorder; none uses ESP-SR. | [Waveshare's repository](https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-1.75) | `summary` 2026-12-30 |
| Waveshare documents ESP-SR with an ES7210 on another of its boards (ESP32-S3-AUDIO-Board, "hi esp"). | [its wiki](https://www.waveshare.com/wiki/ESP32-S3-AUDIO-Board) | `summary` 2026-12-30 |
| Our port does not read the microphones at all: no code names the ES7210. | `ports/esp32s3_amoled_175`, read 2026-12-30 | `source` |

## Not known

- How much code the library adds to the program.
- Whether the ES7210 on this board delivers the speaker's signal as the reference channel that echo cancellation needs.
- How well any of it hears on a wrist, outdoors.
- The price of a custom wake word.
