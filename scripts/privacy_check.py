#!/usr/bin/env python3
"""Finds credentials and personal data before they are published.

  privacy_check.py                    all tracked files, as staged
  privacy_check.py --staged           staged changes and the commit identity (pre-commit hook)
  privacy_check.py --message FILE     a commit message (commit-msg hook)
  privacy_check.py --history          every file version and all metadata of all commits up to HEAD

Findings name the place and the rule, never the value, because CI logs are public too.

The rules only know general patterns. Your own street, network name and so on belong in
.git/private-terms.txt (one term per line, shared by all worktrees) or in the environment
variable PRIVATE_TERMS. Accepted public values are in public_examples.txt.
"""

import argparse
import ipaddress
import os
import re
import subprocess
import sys
from pathlib import Path

PUBLIC_EXAMPLES = Path(__file__).with_name("public_examples.txt")
PRIVATE_TERMS_FILE = "private-terms.txt"  # inside .git, so it can never be committed

# --- Rules -------------------------------------------------------------------

ALLOWED_EMAIL = re.compile(
    r"(.+@users\.noreply\.github\.com|noreply@(github|anthropic)\.com|git@github\.com"
    r"|.+@example\.(com|org|net))",
    re.I,
)
FILE_NOT_EMAIL = re.compile(r".+\.(png|jpe?g|svg|gif|webp)", re.I)
# Of the hotspot of the device: now 4.3.2.1, the other one only in old commits. The last one is the
# group for multicast DNS, the same in every network (RFC 6762).
ALLOWED_IPS = {"0.0.0.0", "255.255.255.255", "4.3.2.1", "192.168.4.1", "224.0.0.251"}
DOCUMENTATION_NETWORKS = [
    ipaddress.ip_network(net)
    for net in ("127.0.0.0/8", "192.0.2.0/24", "198.51.100.0/24", "203.0.113.0/24", "255.0.0.0/8")
]
ALLOWED_MACS = {"000000000000", "ffffffffffff", "aabbccddeeff", "010203040506"}
NOT_A_SECRET = re.compile(r"read|write|none|null|true|false|str|string|bytes|bool|int", re.I)  # unquoted YAML: permissions, types
MADE_UP_SECRET = re.compile(r"test|example|dummy|beispiel|placeholder|changeme", re.I)


def private_email(match):
    return not (ALLOWED_EMAIL.fullmatch(match[0]) or FILE_NOT_EMAIL.fullmatch(match[0]))


def real_mac(match):
    return re.sub(r"[:-]", "", match[0]).lower() not in ALLOWED_MACS


def private_ip(match):
    try:
        address = ipaddress.ip_address(match[0])
    except ValueError:
        return False
    return match[0] not in ALLOWED_IPS and not any(address in n for n in DOCUMENTATION_NETWORKS)


def real_secret(match):
    return not MADE_UP_SECRET.search(match["value"])


def real_yaml_secret(match):
    return real_secret(match) and not NOT_A_SECRET.fullmatch(match["value"])


def not_public(match):
    return re.sub(r"\s+", " ", match["value"]).lower() not in public_examples()


SECRET_NAME = r"(?:ssid|passwor[dt]|passwd|passphrase|psk|api[_-]?key|secret|token)"
STREET_NAME = (
    r"(?:[A-ZÄÖÜ][\wäöüß-]*(?:stra(?:ß|ss)e|str\.|weg|gasse|allee|platz|ring|damm|ufer|markt)"
    r"|(?:Am|An der|An den|Auf der|Auf dem|Im|In der|Zum|Zur|Alte|Neue|Große|Kleine)"
    r" [A-ZÄÖÜ][\wäöüß-]+"
    r"|[A-ZÄÖÜ][\wäöüß-]+(?:er|-) ?(?:Stra(?:ß|ss)e|Str\.|Weg|Gasse|Allee|Platz|Ring|Damm|Ufer))"
)

# Name, pattern, and whether a match really counts
RULES = [
    ("email address", re.compile(r"[\w.+-]+@[\w-]+(?:\.[\w-]+)*\.[a-z]{2,}", re.I), private_email),
    (
        "MAC address",
        re.compile(r"(?<![0-9a-f:-])[0-9a-f]{2}([:-])(?:[0-9a-f]{2}\1){4}[0-9a-f]{2}(?![0-9a-f:-])", re.I),
        real_mac,
    ),
    ("IP address", re.compile(r"(?<![\w.])\d{1,3}(?:\.\d{1,3}){3}(?![\w]|\.\d)"), private_ip),
    ("private key", re.compile(r"BEGIN [A-Z ]*PRIVATE KEY"), None),
    (
        "access token",
        re.compile(
            r"\b(?:gh[pousr]_\w{30,}|github_pat_\w{30,}|sk-[\w-]{20,}|AKIA[0-9A-Z]{16}"
            r"|AIza[\w-]{35}|xox[abprs]-[\w-]{10,})"
        ),
        None,
    ),
    (
        "credential",
        re.compile(SECRET_NAME + r"\w*(?:\[\])?[\"']?\s*[:=]{1,2}\s*[\"'](?P<value>[^\"']+)[\"']", re.I),
        real_secret,
    ),
    (
        "credential",
        re.compile(
            r"^\s*(?:export )?(?:[A-Z0-9]+_)*(?:SSID|PASSWORD|PSK|API_?KEY|SECRET|TOKEN)"
            r"=(?P<value>[^\s\"'$]+)"
        ),
        real_secret,
    ),
    (
        "credential",  # YAML without quotation marks
        re.compile(
            r"^\s*(?:- )?(?:[\w-]*[_-])?" + SECRET_NAME + r"\s*:\s+"
            r"(?P<value>[^\s\"'`#$<{\[(!&*|>%…].*?)(?<![,;{()])\s*(?:\s#.*)?$",
            re.I,
        ),
        real_yaml_secret,
    ),
    (
        "credential",
        re.compile(
            r"authorization[\"']?\s*[:=,]\s*[\"']?(?:Bearer|Basic|ApiKey|Token)\s+"
            r"(?P<value>[\w.+/=~-]{6,})",
            re.I,
        ),
        real_secret,
    ),
    (
        "street address",
        re.compile(r"(?<![\w-])(?P<value>" + STREET_NAME + r"\s+\d{1,4}(?:\s?[a-z])?)(?!\w|[.:]\d|\s?[%°])"),
        not_public,
    ),
    (
        "address field",
        re.compile(
            r"\b(?:street(?:_?name)?|stra(?:ß|ss)e|postal_?code|postcode|zip(?:_?code)?|plz)"
            r"[\"']?\s*[:=]\s*[\"'](?P<value>[^\"']+)[\"']",
            re.I,
        ),
        not_public,
    ),
]

SECRET_FILE = re.compile(r"(^|/)(\.env(\..*)?|secrets\..*|.*\.local\..*)$")


def read_terms(text):
    lines = (line.strip().lower() for line in text.splitlines())
    return {line for line in lines if line and not line.startswith("#")}


_public_examples = None


def public_examples():
    global _public_examples
    if _public_examples is None:
        _public_examples = read_terms(PUBLIC_EXAMPLES.read_text(encoding="utf-8"))
    return _public_examples


def private_terms():
    terms = read_terms(os.environ.get("PRIVATE_TERMS", ""))
    file = Path(git("rev-parse", "--git-common-dir").decode().strip()) / PRIVATE_TERMS_FILE
    if file.exists():
        terms |= read_terms(file.read_text(encoding="utf-8"))
    return terms


def check_text(place, text, terms):
    """Yields one line per finding."""
    for number, line in enumerate(text.splitlines(), 1):
        for name, pattern, counts in RULES:
            if any(counts is None or counts(match) for match in pattern.finditer(line)):
                yield f"{place}:{number}: {name}"
        lower = line.lower()
        if any(term in lower for term in terms):
            yield f"{place}:{number}: private term"


def check_file(place, path, blob, data, terms):
    in_name = [finding.rsplit(": ", 1)[1] for finding in check_text("", path, terms)]
    if in_name:  # then the name must not be printed either
        place = place.replace(path, f"(hidden name, blob {blob[:10]})")
    if SECRET_FILE.search(path):
        yield f"{place}: file name reserved for secrets"
    yield from (f"{place}: file name: {rule}" for rule in in_name)
    if b"\0" not in data[:8000]:
        yield from check_text(place, data.decode("utf-8", "replace"), terms)


# --- Git ---------------------------------------------------------------------


def git(*arguments, stdin=None):
    return subprocess.run(["git", *arguments], input=stdin, check=True, stdout=subprocess.PIPE).stdout


def read_blobs(blobs):
    """Yields (label, path, object id, content) for (label, path, object id)."""
    output = git("cat-file", "--batch", stdin="".join(f"{b[2]}\n" for b in blobs).encode())
    position = 0
    for label, path, blob in blobs:
        end = output.index(b"\n", position)
        size = int(output[position:end].split()[2])
        yield label, path, blob, output[end + 1 : end + 1 + size]
        position = end + 1 + size + 1


def index_blobs(only_changed):
    wanted = None
    if only_changed:
        names = git("diff", "--cached", "--name-only", "--diff-filter=d", "-z")
        wanted = set(names.decode().split("\0"))
    for entry in git("ls-files", "--stage", "--full-name", "-z", ":/").decode().split("\0"):
        if not entry:
            continue
        info, path = entry.split("\t", 1)
        mode, blob, _ = info.split()
        if mode != "160000" and (wanted is None or path in wanted):
            yield path, path, blob


def history_blobs():
    seen = set()
    for commit in git("rev-list", "HEAD").decode().split():
        changes = git("diff-tree", "-r", "-m", "--root", "--no-commit-id", "-z", commit).decode()
        fields = changes.split("\0")
        for info, path in zip(fields[::2], fields[1::2]):
            _, mode, _, blob, status = info.split()
            if status != "D" and mode != "160000" and (path, blob) not in seen:
                seen.add((path, blob))
                yield f"{commit[:10]}:{path}", path, blob


def check_blobs(blobs, terms):
    for label, path, blob, data in read_blobs(list(blobs)):
        yield from check_file(label, path, blob, data, terms)


def check_identity(terms):
    for variable in ("GIT_AUTHOR_IDENT", "GIT_COMMITTER_IDENT"):
        yield from check_text(variable, git("var", variable).decode(), terms)


def check_metadata(terms):
    log = git("log", "-z", "--format=%h%n%an <%ae>%n%cn <%ce>%n%B", "HEAD").decode("utf-8", "replace")
    for entry in log.split("\0"):
        commit, _, text = entry.partition("\n")
        yield from check_text(f"commit {commit}", text, terms)


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--staged", action="store_true")
    mode.add_argument("--message", metavar="FILE")
    mode.add_argument("--history", action="store_true")
    options = parser.parse_args()

    terms = private_terms()
    if options.message:
        text = Path(options.message).read_text(encoding="utf-8", errors="replace")
        findings = list(check_text("commit message", text, terms))
    elif options.history:
        findings = [*check_metadata(terms), *check_blobs(history_blobs(), terms)]
    elif options.staged:
        findings = [*check_identity(terms), *check_blobs(index_blobs(True), terms)]
    else:
        findings = list(check_blobs(index_blobs(False), terms))

    for finding in findings:
        print(finding)
    if findings:
        print(f"\nPrivacy check: {len(findings)} finding(s). See docs/entwicklung.md.")
        return 1
    print("Privacy check: nothing found.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
