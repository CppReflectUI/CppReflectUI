# GCC 16.2: a `co_await` on the right of `&&` in a `while` condition is not skipped

Measured 2027-01-02 with `g++-16 (Homebrew GCC 16.2.0)`, `-std=c++26`, at `-O0` and `-O2`.

In `while (!flag && co_await wait{}) body;` with `flag` true, the coroutine suspends in `wait` all the same. The body does not run and the loop ends when it resumes, so only the suspension shows. The same condition in an `if`, and `flag || !co_await wait{}` in an `if`, do not suspend. An awaiter whose `await_ready` is true hides it.

```cpp
task loop_form(bool flag) {
  while (!flag && co_await sleep_like{}) co_return true;  // suspends with flag true
  co_return false;
}
task if_form(bool flag) {
  if (!flag && co_await sleep_like{}) co_return true;  // does not suspend
  co_return false;
}
```

`task` is a lazy-free coroutine type (`initial_suspend` never), `sleep_like` an awaiter whose `await_ready` is false and whose `await_suspend` counts.

Found in `crui::settled`: a wait that had no memory to hear its display armed a timer and slept although it was to give up at once. Written as `if (flag) co_return false;` before the loop. Test: `a_wait_that_cannot_hear_its_display_gives_up` in `tests/settled.cpp`.

Not filed: whether GCC Bugzilla has it is not checked, and filing is the owner's call.
