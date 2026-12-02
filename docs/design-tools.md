# Design tools

How to make or change a design system in a design tool and build it: the shape of a token file that survives a round trip, what Penpot does to a file (tried), what Figma and Claude Design are documented to do, and what to do after the trip.

CppReflectUI reads Design Tokens Format files, which design tools open ([Design tokens](tokens.md)). A file that a tool writes back is not always the file that went in. This page says what changes, and every claim about Penpot is a test in `tools/test_design_tools.py`.

## What was tried

| Tool | State | Source |
|---|---|---|
| Penpot (design.penpot.app) | Tried on 2026-11-30: import, edit one colour, export | `tests/design_tools/penpot/`, `tools/test_design_tools.py` |
| Figma | Not tried. Read from its help article on 2026-11-30 | [Modes for variables](https://help.figma.com/hc/en-us/articles/15343816063383-Modes-for-variables) |
| Claude Design | The sync of Signal, with the person's yes to write back | [skills/sync-signal](../skills/sync-signal/SKILL.md) |

The findings, with marks and dates, are in the [research note](https://github.com/CppReflectUI/CppReflectUI/blob/main/docs/research/dtcg.md). Other tools that read the format (Style Dictionary, Terrazzo, Tokens Studio) are listed there from their documentation, and none was tried.

## The file shape that survives

Write a file that a tool can read and write back without loss:

- **The type on each token**, not once on a group. Signal's files write `"$type": "color"` once on a group, and Penpot turns that into a token with no value.
- **Colours as objects**: `{"hex": "#ffffff", "colorSpace": "srgb", "components": [1, 1, 1]}`.
- **Dimensions as objects in pixels**: `{"value": 16, "unit": "px"}`.
- **Nothing the tool has no field for.** A percentage, an LVGL value by name and the looks of your project do not belong in this file.

```json
{
  "color": {
    "ground": {"$type": "color", "$value": {"hex": "#ffffff", "colorSpace": "srgb", "components": [1, 1, 1]}}
  },
  "space": {
    "4": {"$type": "dimension", "$value": {"value": 16, "unit": "px"}}
  }
}
```

## Two files: the tool's and the project's

Keep what the tool holds and what it cannot hold in two files:

- **The design-tool file** holds colours and sizes, in the shape above. The tool opens it, and a designer changes it.
- **The project's file** holds the looks, the aliases that name the other file's tokens (`"{color.surface}"`), and the entries that only CppReflectUI reads, in `$extensions`.

`crui::tokens_over` reads the project's file over the tool's ([Design tokens](tokens.md#name-the-tokens-of-another-file)), and a resolver document names both files once ([Design tokens](tokens.md#read-a-resolver-document)). A change in the tool then reaches every look that names a token, and a round trip cannot drop what the tool does not know.

This is how the coffee machine of the [tutorial](tutorial.md) uses Signal's files.

## Penpot

Tried on 2026-11-30, with Signal's `day.json`.

1. **Import.** Tokens tab, Tools, Import takes a JSON file, a folder or a zip. It "will override all your current tokens, sets and themes". The first-level keys of a single file are the names of sets, so wrap the file as `{"day": {...}}`. The set is named after the file.
2. **Edit** a token.
3. **Export.** Tools, Export writes a single file or several, with a preview.

What survived and what did not:

| | What happens | Test |
|---|---|---|
| Colour and dimension objects | Come back unchanged | `test_the_colour_and_dimension_objects_of_2025_10_survive` |
| The `$type` of a group | Is read as a token named `$type`, and written back as `{"$value": null, ...}`, which the standard does not allow | `test_the_type_of_a_group_comes_back_as_a_token_with_no_value` |
| Every token | Gets its own `$type` and an empty `$description` | `test_every_token_gets_its_own_type_and_an_empty_description` |
| A colour you type in as `#ff00aa` | Is written back as the string `"#ff00aa"`, not as the object | `test_a_colour_typed_in_as_hex_is_written_as_that_string` |
| The file | Gains the members `$themes` and `$metadata`, and the tokens change their order | `test_the_file_carries_penpots_own_members` |

Penpot is not claimed to read a resolver document. Give it the design-tool file alone.

## Figma

Not tried. Its help article says:

- Variables import and export of JSON is listed for the Professional, Education, Organization, Government and Enterprise plans, and not for Starter.
- Import by dragging JSON files onto a collection, one file for each mode, or right-click a mode and Import mode. Export by right-click on a mode and Export mode.
- It reads the Design Tokens Format 2025.10: colour in sRGB or HSL, dimension in `px` only, duration in `s` only, a font family as one string, aliases.
- `$extensions` are kept only under `com.figma.*`. The shape of an export is not stated.

So one file for each mode (Signal's `day.json` and `dark.json`) fits Figma's collection of modes. Try it with your plan before you rely on it.

## Claude Design

Signal is made in Claude Design, and the repository holds a copy. The skill [sync-signal](../skills/sync-signal/SKILL.md) compares the two field by field, reports the differences in both directions before it changes anything, and writes a change back only with the person's yes.

## After a round trip

Bring the file back into the standard, then check it:

```sh
python3 tools/dtcg_fix.py design/day.json          # a hex string or "8px" becomes its object form
python3 tools/check_tokens.py                      # every token file against the 2025.10 schemas
```

`tools/dtcg_fix.py` turns the hex string Penpot wrote into the object form, and the test `test_dtcg_fix_turns_the_hex_string_into_the_object_form_the_reader_takes` pins it. It does not remove a `$type` that Penpot wrote with a null value, or the members `$themes` and `$metadata`: remove those, or export again from a file that has the type on each token. The test `test_the_whole_cycle_with_the_fix_leaves_the_standard_but_for_the_null_types` shows what is left.

The reader refuses a colour that is still a string, with a message that names the token ([Design tokens](tokens.md)).

## What a design tool lacks

- **Percentages and LVGL values.** The standard has no percentage dimension, and no type for an LVGL value by name. They go in `$extensions` of the project's file. Figma keeps only `com.figma.*`, and Penpot was not tried with `$extensions`.
- **Looks.** A look is a group of tokens named for the element that uses it. It lives in the project's file.
- **A resolver.** Do not expect a tool to read the resolver document: Penpot is not claimed to.

## Next

- [Design tokens](tokens.md): reading a token file and naming another file's tokens.
- [Themes](themes.md): Signal and your own design system.
