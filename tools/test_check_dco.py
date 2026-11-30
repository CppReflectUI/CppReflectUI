#!/usr/bin/env python3
"""Tests of tools/check_dco.py, on a repository made for each test. Run: python3 tools/test_check_dco.py"""

import contextlib
import io
import os
import pathlib
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import check_dco  # noqa: E402

AUTHOR = ("Ada Lovelace", "ada@example.org")
# git with no configuration of the machine or the user: the test sees only what it sets.
CLEAN = {"GIT_CONFIG_NOSYSTEM": "1", "GIT_CONFIG_GLOBAL": os.devnull, "HOME": os.devnull}


class Repository:
    def __init__(self, folder: str):
        self.folder = folder
        self.git("init", "-q", "-b", "main")
        self.commit("base", signed=True)

    def git(self, *args: str, author=AUTHOR) -> str:
        env = dict(os.environ, **CLEAN, GIT_AUTHOR_NAME=author[0], GIT_AUTHOR_EMAIL=author[1],
                   GIT_COMMITTER_NAME=author[0], GIT_COMMITTER_EMAIL=author[1])
        return subprocess.run(["git", "-c", "commit.gpgsign=false", *args], cwd=self.folder, env=env,
                              capture_output=True, text=True, check=True).stdout.strip()

    def commit(self, subject: str, signed: bool, author=AUTHOR, trailer: str | None = None) -> str:
        pathlib.Path(self.folder, subject.replace(" ", "_")).write_text(subject)
        self.git("add", "-A")
        message = subject + (f"\n\n{trailer}" if trailer else "")
        self.git("commit", "-q", *(["-s"] if signed else []), "-m", message, author=author)
        return self.git("rev-parse", "HEAD")

    def verdicts(self, base: str = "main") -> dict[str, str | None]:
        found = check_dco.commits(base, "HEAD", cwd=self.folder)
        remedies = check_dco.remediated(found)
        return {c["message"].splitlines()[0]: check_dco.verdict(c, remedies) for c in found}


class Dco(unittest.TestCase):
    def setUp(self):
        self.repo = Repository(self.enterContext(tempfile.TemporaryDirectory()))
        self.repo.git("checkout", "-q", "-b", "topic")

    def test_a_signed_off_commit_passes(self):
        self.repo.commit("feat: signed", signed=True)
        self.assertEqual(self.repo.verdicts(), {"feat: signed": None})

    def test_a_commit_without_the_line_fails(self):
        self.repo.commit("feat: unsigned", signed=False)
        self.assertEqual(self.repo.verdicts(), {"feat: unsigned": "no Signed-off-by line"})

    def test_a_sign_off_by_someone_else_fails(self):
        self.repo.commit("feat: other", signed=False, trailer="Signed-off-by: Bob <bob@example.org>")
        self.assertIn("not by its author", self.repo.verdicts()["feat: other"])

    def test_the_address_is_compared_without_case(self):
        self.repo.commit("feat: case", signed=False, trailer="Signed-off-by: Ada Lovelace <ADA@example.org>")
        self.assertIsNone(self.repo.verdicts()["feat: case"])

    def test_a_merge_of_main_into_the_branch_is_skipped(self):
        self.repo.commit("feat: signed", signed=True)
        self.repo.git("checkout", "-q", "main")
        self.repo.commit("fix: on main", signed=True)
        base = self.repo.git("rev-parse", "HEAD")
        self.repo.git("checkout", "-q", "topic")
        self.repo.git("merge", "-q", "--no-ff", "--no-edit", "main")  # as "Update branch" does: no sign-off
        found = self.repo.verdicts(base)
        self.assertEqual(found["Merge branch 'main' into topic"], "skip: a merge commit")
        self.assertIsNone(found["feat: signed"])

    def test_a_bot_is_skipped(self):
        bot = ("dependabot[bot]", "49699333+dependabot[bot]@users.noreply.github.com")
        self.repo.commit("build(deps): bump", signed=False, author=bot)
        self.assertEqual(self.repo.verdicts(), {"build(deps): bump": "skip: a bot"})

    def remediation(self, sha: str, who=AUTHOR, signed=True, subject="chore: remediation") -> None:
        line = f"I, {who[0]} <{who[1]}>, hereby add my Signed-off-by to this commit: {sha}"
        self.repo.commit(subject, signed=False, author=who,
                         trailer=line + (f"\n\nSigned-off-by: {who[0]} <{who[1]}>" if signed else ""))

    def test_a_later_commit_remediates_an_unsigned_one(self):
        sha = self.repo.commit("feat: unsigned", signed=False)
        self.remediation(sha)
        found = self.repo.verdicts()
        self.assertIsNone(found["feat: unsigned"])
        self.assertIsNone(found["chore: remediation"])

    def test_the_first_seven_characters_of_the_sha_are_enough(self):
        self.remediation(self.repo.commit("feat: unsigned", signed=False)[:7])
        self.assertIsNone(self.repo.verdicts()["feat: unsigned"])

    def test_six_characters_are_not(self):
        self.remediation(self.repo.commit("feat: unsigned", signed=False)[:6])
        self.assertEqual(self.repo.verdicts()["feat: unsigned"], "no Signed-off-by line")

    def test_a_remediation_without_a_sign_off_does_not_count(self):
        self.remediation(self.repo.commit("feat: unsigned", signed=False), signed=False)
        self.assertEqual(self.repo.verdicts()["feat: unsigned"], "no Signed-off-by line")

    def test_a_remediation_by_another_person_does_not_count(self):
        bob = ("Bob Builder", "bob@example.org")
        self.remediation(self.repo.commit("feat: unsigned", signed=False), who=bob)
        self.assertEqual(self.repo.verdicts()["feat: unsigned"], "no Signed-off-by line")

    def test_a_remediation_of_another_commit_does_not_count(self):
        self.repo.commit("feat: unsigned", signed=False)
        self.remediation("0123456789abcdef0123456789abcdef01234567")
        self.assertEqual(self.repo.verdicts()["feat: unsigned"], "no Signed-off-by line")

    def test_amending_the_last_commit_with_a_sign_off_passes(self):
        self.repo.commit("feat: unsigned", signed=False)
        self.repo.git("commit", "-q", "--amend", "-s", "--no-edit")
        self.assertIsNone(self.repo.verdicts()["feat: unsigned"])

    def test_main_fails_only_for_an_unsigned_commit(self):
        self.repo.commit("feat: signed", signed=True)
        cwd = os.getcwd()
        os.chdir(self.repo.folder)
        try:
            with contextlib.redirect_stdout(io.StringIO()):
                self.assertEqual(check_dco.main(["main", "HEAD"]), 0)
                self.repo.commit("feat: unsigned", signed=False)
                self.assertEqual(check_dco.main(["main", "HEAD"]), 1)
        finally:
            os.chdir(cwd)


if __name__ == "__main__":
    unittest.main()
