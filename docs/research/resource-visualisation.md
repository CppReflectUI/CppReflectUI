# Drawing where a firmware's memory goes

How others show the flash and RAM of a firmware, and how well a reader judges a part of a whole from each kind of chart. Looked up on 2026-12-30 for the resource poster of the watch and for the report of `tools/resource_report.py`.

| Claim | Link | Mark |
|---|---|---|
| A treemap is what the firmware size tools draw: elfvis (in a browser, from the ELF file) and CppDepend (coloured by flash or RAM). | [elfvis](https://merck.substack.com/p/elfvis-binary-size-treemap-viewer), [Embedded Computing Design](https://embeddedcomputing.com/technology/debug-and-test/know-where-every-byte-of-your-firmware-goes) | `summary` 2026-12-30 |
| Bloaty and puncover give tables and a tree by directory, file and function; Bloaty compares two builds. `idf.py size-components` is ESP-IDF's own table. | [Interrupt](https://interrupt.memfault.com/blog/best-firmware-size-tools), [ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/v5.4/esp32c3/api-guides/tools/idf-size.html) | `summary` 2026-12-30 |
| A stacked bar is weak for the share of a part that does not start at the baseline. A waffle chart is named the best alternative to a pie, with no accuracy study cited. | [EU data visualisation guide](https://data.europa.eu/apps/data-visualisation-guide/alternatives-to-pie-charts) | `summary` 2026-12-30 |
| Kosara (EuroVis 2019) compared pie, treemap and stacked bar for questions about a part of a whole; the result depends on how the values are distributed. Its findings were not read. | [Tableau Research](https://www.tableau.com/research/publications/impact-distribution-and-chart-type-part-whole-comparisons) | `summary` 2026-12-30 |

What it meant for us:

- The poster goes from the whole to the parts in levels, as the C4 model does for architecture: the board, one memory, one owner or feature, then the files and symbols inside. The owner chose this on 2026-12-30.
- A level shows bars from one baseline, so that two parts compare by length. Free space is drawn at the top level only.
- No tool read here shows a feature across flash and both kinds of RAM at once. Our report does, because a row is named by the feature it belongs to.
