"""Which tests of tools/mutation_tests.json cannot judge their header: those that do not include it.

A test is a target of `targets` or a compile-fail test that `tests` matches. Its sources are read from
tests/CMakeLists.txt, and their includes are followed through the files of the repository. The project has no
`#if`, so what a file includes is what the compiler reads. A compile-fail test named exactly (`^fail_x$`) must
include the header. A prefix (`fail_x_`) may match some that do not, as long as one does. A test of a missing
header (fail_missing_header_*) leaves its header out on purpose.
"""

import functools
import pathlib
import re

INCLUDE = re.compile(r'^[ \t]*#[ \t]*include[ \t]*[<"]([^">]+)[">]', re.M)
# A file name of an add_executable or add_library, with the variables that tests/CMakeLists.txt uses.
TARGET = r"(?:add_executable|add_library|target_sources)\(\s*{name}\s([^)]*)\)"
LINKED = r"target_link_libraries\(\s*{name}\s([^)]*)\)"
FAIL_PREFIX = "fail_"
MISSING_HEADER = "fail_missing_header_"


@functools.lru_cache(maxsize=None)
def includes_of(path, root):
    """The files of the repository that `path` includes."""
    found = []
    for name in INCLUDE.findall(path.read_text()):
        candidates = (base / name for base in (path.parent, root / "include", root / "tests", root / "examples"))
        found += [candidate.resolve() for candidate in candidates if candidate.is_file()][:1]
    return tuple(found)


def closure(sources, root):
    seen, left = set(), [source.resolve() for source in sources]
    while left:
        path = left.pop()
        if path not in seen:
            seen.add(path)
            left += includes_of(path, root)
    return seen


def listed(listing, root):
    """The text of a CMake file with the variables that name directories of sources written out."""
    text = listing.read_text()
    for name, value in re.findall(r"^set\((\w+) (\$\{PROJECT_SOURCE_DIR\}/\S+)\)$", text, re.M):
        text = text.replace("${" + name + "}", value)
    return text.replace("${CMAKE_CURRENT_SOURCE_DIR}", str(listing.parent)).replace("${PROJECT_SOURCE_DIR}", str(root))


def sources_of(target, root, seen=frozenset()):
    """The .cpp files of `target` and of the targets of the repository it links, or [] when none was found."""
    sources = []
    listing = root / "tests/CMakeLists.txt"
    text = listed(listing, root)
    for arguments in re.findall(TARGET.format(name=re.escape(target)), text):
        sources += [listing.parent / word for word in arguments.split() if word.endswith(".cpp")]
    for arguments in re.findall(LINKED.format(name=re.escape(target)), text):
        for word in set(arguments.split()) - seen - {target}:
            sources += sources_of(word, root, seen | {target})
    # cppreflectui_test(x) declares x with tests/x.cpp, which no line names; target_sources adds to it.
    sources.append(root / "tests" / f"{target}.cpp")
    return [path for path in sources if path.is_file()]


def compile_fail_tests(root):
    """{test name: source} of the compile-fail tests that include their header on purpose."""
    named = {FAIL_PREFIX + path.stem: path for path in sorted((root / "tests/fail").glob("*.cpp"))}
    return {name: path for name, path in named.items() if not name.startswith(MISSING_HEADER)}


def wrong_patterns(entry, wanted, root):
    """The compile-fail tests that the alternatives of `tests` match and that cannot judge the header."""
    found = []
    for alternative in entry["tests"].split("|"):
        matched = {name: path for name, path in compile_fail_tests(root).items() if re.search(alternative, name)}
        outside = [name for name, path in matched.items() if wanted not in closure([path], root)]
        if alternative.endswith("$") or len(outside) == len(matched):
            found += outside
    return found


def mistakes(config, root):
    """One line for each test of each header that cannot judge it, sorted."""
    found = []
    for header, entry in config["headers"].items():
        wanted = (root / header).resolve()
        for target in (entry.get("targets") or "").split():
            sources = sources_of(target, root)
            if not sources:
                found.append(f"{header}: the sources of the target {target} were not found")
            elif wanted not in closure(sources, root):
                found.append(f"{header}: {target} does not include it")
        found += [f"{header}: {name} does not include it" for name in wrong_patterns(entry, wanted, root)]
    return sorted(set(found))
