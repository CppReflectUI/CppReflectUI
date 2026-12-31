# The watch's scenarios on the board, 2026-12-28

Every scenario of `examples/watch`, each on a watch that just started, run on the ESP32-S3-Touch-AMOLED-1.75 by `tools/scenario_report.py --each` with the test image (`-DWATCH_SCENARIOS=ON`) built at `c8c88ab4`. The test image shows sample data only.

| Scenarios | Passed | Skipped, desk only | Failed | Did not end | Expectations held |
|---|---|---|---|---|---|
| 87 | 82 | 5 | 0 | 0 | 651 |

`run-2026-12-28.json` is the run document without its steps (`docs/reference/run.schema.json`). Ask it which cases are proved:

```text
python3 tools/features.py list examples/watch/features.json --runs ports/esp32s3_amoled_175/watch/proof
```

- `running_paused` waits ten minutes and was cut by the limit of 600 s a scenario in the run of all; its entry is of a run of its own, 900 s, right after, from the same image. Its `started` says so.
- No start of the board needed a second try in these runs. Two earlier runs of that day stopped at a start that began nothing, after which the console was silent until the board was plugged in again; the cause is not known.
- The 441 screenshots the test image sent, one after each step, are kept beside the run on the machine that ran it and are not in the repository. SHA-256 of their list (`<sha256>  <file>` a line, sorted by file): `15425f731cbbe202538c30e230c6362d9144ab49c8a06481188d228261c3198a`.
- **Two more runs of every board scenario, the same evening, from the same image:** `run-2026-12-28-b.json` and `run-2026-12-28-c.json`. Each: 82 scenarios, 82 passed, 651 expectations held, no start that needed a second try, no restart or panic noted in its console, and `running_paused` inside a limit of 900 s a scenario. The silent start was not seen again. They hold the 82 scenarios a board runs, without the five of the desk. SHA-256 of the lists of their 437 screenshots each: `b457b2c8f6975e16598c17869ca012b08648521e6d506bc560f2c76549b6c169` and `6e6c49222a7e0167df551110afd7290786a27f8bdd5aeca804e019b700b6359d`.
- Not run on a board, each with the reason its journey gives. Their five cases are the ones a hand checks on the board: `python3 tools/hand_checks.py list examples/watch/features.json --runs ports/esp32s3_amoled_175/watch/proof` prints the list, and no check of them is on record yet.

| Scenario | Why it stays on the desk |
|---|---|
| `launcher_flick` | the flick lasts 50 ms, and a frame of the board takes 30 to 45 ms |
| `settings_set` | the test image keeps no setting: it shares its flash with the watch's own |
| `settings_kept` | the test image keeps no setting: it shares its flash with the watch's own |
| `settings_was_muted` | the test image keeps no setting: it shares its flash with the watch's own |
| `settings_was_loud` | the test image keeps no setting: it shares its flash with the watch's own |

## 2026-12-30 to 2027-01-01

| Run | Image built at | Scenarios | Passed | Failed | Did not end | Expectations held |
|---|---|---|---|---|---|---|
| `run-2026-12-30.json` | `71c5de03` | 84 | 84 | 0 | 0 | 673 |
| `run-2026-12-31-route.json` | `f97d5eaf` | 6 | 6 | 0 | 0 | 93 |
| `run-2027-01-01-finger.json` | `7e4a2e57` | 84 | 84 | 0 | 0 | 673 |

- `run-2026-12-30.json` is every board scenario, each on a watch that just started, read in seven batches of twelve. It adds `launcher_leave`, `launcher_again` and `motion_follows` to what the runs of 2026-12-28 proved. Its motion journey measured the slide of a page at 52 frames a second, a page coming up at 54, the launcher's grid at 30 and the map at 18.
- `run-2026-12-31-route.json` is the six scenarios of the route after `route_from_kept_place` joined them.
- `run-2027-01-01-finger.json` is every board scenario after the scenarios' finger became the library's (`crui::drag`, `crui::tap`, `crui::press_and_hold`) and the launcher's check of memory counts blocks of LVGL's heap in place of bytes (219 blocks in use after the ten drags). A slow finger now moves at every read and rests at its end, where it jumped once in five reads before, so the motion journey's measure of the grid is of another stimulus: 26 frames a second here, 28 to 32 in the runs before. The slide (52), the page coming up (54) and the map (17) are as before. It is the second run of all from this change; the first, from an image before the memory check changed, also held 673 expectations. In a reading of the six route scenarios before both, `route_on_the_map` failed once at "The route is drawn as before" and passed in three repeats and in both runs of all; the cause is not known.
- The silent start was seen again on 2026-12-30, twice: after 27 and after 19 results of two earlier runs the console said nothing after a restart between two scenarios, until the board was plugged in again. Neither run is kept. The cause is still not known; the batched run that followed had none.
- The hardware checks of the test image (`g hardware`) ran once on 2026-12-30 from the same image, in a reading of their own: power, motion, card, receiver, Wi-Fi and phone link, 10 expectations held, none failed, none left out. The receiver heard no satellite indoors, which its check allows.
