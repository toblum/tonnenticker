"""Proves that the privacy check finds what must never be published.

Every sample is made up and assembled at runtime, so that this file passes the check itself.
"""

import os
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CHECK = os.path.join(ROOT, "scripts", "privacy_check.py")
HOOKS = os.path.join(ROOT, ".githooks")
NOREPLY = "someone@users.noreply.github.com"
PRIVATE_EMAIL = "someone" + "@" + "private-mail.de"

FORBIDDEN = {
    "email": "Contact: " + PRIVATE_EMAIL,
    "mac": "MAC: " + ":".join(["3c", "61", "05", "1a", "2b", "4c"]),
    "ip": "Connected as " + ".".join(["192", "168", "178", "23"]),
    "wifi": 'const char* wifi_pass' + 'word = "hunter2hunter2";',
    "ssid": '"ssid"' + ': "Familie Muster"',
    "env file style": "WIFI_" + "PASSWORD=hunter2hunter2",
    "api key": "api_k" + "ey: '0123456789abcdef'",
    "authorization": "Authorization" + ": ApiKey " + "0123456789abcdef",
    "authorization in code": 'header("Author' + 'ization", "Bearer 0123456789abcdef");',
    "authorization in curl": "curl -H 'author" + "ization: Basic aHVudGVyMjpodW50ZXIy'",
    "unquoted, wifi": "wifi_pass" + "word: hunter2hunter2",
    "unquoted, network": "  - ss" + "id: Familie Muster  # at home",
    "unquoted, key": "  api-k" + "ey: 0123456789abcdef",
    "quoted word": 'SS' + 'ID="None"',
    "quoted word in YAML": "pass" + 'word: "write"',
    "github": "ghp_" + "a1B2" * 9,
    "private key": "-----BEGIN RSA " + "PRIVATE KEY-----",
    "german address": "Er wohnt in der Lindenstraße" + " 12a.",
    "abbreviated address": "Lindenstr." + " 12",
    "street field": '"street"' + ': "Lindenallee"',
    "postcode field": '"postal_code"' + ': "12345"',
}

ALLOWED = [
    "Co-Authored-By: Claude <noreply@anthropic.com>",
    "git clone git@github.com:toblum/tonnenticker.git",
    "someone@example.com",
    "Am Markt 21, 28195 Bremen",
    '"street": "Am Markt", "postal_code": "28195"',
    "http://127.0.0.1:8080 and http://192.168.4.1",
    "AA:BB:CC:DD:EE:FF",
    'password = "test-password"',
    'password = ""',
    "password = read_password();",
    "token: ${{ secrets.GITHUB_TOKEN }}",
    "  id-token: write",
    "wifi_password: !secret wifi_password",
    "password: test-password",
    "password: <your password>",
    "ssid: str",
    "password:",
    "  password: '',",
    "std::string password;  // password: up to 63 characters",
    "Authorization: ApiKey …",
    '"Authorization": "ApiKey " + key',
    "Authorization: Bearer ${TOKEN}",
    "lvgl/lvgl@9.6.1, platform 55.03.313, icon@2x.png",
    '<input type="password" name="pin">',
]


class PrivacyCheckTest(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.repo = directory.name
        self.env = {
            key: value for key, value in os.environ.items() if not key.startswith("GIT_")
        }
        self.env.update(GIT_CONFIG_GLOBAL=os.devnull, GIT_CONFIG_SYSTEM=os.devnull)
        self.env.pop("PRIVATE_TERMS", None)
        self.git("init", "-q")
        self.git("config", "user.name", "Someone")
        self.git("config", "user.email", NOREPLY)

    def git(self, *arguments, check=True):
        return subprocess.run(
            ["git", *arguments], cwd=self.repo, env=self.env, check=check,
            capture_output=True, text=True,
        )

    def write(self, name, text):
        with open(os.path.join(self.repo, name), "w", encoding="utf-8") as file:
            file.write(text + "\n")
        self.git("add", "-f", name)

    def check(self, *arguments):
        return subprocess.run(
            [sys.executable, CHECK, *arguments], cwd=self.repo, env=self.env,
            capture_output=True, text=True,
        )

    def test_finds_private_data_without_repeating_it(self):
        for name, line in FORBIDDEN.items():
            with self.subTest(name):
                self.write("file.txt", "harmless\n" + line)
                result = self.check()
                self.assertEqual(1, result.returncode, result.stdout + result.stderr)
                self.assertIn("file.txt:2", result.stdout)
                self.assertNotIn(line, result.stdout + result.stderr)

    def test_accepts_public_examples(self):
        for line in ALLOWED:
            with self.subTest(line):
                self.write("file.txt", line)
                result = self.check()
                self.assertEqual(0, result.returncode, result.stdout + result.stderr)

    def test_finds_own_terms_from_a_local_file_or_the_environment(self):
        self.write("file.txt", "Our cat is called Mauzi.")
        self.assertEqual(0, self.check().returncode)

        self.env["PRIVATE_TERMS"] = "mauzi"
        self.assertEqual(1, self.check().returncode)
        del self.env["PRIVATE_TERMS"]

        with open(os.path.join(self.repo, ".git", "private-terms.txt"), "w") as file:
            file.write("# comment\nMAUZI\n")
        self.assertEqual(1, self.check().returncode)

    def test_never_prints_a_private_file_name(self):
        self.env["PRIVATE_TERMS"] = "mauzi"
        for name in ("Mauzi.txt", "Lindenstraße" + " 12.txt"):
            with self.subTest(name):
                self.write(name, "Call Mauzi")
                self.git("commit", "-qm", "Add")
                blob = self.git("rev-parse", "HEAD:" + name).stdout[:10]
                for mode in ((), ("--history",)):
                    result = self.check(*mode)
                    self.assertEqual(1, result.returncode)
                    self.assertNotIn(name[:5].lower(), (result.stdout + result.stderr).lower())
                    self.assertIn(blob, result.stdout)  # enough to find it with git
                self.git("rm", "-qf", name)
                self.git("commit", "-qm", "Remove")

    def test_rejects_files_that_hold_secrets(self):
        for name in (".env", "secrets.h", "wifi.local.json"):
            with self.subTest(name):
                self.write(name, "harmless")
                self.assertEqual(1, self.check().returncode)
                self.git("rm", "-qf", name)

    def test_history_finds_what_was_deleted_later(self):
        self.write("file.txt", FORBIDDEN["mac"])
        self.git("commit", "-qm", "Add")
        self.write("file.txt", "harmless")
        self.git("commit", "-qm", "Remove")
        self.assertEqual(0, self.check().returncode)
        self.assertEqual(1, self.check("--history").returncode)

    def test_history_checks_commit_metadata(self):
        self.write("file.txt", "harmless")
        self.git("commit", "-qm", "Fine")
        self.assertEqual(0, self.check("--history").returncode)

        self.git("commit", "--allow-empty", "-qm", "Ask " + PRIVATE_EMAIL)
        self.assertEqual(1, self.check("--history").returncode)

        self.git("commit", "--allow-empty", "--amend", "-qm", "Fine")
        self.assertEqual(0, self.check("--history").returncode)
        self.git("-c", "user.email=" + PRIVATE_EMAIL,
                 "commit", "--allow-empty", "-qm", "Also fine")
        self.assertEqual(1, self.check("--history").returncode)

    def test_hooks_stop_the_commit(self):
        os.mkdir(os.path.join(self.repo, "scripts"))
        for name in ("privacy_check.py", "public_examples.txt"):
            with open(os.path.join(ROOT, "scripts", name), encoding="utf-8") as file:
                self.write("scripts/" + name, file.read())
        self.git("config", "core.hooksPath", HOOKS)

        self.write("file.txt", "harmless")
        fine = self.git("commit", "-qm", "Fine", check=False)
        self.assertEqual(0, fine.returncode, fine.stdout + fine.stderr)

        self.git("config", "user.email", PRIVATE_EMAIL)
        self.write("file.txt", "changed")
        self.assertNotEqual(0, self.git("commit", "-qm", "Email", check=False).returncode)
        self.git("config", "user.email", NOREPLY)

        self.assertNotEqual(
            0, self.git("commit", "-qm", "Ask " + PRIVATE_EMAIL, check=False).returncode)

        self.write("file.txt", FORBIDDEN["german address"])
        # Only what is staged counts, not a cleaned-up working copy.
        with open(os.path.join(self.repo, "file.txt"), "w") as file:
            file.write("harmless\n")
        self.assertNotEqual(0, self.git("commit", "-qm", "Address", check=False).returncode)


if __name__ == "__main__":
    unittest.main()
