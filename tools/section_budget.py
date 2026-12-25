#!/usr/bin/env python3
"""Fails when sections of a program take more memory than a budget.

It reads what `size -A` prints for a program and adds up the sections named:

    arm-none-eabi-size -A app.elf | section_budget.py --most 20000 .data .bss
    section_budget.py --budget own_ram_budget --sizes sizes.txt .dram0.data .dram0.bss

A budget file holds the number of bytes on a line of its own; a line that starts
with # says where the number comes from.

The exit status is 1 when the sum is over the budget and when the program has
none of a named section, so a section that was renamed does not pass unseen.
"""

import argparse
import sys


def sections_of(text):
    """The size of each section in the output of `size -A`."""
    sizes = {}
    for line in text.splitlines():
        parts = line.split()
        if len(parts) >= 2 and parts[0].startswith(".") and parts[1].isdigit():
            sizes[parts[0]] = int(parts[1])
    return sizes


def judge(sizes, names, most):
    """What to say, and whether the sections fit."""
    missing = [name for name in names if name not in sizes]
    if missing:
        return f"the program has no section {', '.join(missing)}", False
    used = sum(sizes[name] for name in names)
    if used > most:
        return f"{' + '.join(names)}: {used} bytes, {used - most} over the budget of {most}", False
    return f"{' + '.join(names)}: {used} bytes of {most}, {most - used} free", True


def budget_in(path):
    """The number of a budget file."""
    with open(path, encoding="utf-8") as file:
        numbers = [line.strip() for line in file if line.strip() and not line.startswith("#")]
    if len(numbers) != 1 or not numbers[0].isdigit():
        sys.exit(f"section_budget: {path} must hold one number of bytes beside its # lines")
    return int(numbers[0])


def arguments(argv):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("sections", nargs="+", help="the sections to add up")
    limit = parser.add_mutually_exclusive_group(required=True)
    limit.add_argument("--most", type=int, help="the budget in bytes")
    limit.add_argument("--budget", help="a file that holds the budget")
    parser.add_argument("--sizes", help="a file with the output of size -A; the input when not given")
    return parser.parse_args(argv)


def main(argv=None):
    args = arguments(argv)
    if args.sizes:
        with open(args.sizes, encoding="utf-8") as file:
            text = file.read()
    else:
        text = sys.stdin.read()
    most = args.most if args.most is not None else budget_in(args.budget)
    said, fits = judge(sections_of(text), args.sections, most)
    print(f"section_budget: {said}")
    return 0 if fits else 1


if __name__ == "__main__":
    sys.exit(main())
