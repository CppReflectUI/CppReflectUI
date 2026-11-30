# Contributing to CppReflectUI

Thank you for helping. This file says how to build, which checks a change passes, and how a pull request is written. Funding and commercial support are on the page [Contributing and funding](docs/contributing.md).

## Build and test

You need GCC 16.2 or newer, CMake 3.30 or newer and Ninja. CMake fetches the pinned LVGL.

```sh
cmake --preset host-v96 && cmake --build --preset host-v96 && ctest --preset host-v96 -j 8
cmake --preset host-v10 && cmake --build --preset host-v10 && ctest --preset host-v10 -j 8
```

Every change passes both presets: LVGL v9.6.0 and the pinned v10. The compile-fail tests need no build: `ctest --preset host-v96 -L compile-fail -j 8` after configuring.

A change to the documentation or the site runs the checks of the pages, which need Python 3 and, to render, pandoc:

```sh
python3 tools/docs.py check
python3 tools/check_readme.py
python3 tools/docs.py build && python3 tools/check_site.py
```

The pull request runs the rest: the sanitizers, the analyzer, the editor stubs, the stack of one `set` on a Cortex-M4, and CRAP. [The status page](https://cppreflectui.github.io/status.html#checks) lists them.

## What a change brings with it

[CLAUDE.md](CLAUDE.md) holds the rules of the code, for people and for agents alike. The ones a first change meets most:

- A new mistake is a compile error that says how to fix it, with a compile-fail test in `tests/fail/`.
- The library throws nothing, and its headers hold no macro and no `#if`.
- A change of syntax or form updates `README.md` in the same pull request.
- A code block on a page is a snippet of a file that a test builds: `python3 tools/docs.py sync` writes it.
- A number on a page is written by `tools/page_numbers.py`, never typed.

## Commits

- Work on a branch of your own and open a pull request to `main`.
- One logical change a commit, with a [conventional](https://www.conventionalcommits.org/) subject such as `fix(tree): ...`. ASCII only in commit messages.
- To bring a branch up to date, merge `main` into it. Do not rebase a branch that is pushed.

### Sign off every commit

Every commit carries a `Signed-off-by:` line with the name and e-mail address of its author, by which you certify the [Developer Certificate of Origin](https://developercertificate.org/): that you wrote the change, or may contribute it, under the project's licence. `git commit -s` adds the line.

The check `dco` fails a pull request with a commit that has no such line. It skips merge commits, such as the ones that bring `main` into a branch, and commits made by bots. To sign off commits you already made, `git rebase --signoff main` and push them again: that is the one rebase we ask for, before a review starts.

## Work done with an AI agent

Work done with the help of an AI agent is welcome. Say so in the pull request: which agent, and what it did. You are its author: you signed it off, you have read it, and you answer the review.

## The pull request

The template asks for the outcome in one sentence, then what changed, why, and how it was checked. Show the change when it can be seen: a picture of the screen before and after, or a test that fails without it.

## Licence

CppReflectUI is MIT ([LICENSE](LICENSE)). A contribution is under the same licence. A part taken from another project keeps its notice, and is listed in [NOTICE.md](NOTICE.md).
