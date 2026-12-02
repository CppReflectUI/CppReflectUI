#!/usr/bin/env python3
"""Tests of tools/docs.py: the outline of a guide, its messages and its rules. Run: python3 tools/test_docs.py"""

import json
import pathlib
import sys
import unittest
from unittest import mock

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import docs  # noqa: E402
import rules  # noqa: E402

PAGE = docs.DOCS / "example-guide.md"  # a name only: no page is read from it
FAIL = docs.source_of("tests/fail/each_plain_key.cpp", None)
MESSAGE = ("error: static assertion failed: crui: a key names one row, and is compared as a state compares its value. "
           "Give it a named type, `struct track_id { int value; };`, or an enum. To allow plain integers, "
           "set rules.raw_integer_state in the settings.\n")
COSTS = "\n".join(["| Cost | What we know | Where it comes from |", "|---|---|---|"] +
                  [f"| {c} | not measured yet | not measured yet |" for c in docs.COSTS]) + "\n"


def guide(**replace: str) -> str:
    """A page in the outline, with one section's text replaced."""
    body = {
        "The smallest example": "It shows a list.\n",
        "How it works": "Rows follow the list.\n",
        "What you can do": "Change rows.\n",
        "What the compiler checks": f"<!-- snippet: tests/fail/each_plain_key.cpp -->\n```cpp\n{FAIL}```\n\n"
                                    f"<!-- message: each_plain_key -->\n```text\n{MESSAGE}```\n",
        "What it costs": COSTS,
        "Rules": docs.rules_block("no-boilerplate-4"),
        "Limits": "See the [status page](https://example.org/status.html).\n",
        "Names": "See the [reference](https://example.org/docs/reference/lvgl-v9.6.0.json).\n",
    }
    body.update({k.replace("_", " "): v for k, v in replace.items()})
    opening = "# A guide\n\nOne sentence of what it is for.\n\nHeader: `<crui/list.hpp>`\n\n"
    return opening + "".join(f"## {title}\n\n{text}\n" for title, text in body.items())


def problems(text: str) -> list[str]:
    return [p.split(": ", 1)[1] for p in docs.outline_problems(PAGE, text) + docs.message_problems(PAGE, text)] \
        + docs.header_problems(text, PAGE)


class Outline(unittest.TestCase):
    def test_a_page_in_the_outline_passes(self):
        self.assertEqual(problems(guide()), [])

    def test_a_missing_section_fails(self):
        text = guide().replace("## Limits\n", "## Other\n")
        self.assertTrue(any("missing ['Limits']" in p for p in problems(text)))

    def test_sections_out_of_order_fail(self):
        text = guide().replace("## How it works", "## SWAP").replace("## What you can do", "## How it works")
        text = text.replace("## SWAP", "## What you can do")
        self.assertTrue(any("out of order" in p for p in problems(text)))

    def test_a_heading_inside_code_is_no_section(self):
        found = docs.sections("## A\n\n```sh\n## not a heading\n```\n\n## B\ntext\n")
        self.assertEqual(list(found), ["A", "B"])

    def test_an_empty_section_says_why(self):
        self.assertTrue(any("How it works: the section is empty" in p for p in problems(guide(How_it_works=""))))

    def test_the_line_header_is_third(self):
        text = guide().replace("Header: `<crui/list.hpp>`\n\n", "")
        self.assertTrue(any("`Header:`" in p for p in problems(text)))

    def test_the_line_under_the_title_is_one_sentence(self):
        text = guide().replace("One sentence of what it is for.", "Two sentences. Here.")
        self.assertTrue(any("one sentence" in p for p in problems(text)))

    def test_an_example_that_needs_an_opt_in_header_names_it(self):
        snippet = "<!-- snippet: examples/x.cpp a -->\n```cpp\nconstinit crui::list<int, 2> rows;\n```\n"
        text = guide(What_you_can_do=snippet).replace("`<crui/list.hpp>`", "`<crui/crui.hpp>`")
        self.assertIn("the line `Header:` lacks <crui/list.hpp>, which the code of the page needs", problems(text))

    def test_every_cpp_block_is_a_snippet(self):
        text = guide(What_you_can_do="```cpp\nint x;\n```\n")
        self.assertIn("1 C++ block(s) without a `<!-- snippet: -->` line: show a part of a built file", problems(text))
        self.assertEqual(problems(guide(What_you_can_do="```sh\ncmake --build build\n```\n")), [])

    def test_a_header_that_does_not_exist_fails(self):
        text = guide().replace("`<crui/list.hpp>`", "`<crui/lists.hpp>`")
        self.assertIn("the header <crui/lists.hpp> does not exist", problems(text))


class HeaderLine(unittest.TestCase):
    """The line `Header:` says which headers the page's code needs, and no others."""

    def page(self, header: str | None, code: str = "constinit crui::list<int, 2> rows;", prose: str = "") -> str:
        line = f"Header: {header}\n\n" if header else ""
        return f"# A page\n\nOne sentence.\n\n{line}{prose}\n```cpp\n{code}\n```\n"

    def test_the_headers_that_the_code_needs_pass(self):
        self.assertEqual(docs.header_problems(self.page("`<crui/crui.hpp>`; `<crui/list.hpp>`"), PAGE), [])

    def test_a_header_that_the_code_needs_and_the_line_lacks_fails(self):
        found = docs.header_problems(self.page("`<crui/crui.hpp>`, the core."), PAGE)
        self.assertEqual(found, ["the line `Header:` lacks <crui/list.hpp>, which the code of the page needs"])

    def test_a_block_that_is_no_snippet_counts_too(self):
        text = self.page("`<crui/crui.hpp>`", code="auto s = crui::theme({});")
        self.assertIn("the line `Header:` lacks <crui/theme.hpp>, which the code of the page needs",
                      docs.header_problems(text, PAGE))

    def test_a_header_that_nothing_uses_fails(self):
        found = docs.header_problems(self.page("`<crui/crui.hpp>`; `<crui/theme.hpp>`", code="int x;"), PAGE)
        self.assertEqual(found, ["the line `Header:` names <crui/theme.hpp>, which no code or `name` of the page uses"])

    def test_the_core_is_always_allowed(self):
        self.assertEqual(docs.header_problems(self.page("`<crui/crui.hpp>`, the core.", code="int x;"), PAGE), [])

    def test_a_name_in_the_text_uses_its_header(self):
        text = self.page("`<crui/crui.hpp>`; `<crui/theme.hpp>`", code="int x;", prose="A `crui::theme` gives a look.\n")
        self.assertEqual(docs.header_problems(text, PAGE), [])

    def test_a_page_that_shows_cpp_and_has_no_line_fails(self):
        self.assertEqual(len(docs.header_problems(self.page(None), PAGE)), 1)

    def test_a_page_of_the_exempt_set_needs_no_line(self):
        self.assertEqual(docs.header_problems(self.page(None), docs.DOCS / "which-header.md"), [])
        self.assertEqual(docs.header_problems(self.page(None), docs.DOCS / "from-qt.md"), [])

    def test_none_of_its_own_passes(self):
        self.assertEqual(docs.header_problems(self.page("none of its own.", code="int x;"), PAGE), [])

    def test_an_include_that_the_code_writes_must_be_named_in_the_line(self):
        page = docs.DOCS / "themes.md"
        text = page.read_text()
        self.assertEqual(docs.header_problems(text, page), [])
        line = docs.HEADER_LINE.search(text).group(0)
        self.assertIn("`<crui/signal.hpp>`", line)
        broken = text.replace(line, line.replace("`<crui/signal.hpp>`, ", "").replace("`<crui/signal.hpp>`", ""))
        self.assertIn("the line `Header:` lacks <crui/signal.hpp>, which the code of the page needs",
                      docs.header_problems(broken, page))

    def test_an_include_of_all_hpp_needs_no_line_for_it_but_for_its_names(self):
        code = "#include <crui/all.hpp>\nconstinit crui::list<int, 2> rows;"
        self.assertEqual(docs.header_problems(self.page("`<crui/crui.hpp>`; `<crui/list.hpp>`", code=code), PAGE), [])
        self.assertEqual(docs.header_problems(self.page("`<crui/crui.hpp>`", code=code), PAGE),
                         ["the line `Header:` lacks <crui/list.hpp>, which the code of the page needs"])
        self.assertEqual(docs.header_problems(self.page("`<crui/crui.hpp>`", code="#include <crui/all.hpp>\nint x;"), PAGE), [])

    def test_a_header_written_in_the_text_that_does_not_exist_fails(self):
        text = self.page("`<crui/crui.hpp>`", code="int x;", prose="Write `#include <crui/lists.hpp>`.\n")
        self.assertEqual(docs.mentioned_header_problems(text), ["the header <crui/lists.hpp> does not exist"])

    def test_the_pages_of_the_repository_pass(self):
        found = [p for page in docs.pages() for p in docs.header_problems(page.read_text(), page)]
        self.assertEqual(found, [])


class CompilerChecks(unittest.TestCase):
    def test_a_file_of_tests_fail_is_a_snippet(self):
        self.assertIn("crui::each(tracks, &track::id, ", FAIL)

    def test_a_mistake_needs_its_message(self):
        section = f"<!-- snippet: tests/fail/each_plain_key.cpp -->\n```cpp\n{FAIL}```\n"
        self.assertTrue(any("shown without `<!-- message: each_plain_key -->`" in p
                            for p in problems(guide(What_the_compiler_checks=section))))

    def test_a_message_must_show_what_its_test_pins(self):
        text = guide().replace("a key names one row", "a key is one row")
        with mock.patch.object(rules, "all_pins", return_value={"each_plain_key": "a key names one row"}):
            self.assertTrue(any("differs from what the test each_plain_key pins" in p for p in problems(text)))

    def test_a_message_pinned_whole_must_be_shown_whole(self):
        text = guide().replace("a key names one row", "a key is one row")
        pinned = {"each_plain_key": "whole:" + MESSAGE.strip().replace(".", "\\.")}
        with mock.patch.object(rules, "all_pins", return_value=pinned):
            self.assertEqual(problems(guide()), [])
            self.assertTrue(any("not the whole message that the test each_plain_key pins" in p for p in problems(text)))

    def test_a_message_names_a_test_that_exists(self):
        text = guide().replace("message: each_plain_key", "message: no_such_test")
        self.assertTrue(any("no compile-fail test is called no_such_test" in p for p in problems(text)))

    def test_other_code_there_is_refused(self):
        section = "```cpp\nint x;\n```\n"
        self.assertTrue(any("a file of tests/fail/" in p for p in problems(guide(What_the_compiler_checks=section))))

    def test_a_section_that_does_not_apply_says_so(self):
        self.assertEqual(problems(guide(What_the_compiler_checks="Nothing here can be wrong.\n")), [])


class Costs(unittest.TestCase):
    def test_every_cost_has_a_row(self):
        text = guide(What_it_costs=COSTS.replace("| Stack |", "| Heap |"))
        self.assertTrue(any("the table of costs has the rows" in p for p in problems(text)))

    def test_a_number_names_its_source(self):
        text = guide(What_it_costs=COSTS.replace("| RAM | not measured yet | not measured yet |", "| RAM | 960 bytes | |"))
        self.assertTrue(any("RAM links its source" in p for p in problems(text)))

    def test_a_claim_without_a_source_is_refused(self):
        row = "| RAM | 960 bytes | not measured yet |"
        text = guide(What_it_costs=COSTS.replace("| RAM | not measured yet | not measured yet |", row))
        self.assertTrue(any("RAM has no source" in p for p in problems(text)))

    def test_a_linked_source_passes(self):
        row = "| RAM | 960 bytes a row | [lists.md](https://example.org/lists.md), 2026-11-17 |"
        text = guide(What_it_costs=COSTS.replace("| RAM | not measured yet | not measured yet |", row))
        self.assertEqual(problems(text), [])


class Rules(unittest.TestCase):
    def test_the_block_lists_each_rule_with_its_sentence(self):
        block = docs.rules_block("no-boilerplate-4")
        sentence = next(r["rule"] for r in rules.load()["rules"] if r["id"] == "no-boilerplate-4")
        self.assertIn(f"- [`no-boilerplate-4`](rules.md#no-boilerplate-4): {sentence}\n", block)

    def test_a_stale_block_fails_and_sync_writes_it(self):
        stale = "<!-- rules: no-boilerplate-4 -->\n- old text\n<!-- rules: end -->\n"
        self.assertTrue(any("are stale" in p for p in docs.rules_problems(PAGE, stale)))
        self.assertEqual(docs.synced(stale), docs.rules_block("no-boilerplate-4"))

    def test_an_unknown_rule_fails(self):
        text = "<!-- rules: no-such-1 -->\n<!-- rules: end -->\n"
        self.assertTrue(any("no rule is called no-such-1" in p for p in docs.rules_problems(PAGE, text)))

    def test_the_rules_section_holds_a_block(self):
        self.assertTrue(any("Rules: the section holds a block" in p for p in problems(guide(Rules="None.\n"))))

    def test_a_guide_lists_the_rules_that_name_it(self):
        page = docs.DOCS / "lists.md"
        missing = docs.guide_rule_problems(page, docs.rules_block("no-boilerplate-4"))
        self.assertTrue(any("fast-run-2" in p for p in missing))


class Readme(unittest.TestCase):
    def test_a_cpp_block_without_a_snippet_line_fails(self):
        found = docs.page_problems(docs.README, "# CppReflectUI\n\n```cpp\nint x;\n```\n", set())
        self.assertEqual(found, ["README.md: 1 C++ block(s) without a `<!-- snippet: -->` line: show a part of a built file"])

    def test_a_snippet_passes_and_a_stale_one_fails(self):
        code = docs.source_of("tests/fail/each_plain_key.cpp", None)
        fresh = f"<!-- snippet: tests/fail/each_plain_key.cpp -->\n```cpp\n{code}```\n"
        self.assertEqual(docs.page_problems(docs.README, fresh, set()), [])
        stale = fresh.replace("```cpp\n", "```cpp\n// changed\n")
        self.assertTrue(any("differs from the file" in p for p in docs.page_problems(docs.README, stale, set())))

    def test_it_is_checked_but_not_rendered(self):
        self.assertIn(docs.README, docs.checked())
        self.assertNotIn(docs.README, docs.pages())


class Markers(unittest.TestCase):
    def test_a_marker_without_a_code_block_fails(self):
        text = "Intro.\n\n<!-- snippet: tests/fail/each_plain_key.cpp -->\n\nMore text.\n"
        self.assertEqual(docs.snippet_problems(PAGE, text),
                         ["docs/example-guide.md:3: the line `<!-- snippet: tests/fail/each_plain_key.cpp -->` "
                          "has no code block on the next line, so the page shows no code"])

    def test_a_marker_with_its_code_block_passes(self):
        code = docs.source_of("tests/fail/each_plain_key.cpp", None)
        text = f"<!-- snippet: tests/fail/each_plain_key.cpp -->\n```cpp\n{code}```\n"
        self.assertEqual(docs.snippet_problems(PAGE, text), [])


class OutlineList(unittest.TestCase):
    def test_a_name_that_is_no_page_fails(self):
        self.assertEqual(docs.outline_name_problems({"lists.md", "list.md"}),
                         ["docs/docs.json: the outline names list.md, which is no page"])


class Links(unittest.TestCase):
    def test_limits_link_the_status_page(self):
        self.assertTrue(any("status page" in p for p in problems(guide(Limits="Nothing yet.\n"))))

    def test_names_link_the_reference_data(self):
        self.assertTrue(any("reference data" in p for p in problems(guide(Names="None.\n"))))



class FilesForCrawlers(unittest.TestCase):
    CONFIG = {"title": "CppReflectUI", "summary": "One line.", "about": "What it is.",
              "choose_when": ["You use LVGL."], "choose_else": ["You use Clang."],
              "start_here": ["quick-start.md"], "for_agents": "Every page below is Markdown.",
              "site": "https://example.org/"}

    def test_the_sitemap_lists_every_address_and_no_date(self):
        xml = docs.sitemap(["https://example.org/", "https://example.org/docs/state.html"])
        self.assertIn("<loc>https://example.org/docs/state.html</loc>", xml)
        self.assertNotIn("lastmod", xml)
        self.assertTrue(xml.startswith('<?xml version="1.0" encoding="UTF-8"?>'))

    def test_robots_admits_every_crawler_and_names_the_sitemap(self):
        text = docs.robots("https://example.org/")
        self.assertIn("User-agent: *\nAllow: /\n", text)
        self.assertIn("User-agent: ClaudeBot\nAllow: /\n", text)
        self.assertIn("User-agent: GPTBot\nAllow: /\n", text)
        self.assertNotIn("Disallow", text)
        self.assertTrue(text.endswith("Sitemap: https://example.org/sitemap.xml\n"))

    def test_the_site_lists_the_documentation_and_the_cost_page(self):
        found = docs.site_pages(json.loads((docs.DOCS / "docs.json").read_text()))
        self.assertEqual(found[0], "index.html")
        self.assertIn("metrics.html", found)
        self.assertIn("docs/index.html", found)
        self.assertIn("docs/quick-start.html", found)

    def test_llms_txt_says_what_it_is_and_when_to_choose_it(self):
        text = "\n".join(docs.llms_header(self.CONFIG))
        for part in ("# CppReflectUI", "> One line.", "What it is.", "## When to choose it", "- You use LVGL.",
                     "## When to choose something else", "- You use Clang.", "## Start here",
                     "(https://example.org/docs/quick-start.md)"):
            self.assertIn(part, text)


class SiteFigures(unittest.TestCase):
    PAGE = ('<!-- snippet: examples/quick_start/main.cpp state -->\n<figure class="code">\n'
            '<figcaption>x</figcaption>\n<pre tabindex="0"><code>{}</code></pre>\n</figure>')

    def test_sync_writes_the_highlighted_part_of_the_file(self):
        text = docs.site_synced(self.PAGE.format("old"))
        self.assertIn('<span class="t">crui::state</span>', text)
        self.assertEqual(docs.site_snippet_problems("index.html", text), [])

    def test_a_figure_that_differs_from_its_file_fails(self):
        found = docs.site_snippet_problems("index.html", self.PAGE.format("constinit int speed;"))
        self.assertTrue(any("differs from the file" in p for p in found))


if __name__ == "__main__":
    unittest.main()
