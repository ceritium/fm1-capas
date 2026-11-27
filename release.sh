#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Cut a release: CHANGELOG.md's Unreleased section becomes VERSION, committed and tagged vVERSION on main, and both
# pushed. The tag makes GitHub build, attest and publish the release, and deploy the site (.github/workflows/release.yml).
#   ./release.sh VERSION [--no-push]          e.g. ./release.sh 0.2.1
set -eu
cd "$(dirname "$0")"
die() { echo "release.sh: $*" >&2; exit 1; }
V="${1:-}"
PUSH=1
[ "${2:-}" = --no-push ] && PUSH=0
printf %s "$V" | grep -Eq '^[0-9]{1,2}\.[0-9]{1,2}\.[0-9]{1,2}$' ||
    die "usage: ./release.sh X.Y.Z [--no-push] (each number at most 99)"
T="v$V"
[ "$(git branch --show-current)" = main ] || die "not on main"
[ -z "$(git status --porcelain)" ] || die "the working tree has changes"
git fetch -q origin main --tags
[ "$(git rev-parse HEAD)" = "$(git rev-parse origin/main)" ] || die "main is not origin/main: pull or push first"
git rev-parse -q --verify "refs/tags/$T" >/dev/null && die "$T exists"
awk '/^## \[Unreleased\]/ { on = 1; next } on && /^## \[/ { exit } on' CHANGELOG.md | grep -q '[^[:space:]]' ||
    die "CHANGELOG.md: nothing under Unreleased"
echo "tests..."
sh tests/run_tests.sh > build/release-tests.log 2>&1 || { tail -20 build/release-tests.log; die "the tests fail"; }
PREV="$(git describe --tags --abbrev=0 --match 'v[0-9]*' 2>/dev/null || true)"
REPO=https://github.com/ceritium/fm1-capas
python3 - "$V" "$(date +%Y-%m-%d)" "$PREV" "$REPO" <<'PY'
import re, sys
v, day, prev, repo = sys.argv[1:]
p = "CHANGELOG.md"
s = open(p).read()
s = s.replace("## [Unreleased]\n", f"## [Unreleased]\n\n## [{v}] - {day}\n", 1)
s = re.sub(r"\n\[Unreleased\]: .*\n(\[.*\n)*", "\n", s).rstrip("\n") + "\n"
links = [f"[Unreleased]: {repo}/compare/v{v}...HEAD"]
links.append(f"[{v}]: {repo}/compare/{prev}...v{v}" if prev else f"[{v}]: {repo}/releases/tag/v{v}")
old = re.findall(r"^\[\d+\.\d+\.\d+\]: .*$", open(p).read(), re.M)
open(p, "w").write(s + "\n" + "\n".join(links + old) + "\n")
PY
git commit -q -m "Release $V" CHANGELOG.md
git tag -a "$T" -m "Capas $V"
if [ "$PUSH" = 0 ]; then
    echo "committed and tagged $T; push with: git push origin main && git push origin $T"
    exit 0
fi
git push -q origin main
git push -q origin "$T"
echo "pushed $T: $REPO/actions (the release appears when the build passes)"
