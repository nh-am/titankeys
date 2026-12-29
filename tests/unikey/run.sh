#!/usr/bin/env bash
# UniKey's ukengine on a PC, no phone needed: builds native/unikey/unikey_tool.cc
# with the host compiler and types Telex keys through it. The expectations are
# UniKey on Windows in Telex: traditional tone style by default, auto-restore of
# non-Vietnamese words at word end ('|' in a sequence), Backspace '<' deletes
# the last displayed character (matching Windows UniKey).
# The Android library is the same code through JNI (native/unikey/build.sh).
set -euo pipefail
cd "$(dirname "$0")/../.."
cxx="${CXX:-c++}"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
tool="$work/unikey_tool"
# ukengine requires -funsigned-char (data.cpp stores 0x80..0xFF bytes in char arrays).
extra=()
if "$cxx" --version 2>/dev/null | grep -qi clang; then
  extra+=(-Wno-invalid-source-encoding)
fi
"$cxx" -std=c++17 -O1 -funsigned-char "${extra[@]}" -Wno-deprecated-declarations \
  -I native/unikey native/unikey/ukengine/*.cpp native/unikey/unikey_tool.cc -o "$tool"

fail=0
check() { # description, keys, expected, extra tool flags...
  local desc="$1" keys="$2" expected="$3"; shift 3
  local got
  got=$("$tool" "$@" "$keys")
  if [ "$got" = "$expected" ]; then
    echo "ok: $desc"
  else
    echo "FAIL: $desc: keys '$keys' -> '$got', want '$expected'" >&2
    fail=1
  fi
}

# Marks and tones, traditional style (UniKey's modernStyle=0).
check "hat and tone at the end"        tieengs   tiếng
check "dd before a vowel"              ddi       đi
check "nguowif is người"               nguowif   người
check "dduowngf is đường"              dduowngf  đường
check "open syllable, traditional"     hoaf      hòa
check "open syllable, modern style"    hoaf      hoà --modern
check "capitals keep their case"       Vieetj    Việt
check "a new tone replaces the old"    asf       à
check "the same tone key undoes it"    ass       as
check "the same hat key undoes it"     aaa       aa
check "w alone is ư"                   w         ư
check "backspace removes last char"    'tieengs<'  tiến
check "backspace keeps tone on o"      'hoaf<'     hò

# Word end: auto-restore puts back the raw keystrokes of a non-Vietnamese word,
# as UniKey on Windows does with the option on. '|' is Space (processWordEnd).
check "english word restored"          'status|'   status
check "user restored"                  'user|'     user
check "office restored"                'office|'   office
check "coffee restored"                'coffee|'   coffee
check "pass restored"                  'pass|'     pass
check "boss restored"                  'boss|'     boss
check "add restored"                   'add|'      add
check "vietnamese word not restored"   'tieengs|'  tiếng
check "mid-sequence commit resets"     'status|ddi' đi

# Same sequences with a non-destructive Space preview after every key (exact JNI call pattern).
check "office with per-key preview"    'office|'   office --preview
check "pass with per-key preview"      'pass|'     pass   --preview
check "coffee with per-key preview"    'coffee|'   coffee --preview
check "boss with per-key preview"      'boss|'     boss   --preview
check "chua with per-key preview"      'chuwa|'    chưa   --preview
# The 2nd key of a double undid its mark (office, pass, coffee, boss); restore must not keep its undone letter.
check "offfice keys stay office"        'offfice|'  offfice
check "passs keys stay passs"            'passs|'     passs
check "office restored twice"           'office|office|' "office
office"

if [ "$fail" -ne 0 ]; then
  echo "tests/unikey: FAILED" >&2
  exit 1
fi
echo "tests/unikey: all checks passed"
