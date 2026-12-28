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
- Not run on a board, each with the reason its journey gives:

| Scenario | Why it stays on the desk |
|---|---|
| `launcher_flick` | the flick lasts 50 ms, and a frame of the board takes 30 to 45 ms |
| `settings_set` | the test image keeps no setting: it shares its flash with the watch's own |
| `settings_kept` | the test image keeps no setting: it shares its flash with the watch's own |
| `settings_was_muted` | the test image keeps no setting: it shares its flash with the watch's own |
| `settings_was_loud` | the test image keeps no setting: it shares its flash with the watch's own |
