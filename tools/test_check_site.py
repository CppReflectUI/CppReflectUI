#!/usr/bin/env python3
"""Tests of tools/check_site.py. Run: python3 tools/test_check_site.py"""

import json
import pathlib
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import check_site  # noqa: E402


def page(text: str) -> check_site.Page:
    found = check_site.Page()
    found.feed(text)
    return found


class Loads(unittest.TestCase):
    def test_a_stylesheet_from_another_site_is_refused(self):
        found = page('<link rel="stylesheet" href="https://example.org/a.css">')
        self.assertTrue(check_site.reference_problems("index.html", found, {}))

    def test_a_canonical_address_on_the_site_s_domain_loads_nothing(self):
        found = page('<link rel="canonical" href="https://cppreflectui.github.io/status.html">')
        self.assertEqual(check_site.reference_problems("index.html", found, {}), [])

    def test_an_alternate_form_loads_nothing(self):
        self.assertFalse(check_site.loads("link", "href", "alternate"))

    def test_an_icon_loads(self):
        self.assertTrue(check_site.loads("link", "href", "icon"))

    def test_an_image_loads(self):
        self.assertTrue(check_site.loads("img", "src"))



import site_meta  # noqa: E402

FOOTER = (f'<footer><p>It builds on LVGL and is {site_meta.DISCLAIMER}.</p>'
          f'<a href="llms.txt">llms.txt</a></footer>')


def described(path="status.html", head=None, footer=FOOTER) -> str:
    """A page that says all a crawler needs about itself, with its head or footer replaced."""
    tags = site_meta.head(path, "Status: CppReflectUI", "What works.") if head is None else head
    return f'<head><meta name="description" content="What works."><meta name="text-scale" content="scale">\n{tags}</head><body>{footer}</body>'


def problems_of(text, path="status.html"):
    return check_site.description_problems(path, page(text))


class Description(unittest.TestCase):
    def test_a_page_with_every_tag_passes(self):
        self.assertEqual(problems_of(described()), [])

    def test_a_page_that_ignores_the_text_size_of_the_system_fails(self):
        text = described().replace('<meta name="text-scale" content="scale">', "")
        self.assertTrue(any("text-scale" in p for p in problems_of(text)))

    def test_a_page_without_a_canonical_address_fails(self):
        text = described().replace('<link rel="canonical"', '<link rel="x"')
        self.assertTrue(any("canonical" in p for p in problems_of(text)))

    def test_a_canonical_address_of_another_page_fails(self):
        self.assertTrue(any("canonical" in p for p in problems_of(described("agents.html"))))

    def test_a_page_without_json_ld_fails(self):
        text = described(head=site_meta.head("status.html", "S", "What works.").split("<script")[0])
        self.assertTrue(any("no JSON-LD" in p for p in problems_of(text)))

    def test_json_ld_that_does_not_parse_fails(self):
        text = described().replace('{"@context"', '{"@context" "')
        self.assertTrue(any("does not parse" in p for p in problems_of(text)))

    def test_json_ld_that_names_another_repository_fails(self):
        text = described().replace(site_meta.REPOSITORY, "https://github.com/someone/else")
        self.assertTrue(any("codeRepository" in p for p in problems_of(text)))

    def test_a_footer_without_llms_txt_fails(self):
        text = described(footer=FOOTER.replace("llms.txt", "other.txt"))
        self.assertTrue(any("llms.txt" in p for p in problems_of(text)))

    def test_a_footer_without_the_disclaimer_fails(self):
        text = described(footer=FOOTER.replace(site_meta.DISCLAIMER, "a project"))
        self.assertTrue(any("not affiliated" in p for p in problems_of(text)))

    def test_a_preview_picture_from_elsewhere_fails(self):
        text = described().replace(site_meta.SITE + site_meta.PREVIEW, "https://example.org/a.png")
        self.assertTrue(any("og:image" in p for p in problems_of(text)))

    def test_the_demos_are_not_described(self):
        self.assertEqual(problems_of("<head></head>", "demo/bounce/index.html"), [])

    def test_the_json_ld_may_add_keys_such_as_the_version(self):
        text = described().replace('"name": "CppReflectUI"', '"name": "CppReflectUI", "version": "0.1.0"')
        self.assertEqual(problems_of(text), [])



class Crawlers(unittest.TestCase):
    """robots.txt and sitemap.xml, in a site of two pages made for the test."""

    def site(self, robots, listed):
        folder = pathlib.Path(self.enterContext(tempfile.TemporaryDirectory()))
        (folder / "index.html").write_text("")
        (folder / "status.html").write_text("")
        (folder / "robots.txt").write_text(robots)
        rows = "".join(f"<url><loc>{site_meta.SITE}{p}</loc></url>" for p in listed)
        (folder / "sitemap.xml").write_text(
            f'<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">{rows}</urlset>')
        self.enterContext(mock.patch.object(check_site, "SITE", folder))
        return check_site.crawler_problems(["index.html", "status.html"])

    ROBOTS = f"User-agent: *\nAllow: /\n\nSitemap: {site_meta.SITE}sitemap.xml\n"

    def test_a_site_that_lists_every_page_passes(self):
        self.assertEqual(self.site(self.ROBOTS, ["", "status.html"]), [])

    def test_a_page_the_sitemap_leaves_out_fails(self):
        self.assertIn("sitemap.xml does not list status.html", self.site(self.ROBOTS, [""]))

    def test_an_address_that_is_no_page_fails(self):
        found = self.site(self.ROBOTS, ["", "status.html", "gone.html"])
        self.assertTrue(any("gone.html" in p for p in found))

    def test_robots_that_shut_crawlers_out_fails(self):
        found = self.site("User-agent: *\nDisallow: /\n", ["", "status.html"])
        self.assertTrue(any("does not admit" in p for p in found))

    def test_robots_without_the_sitemap_fails(self):
        found = self.site("User-agent: *\nAllow: /\n", ["", "status.html"])
        self.assertIn("robots.txt does not name the sitemap", found)




class Structure(unittest.TestCase):
    def problems(self, body):
        return check_site.structure_problems("x.html", page(body))

    GOOD = '<nav aria-label="Main"></nav><h1>a</h1><h2>b</h2><h3>c</h3><h2>d</h2><div class="table" tabindex="0"></div>'

    def test_a_page_in_order_passes(self):
        self.assertEqual(self.problems(self.GOOD), [])

    def test_two_h1_fail(self):
        self.assertTrue(any("2 <h1>" in p for p in self.problems(self.GOOD + "<h1>again</h1>")))

    def test_no_h1_fails(self):
        self.assertTrue(any("0 <h1>" in p for p in self.problems("<h2>b</h2>")))

    def test_a_skipped_level_fails(self):
        self.assertTrue(any("<h3> follows <h1>" in p for p in self.problems("<h1>a</h1><h3>c</h3>")))

    def test_coming_back_up_is_no_skip(self):
        self.assertEqual(self.problems("<h1>a</h1><h2>b</h2><h3>c</h3><h2>d</h2>"), [])

    def test_a_nav_without_a_name_fails(self):
        self.assertTrue(any("<nav> without a non-blank aria-label" in p for p in self.problems("<h1>a</h1><nav></nav>")))

    def test_a_table_the_keyboard_cannot_reach_fails(self):
        self.assertTrue(any("tabindex" in p for p in self.problems('<h1>a</h1><div class="table mt"></div>')))

    def test_only_tabindex_0_puts_a_table_in_the_tab_order(self):
        for value in ('tabindex="-1"', 'tabindex=""', 'tabindex="abc"', 'tabindex="1"', "tabindex", ""):
            found = self.problems(f'<h1>a</h1><nav aria-label="m"></nav><div class="table" {value}></div>')
            self.assertTrue(any("tabindex" in p for p in found), value)
        self.assertEqual(self.problems('<h1>a</h1><nav aria-label="m"></nav><div class="table" tabindex="0"></div>'), [])

    def test_a_blank_aria_label_does_not_name_a_nav(self):
        for value in ('aria-label=""', 'aria-label="  "', ""):
            self.assertTrue(any("aria-label" in p for p in self.problems(f"<h1>a</h1><nav {value}></nav>")), value)


class Release(unittest.TestCase):
    def setUp(self):
        self.version, self.date = check_site.released()
        self.data = '{"@type": "SoftwareSourceCode", "version": "%s"}'

    def problems(self, line, version=None):
        found = page(f'<script type="application/ld+json">{self.data % (version or self.version)}</script>')
        return check_site.release_problems(f"<p><!-- release -->{line}<!-- /release --></p>", found)

    def test_the_version_of_cmake_has_a_dated_heading(self):
        self.assertRegex(self.date or "", r"^\d{4}-\d\d-\d\d$")

    def test_the_line_of_the_version_passes(self):
        self.assertEqual(self.problems(check_site.release_line(self.version, self.date)), [])

    def test_a_line_of_another_version_fails(self):
        self.assertTrue(self.problems(check_site.release_line("9.9.9", self.date)))

    def test_json_ld_of_another_version_fails(self):
        found = self.problems(check_site.release_line(self.version, self.date), "9.9.9")
        self.assertTrue(any("JSON-LD's version" in p for p in found))



class Faq(unittest.TestCase):
    QUESTION = '<details class="faq"><summary>What is it?</summary><p>A <a href="x">framework</a>.</p></details>'

    def data(self, answer="A framework."):
        faq = {"@type": "FAQPage", "mainEntity": [
            {"@type": "Question", "name": "What is it?", "acceptedAnswer": {"@type": "Answer", "text": answer}}]}
        return page(f'<script type="application/ld+json">{json.dumps(faq)}</script>')

    def test_questions_that_equal_the_json_ld_pass(self):
        self.assertEqual(check_site.faq_problems(self.QUESTION, self.data()), [])

    def test_an_answer_changed_on_the_page_alone_fails(self):
        found = check_site.faq_problems(self.QUESTION.replace("framework", "library"), self.data())
        self.assertTrue(any("first at: What is it?" in p for p in found))

    def test_a_question_missing_from_the_json_ld_fails(self):
        found = check_site.faq_problems(self.QUESTION * 2, self.data())
        self.assertTrue(any("2 shown, 1 in the JSON-LD" in p for p in found))

    def test_a_page_without_questions_fails(self):
        self.assertTrue(check_site.faq_problems("<p>none</p>", self.data()))


if __name__ == "__main__":
    unittest.main()
