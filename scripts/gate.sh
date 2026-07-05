#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
fail() { echo "GATE FAIL: $*" >&2; exit 1; }
[ -d .venv ] && . .venv/bin/activate || { python3 -m venv .venv; . .venv/bin/activate; pip install -q -r requirements.txt; }
echo "== 1/8 C++ build (zero warnings) =="; make clean >/dev/null; make >/dev/null 2>build.err || { cat build.err; fail build; }; [ -s build.err ] && { cat build.err; fail "warnings present"; }; rm -f build.err; echo "   ok"
echo "== 2/8 C++ unit tests =="; make test >/dev/null || fail "c++ tests"; echo "   ok"
echo "== 3/8 ruff =="; ruff check tools tests || fail ruff; echo "   ok"
echo "== 4/8 mypy --strict =="; MYPYPATH=src mypy --strict tools/analyze.py tools/verify.py || fail mypy; echo "   ok"
echo "== 5/8 pytest =="; python -m pytest -q || fail pytest
echo "== 6/8 pure-ASCII =="; bad=$(LC_ALL=C grep -rlP '[^\x00-\x7F]' src tests tools scripts README.md claims.toml REVIEW.md bench_results 2>/dev/null || true); [ -z "$bad" ] || { echo "$bad"; fail ascii; }; echo "   ok"
echo "== 7/8 no environment leak =="; leak=$(grep -rniE 'on this (box|machine)|the user.s (server|machine|box)|pre-existing server|do not touch|already running on' src tests tools README.md claims.toml REVIEW.md reproduce.sh 2>/dev/null || true); [ -z "$leak" ] || { echo "$leak"; fail "private-env leak"; }; echo "   ok"
echo "== 8/8 independent verify (headline recompute) =="; python tools/verify.py || fail verify; echo "   ok"
echo "ALL GATES PASS"
