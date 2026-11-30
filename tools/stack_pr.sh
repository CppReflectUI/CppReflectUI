#!/bin/sh
# The stack of one run-time view.set on a Cortex-M4 (examples/mcu/set_probe.cpp), on this commit
# and on the commit it merges into, judged as the nightly judges the probe set_stack
# (tools/metrics/probes.json, tools/cost_history.py judge-pr). Exits 1 for a rise above the block
# limit or above the budget of tools/stack_budget.py. Needs the Arm toolchain (tools/arm-toolchain.sh).
#
#   tools/stack_pr.sh origin/main      prints the table, and writes it to $GITHUB_STEP_SUMMARY in CI
set -eu
cd "$(dirname "$0")/.."
base_ref="${1:?the branch the change merges into, such as origin/main}"
report=examples/mcu/CMakeFiles/set_stack_probe.dir/set_probe.cpp.su
out=build/stack-pr
mkdir -p "${out}"
# The base tree is a worktree with no build/_tools of its own: both trees use this one's libraries.
CPPREFLECTUI_ARM_SYSROOT="${CPPREFLECTUI_ARM_SYSROOT:-$(pwd)/build/_tools/arm/arm-none-eabi}"
export CPPREFLECTUI_ARM_SYSROOT

# The probe is one file: only it is built, in each tree.
probe() {
  (cd "$1" && cmake --preset arm-m4 > /dev/null && cmake --build --preset arm-m4 --target set_stack_probe > /dev/null)
  python3 tools/compile_cost.py stack "$1/build/arm-m4/${report}" set_stack > "$2"
}

probe . "${out}/head.json"
base="$(git merge-base HEAD "${base_ref}")"
rm -rf "${out}/base-tree"
git worktree add --detach "${out}/base-tree" "${base}" > /dev/null
trap 'git worktree remove --force "${out}/base-tree"' EXIT
probe "${out}/base-tree" "${out}/base.json"

status=0
python3 tools/cost_history.py judge-pr --base "${out}/base.json" --head "${out}/head.json" > "${out}/table.md" || status=1
python3 tools/stack_budget.py "build/arm-m4/${report}" || status=1
cat "${out}/table.md"
if [ -n "${GITHUB_STEP_SUMMARY:-}" ]; then
  { echo '### The stack of one run-time set on a Cortex-M4'; cat "${out}/table.md"; } >> "${GITHUB_STEP_SUMMARY}"
fi
exit "${status}"
