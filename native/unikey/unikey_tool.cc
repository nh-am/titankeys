// The PC twin of unikey_jni.cc: same composing-word state machine, no JNI.
// tests/unikey/run.sh builds it with the host compiler and types Telex keys
// through it, so the native engine is checked without a phone.
//
// Usage: unikey_tool [--modern] [--no-restore] [--no-spellcheck] [--preview] <keys>
//   <keys>  Telex keystrokes. '<' is Backspace, '|' is Space (word end:
//           processWordEnd auto-restores non-Vietnamese words, then commits
//           and starts a new word). --preview snapshots MyKbEngine and runs a
//           word-end preview after every key, matching UnikeyTelex + JNI.
//           Prints the composing word after the last key, or the committed
//           word if the sequence ends with '|'.
#include <cctype>
#include <cstdio>
#include <cstring>
#include <string>
#include "ukengine/ukengine.h"
#include "ukengine/unikey.h"
#include "ukengine/vnconv.h"

extern UkEngine MyKbEngine;

namespace {

std::string g_composing;

void popCodePoints(std::string &s, int backs) {
  while (backs > 0 && !s.empty()) {
    std::size_t i = s.size() - 1;
    while (i > 0 && (static_cast<unsigned char>(s[i]) & 0xC0) == 0x80) i--;
    s.erase(i);
    backs--;
  }
}

// Applies the diff ukengine left in UnikeyBackspaces/UnikeyBuf/UnikeyBufChars
// to the composing word. For UkKeyOutput (auto-restore of a non-Vietnamese
// word) ukengine's own backs count undercounts by one on a word whose last key
// undid a mark (office: the 2nd f), so the whole composing word is replaced by
// the raw keystrokes instead of patching it, as Windows UniKey's host does.
void applyLastDiff() {
  if (UnikeyOutput == UkKeyOutput) {
    g_composing.assign(reinterpret_cast<const char *>(UnikeyBuf), UnikeyBufChars > 0 ? static_cast<std::size_t>(UnikeyBufChars) : 0);
    return;
  }
  if (UnikeyBackspaces > 0) popCodePoints(g_composing, UnikeyBackspaces);
  if (UnikeyBufChars > 0) g_composing.append(reinterpret_cast<const char *>(UnikeyBuf), UnikeyBufChars);
}

void key(unsigned char ch) {
  UnikeySetCapsState(std::isupper(ch) ? 1 : 0, 0);
  UnikeyFilter(ch);
  if (UnikeyBackspaces == 0 && UnikeyBufChars == 0) {
    g_composing.push_back(static_cast<char>(ch));
  } else {
    applyLastDiff();
  }
}

void backspace() {
  UnikeyBackspacePress();
  applyLastDiff();
}

std::string commit() {
  UnikeySetCapsState(0, 0);
  UnikeyFilter(' ');
  if (UnikeyBackspaces > 0 || UnikeyBufChars > 0) {
    applyLastDiff();
    if (!g_composing.empty() && g_composing.back() == ' ') g_composing.pop_back();
  }
  std::string word = g_composing;
  UnikeyResetBuf();
  g_composing.clear();
  return word;
}

void previewSnapshot() {
  if (g_composing.empty()) return;
  UkEngine savedEngine = MyKbEngine;
  std::string savedComposing = g_composing;
  UnikeySetCapsState(0, 0);
  UnikeyFilter(' ');
  if (UnikeyBackspaces > 0 || UnikeyBufChars > 0) {
    applyLastDiff();
    if (!g_composing.empty() && g_composing.back() == ' ') g_composing.pop_back();
  }
  MyKbEngine = savedEngine;
  g_composing = std::move(savedComposing);
}

} // namespace

int main(int argc, char **argv) {
  bool modern = false, restore = true, spellCheck = true, preview = false;
  const char *keys = nullptr;
  for (int i = 1; i < argc; i++) {
    if (std::strcmp(argv[i], "--modern") == 0) modern = true;
    else if (std::strcmp(argv[i], "--no-restore") == 0) restore = false;
    else if (std::strcmp(argv[i], "--no-spellcheck") == 0) spellCheck = false;
    else if (std::strcmp(argv[i], "--preview") == 0) preview = true;
    else if (keys == nullptr) keys = argv[i];
    else { std::fprintf(stderr, "unikey_tool: unexpected argument %s\n", argv[i]); return 2; }
  }
  if (keys == nullptr) {
    std::fprintf(stderr, "usage: unikey_tool [--modern] [--no-restore] [--no-spellcheck] [--preview] <keys>\n");
    return 2;
  }

  UnikeySetup();
  UnikeySetInputMethod(UkTelex);
  UnikeySetOutputCharset(CONV_CHARSET_XUTF8);
  UnikeyOptions opt;
  CreateDefaultUnikeyOptions(&opt);
  opt.freeMarking = 1;
  opt.modernStyle = modern ? 1 : 0;
  opt.macroEnabled = 0;
  opt.spellCheckEnabled = spellCheck ? 1 : 0;
  opt.autoNonVnRestore = restore ? 1 : 0;
  UnikeySetOptions(&opt);

  std::string committed;
  bool lastWasCommit = false;
  for (const char *p = keys; *p; p++) {
    unsigned char ch = static_cast<unsigned char>(*p);
    if (ch == '<') { backspace(); lastWasCommit = false; if (preview) previewSnapshot(); }
    else if (ch == '|') { committed = commit(); lastWasCommit = true; }
    else { key(ch); lastWasCommit = false; if (preview) previewSnapshot(); }
  }
  std::printf("%s\n", lastWasCommit ? committed.c_str() : g_composing.c_str());
  return 0;
}
