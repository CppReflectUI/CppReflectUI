# Notices

CppReflectUI is under the MIT licence (see [LICENSE](LICENSE)). The parts below come from other works and keep their own terms.

| Part | From | Licence |
|---|---|---|
| `include/crui/detail/coverage.hpp` | The anti-aliasing method of [font-rs](https://github.com/raphlinus/font-rs), Copyright 2015 Google Inc. | [Apache License 2.0](http://www.apache.org/licenses/LICENSE-2.0) |
| `site/media/fonts/*.ttf` | [Barlow](https://github.com/jpt/barlow), Copyright 2017 The Barlow Project Authors | SIL Open Font License 1.1 (`site/media/fonts/OFL.txt`) |
| `include/crui/signal/fonts/*.ttf` | Copies of the three files above, for `crui/signal_type.hpp` to embed | SIL Open Font License 1.1 (`include/crui/signal/fonts/OFL.txt`) |
| `examples/coffee/*/fonts/*.ttf`, `examples/coffee/*/design/fonts/*.ttf` | Copies of the files in `site/media/fonts/`, for the steps of the coffee machine tutorial to embed | SIL Open Font License 1.1 (the `OFL.txt` beside each copy) |
| `examples/coffee/assets/*.png` | The four drink photos and the steam mask of the coffee machine, generated with AI for this repository (fal nano-banana-2; the photos cut out by background removal) | Free to use under the repository's licence (MIT) |
| `include/crui/icons/Phosphor-Bold.ttf`, `include/crui/icons/phosphor.names` | [Phosphor Icons](https://github.com/phosphor-icons/web) 2.1.1, Copyright 2020-2021 Phosphor Icons: the Bold font, and the names and code points of its icons | MIT (`include/crui/icons/LICENSE-Phosphor.txt`) |
| `tools/dtcg/2025.10/*.json` | The JSON Schemas of the [Design Tokens Community Group](https://github.com/design-tokens/community-group), unchanged | W3C Software and Document License, and W3C 3-clause BSD License (`tools/dtcg/LICENSE.md`) |
| The pins, the panel's start-up commands and its column offset in `ports/esp32s3_amoled_175/board/amoled_175.cpp` | [Waveshare-ESP32-components](https://github.com/waveshareteam/Waveshare-ESP32-components), `bsp/esp32_s3_touch_amoled_1_75` | [Apache License 2.0](http://www.apache.org/licenses/LICENSE-2.0) |
| [micro-mp3](https://github.com/esphome-libs/micro-mp3) 0.6.1, which the build of `ports/esp32s3_amoled_175` downloads from Espressif's component registry and links into the board's program (no file of it is in this repository) | Copyright 2026 Kevin Ahrendt; its decoder is from OpenCore, Copyright (C) 1998-2009 PacketVideo | [Apache License 2.0](http://www.apache.org/licenses/LICENSE-2.0) (keep its `NOTICE` with a program you give out) |
| `tests/lvgl_v9_6_1/*.c` | Five examples of [LVGL](https://github.com/lvgl/lvgl) v9.6.1, unchanged, which the tests compare the ports with on the older v10 pin | MIT, Copyright (c) 2025 LVGL Kft (`tests/lvgl_v9_6_1/LICENCE.txt`) |
| `design/signal` | See [design/signal/NOTICE.md](design/signal/NOTICE.md) | |

A program that uses `crui::font` or `crui::typeface` is built with `coverage.hpp`. That code runs in the compiler only: none of it reaches the program. The font file you embed has its own licence, which says whether its glyphs may be put into a device.

A program that includes `crui/signal_type.hpp` holds glyphs drawn from Barlow. The font files themselves do not reach the program. The licence of the glyphs is in `include/crui/signal/fonts/OFL.txt`: read it for what it asks of a product.

A program that uses `crui::icons::phosphor_bold_ttf` holds glyphs drawn from Phosphor. The font file itself does not reach the program. The licence is in `include/crui/icons/LICENSE-Phosphor.txt`.
