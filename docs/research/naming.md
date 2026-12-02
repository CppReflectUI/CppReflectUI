# The name: from lvgl26 to CppReflectUI

Research written 2026-11-30. Question: is "lvgl26" a name the project can keep, and if not, which name says what the project is and is free to use?

Marks: `source` (read at the source), `source (fetch)` (a page read through a fetch), `summary` (a search result's summary, not read in full), `count` (a count of GitHub's search API, which is fuzzy).

## Findings in short

- LVGL's code is MIT, but its name is not part of that grant. The license of LVGL's XML format says it grants no right to use the LVGL name, logo or trademarks, and reserves the rest to LVGL LLC. `summary`, [docs.lvgl.io: XML license](https://docs.lvgl.io/9.3/details/auxiliary-modules/xml/license.html), [docs.pro.lvgl.io: XML license](https://docs.pro.lvgl.io/xml/license.html)
- A directory of trademarks lists one US filing by LVGL LLC, pending, in an unrelated class. Not checked against the USPTO. `summary`, [trademarkdir.com: LVGL LLC](https://trademarkdir.com/owner/lvgl-llc)
- The pro site names LVGL Kft. in Budapest; the license pages name LVGL LLC. `summary`, [pro.lvgl.io: terms](https://pro.lvgl.io/terms)
- So any name that starts with "lvgl" carries the same question. The owner chose a name without it, with LVGL in the tagline: "a C++26 UI framework for LVGL".

## The candidates, 2026-11-30

Repos counted by GitHub's repository search, filtered to the exact name; an account is a user or an organisation of that login.

| Name | What holds it | Verdict |
|---|---|---|
| lvgl-cpp26 | free on GitHub | dropped: still "lvgl" |
| specula, kaleido, tessera, sigil, reflekt, lustro, speculum, mirrorkit | repos of the exact name, up to 7,082 stars (sigil); lustro is a WebGL UI framework (30 stars) | taken |
| mirrorpane, metapane, tokenpane | no repo of the name | not chosen |
| refx | the account `refx` is reFX Audio Software Inc., a maker of music software (Nexus); `mosaico-labs/refx` (189 stars, pushed 2026-11-27) is a "compile-time safe C++ library" that uses `namespace refx` in 43 files | taken twice |
| ReflectUI | no trademark found; the organisation `reflect-ui` is Grida's "Reflect UI" design system, dormant since 2023; reflectui.com serves a site titled "Reflect - UI"; searches mix in "reflective UI", a visual style | not chosen |
| MetaUI | 18 repos of the name, the organisation `metaui` exists, SAP published an Angular framework "MetaUI", metaui.com is registered, and "Meta" is a company's brand | taken |
| `cpp::meta::ui` | free as `cpp-meta-ui` and `cppmetaui` | not chosen: three spellings, and a search drops the `::` |
| ConstUI | two repos of the name, no stars | not chosen: it reads as a static UI |
| **CppReflectUI** | no repo of the name, the account `cppreflectui` free, cppreflectui.dev and cppreflectui.com without DNS | **chosen** |

Sources: GitHub's search API and `GET /users/{name}`, run 2026-11-30 `source`; [KVR Audio: reFX](https://www.kvraudio.com/developer/refx) `summary`; [SAP-archive/angular-metaui](https://github.com/SAP-archive/angular-metaui) `source`; a `dig NS` of each domain `source`.

## Trademarks near CppReflectUI

- No mark "ReflectUI", "Reflect UI" or "CppReflectUI" was found. Marks "REFLECT" exist in software classes: Reflection Analytics LLC (investment software, class 42, registered 2026-01-06), a pending class 9 application by an individual, and Reflect Systems Inc. (REFLECTEDGE, REFLECTSTUDIO). `summary`, [trademarkelite: REFLECT 99094378](https://www.trademarkelite.com/trademark/trademark-detail/99094378/REFLECT), [markinton: REFLECT 99302298](https://markinton.com/trademark/reflect-99302298), [justia: Reflect Systems](https://trademark.justia.com/owners/reflect-systems-inc-2827398)
- These are aggregator sites, not the registries. The owner searches EUIPO and the USPTO before the release is announced.

## The namespace

The namespace was `lv` at first, which follows LVGL's `lv_` prefix and is in every line of user code. On 2026-11-30 the owner decided to rename it `crui` (the `lv` prefix looked artificial next to the new name); it was renamed before 0.2.0. Counts of C++ files on GitHub that write `namespace X` / `#include <X/`, 2026-11-30, `count`:

| X | namespace | include |
|---|---|---|
| ui | 677,888 | 74,880 |
| ux | 12,208 | 38 |
| hmi | 2,724 | 121 |
| pane | 3,088 | 89 |
| ui26 | 0 | 0 |
| mira | 6,576 | 214 |
| glim | 3,712 | 1,210 |
| lumo | 2,260 | 0 |
| kast | 3,100 | 0 |
| cev | 296 | 0 |
| spek | 202 | 29 |
| tessa | 173 | 0 |
| refx | 53 | 6 |

A neutral namespace was considered so that a back end other than LVGL could keep the same API. That idea is a roadmap item of its own ("Other back ends"); the namespace did not change.
