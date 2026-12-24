#include "link_text.hpp"

using board::after_the_scheme;

static_assert(after_the_scheme("https://example.org/a.ics") == "example.org/a.ics");
static_assert(after_the_scheme("webcal://example.org/a.ics") == "example.org/a.ics");
static_assert(!after_the_scheme("http://example.org/a.ics"));
static_assert(!after_the_scheme("https://") && !after_the_scheme("webcal://") && !after_the_scheme(""));
static_assert(!after_the_scheme("example.org/a.ics") && !after_the_scheme(" https://example.org"));
static_assert(!after_the_scheme("https://example.org/a b") && !after_the_scheme("https://example.org/a\r\nHost: b"));

int main() {}
