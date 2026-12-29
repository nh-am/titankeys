// TitanKeys' JNI layer over UniKey's ukengine (ukengine/, LGPL-2.0/GPL-2.0,
// Pham Kim Long), built as libunikey_tk.so. See CMakeLists.txt and SOURCES.md.
//
// ukengine speaks in desktop diffs: after each key it reports how many
// characters to delete (UnikeyBackspaces, in Unicode code points for
// CONV_CHARSET_XUTF8) and the replacement bytes to append, and returns 0/0 when
// the key passes through unchanged. TitanKeys' engines instead return the whole
// word being composed, so this layer keeps that word as UTF-8 (g_composing) and
// applies each diff (or appends the pass-through key). The engine is a global
// singleton driven from the keyboard's main thread only, so no locking.
//
// Options match UniKey on Windows with the defaults in ukengine/unikey.cpp,
// except auto-restore, which is on: a finished word that is not Vietnamese
// gets its raw keystrokes back at word end ("status" stays "status"). Tone
// style is the traditional one ("hòa"), as UniKey's modernStyle=0.
#include <jni.h>
#include <cctype>
#include <cstring>
#include <string>
#include "ukengine/ukengine.h"
#include "ukengine/unikey.h"
#include "ukengine/vnconv.h"

// Defined non-static in ukengine/unikey.cpp; copied only for non-destructive
// Space preview (UkEngine owns no heap pointers).
extern UkEngine MyKbEngine;

namespace {

std::string g_composing;
bool g_setup = false;

// Removes the last `backs` Unicode code points from a UTF-8 string. A code
// point is one lead byte plus its continuation bytes (10xxxxxx).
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

void feedKey(unsigned int ch, bool shift) {
  UnikeySetCapsState(shift ? 1 : 0, 0);
  UnikeyFilter(ch);
  if (UnikeyBackspaces == 0 && UnikeyBufChars == 0) {
    // Pass-through key: ukengine did not rewrite anything, so append ch as typed.
    g_composing.push_back(static_cast<char>(ch));
  } else {
    applyLastDiff();
  }
}

// Runs ukengine's real word-end handler (processWordEnd via ' '), which
// auto-restores raw keystrokes ONLY when spellCheckEnabled && autoNonVnRestore
// && lastWordIsNonVn(), leaving valid Vietnamese words intact.
void finishWordInPlace() {
  UnikeySetCapsState(0, 0);
  UnikeyFilter(' ');
  if (UnikeyBackspaces > 0 || UnikeyBufChars > 0) {
    applyLastDiff();
    if (!g_composing.empty() && g_composing.back() == ' ') g_composing.pop_back();
  }
}

void setupOnce() {
  if (g_setup) return;
  UnikeySetup();
  UnikeySetInputMethod(UkTelex);
  UnikeySetOutputCharset(CONV_CHARSET_XUTF8);
  UnikeyOptions opt;
  CreateDefaultUnikeyOptions(&opt);
  opt.freeMarking = 1;
  opt.modernStyle = 0;
  opt.macroEnabled = 0;
  opt.spellCheckEnabled = 1;
  opt.autoNonVnRestore = 1;
  UnikeySetOptions(&opt);
  g_composing.clear();
  g_setup = true;
}

} // namespace

extern "C" {

JNIEXPORT void JNICALL
Java_com_titankeys_unikey_UnikeyNative_nativeInit(JNIEnv *, jclass) {
  setupOnce();
}

JNIEXPORT void JNICALL
Java_com_titankeys_unikey_UnikeyNative_nativeSetOption(JNIEnv *env, jclass, jstring name, jboolean on) {
  setupOnce();
  const char *n = env->GetStringUTFChars(name, nullptr);
  if (n == nullptr) return;
  UnikeyOptions opt;
  UnikeyGetOptions(&opt);
  if (std::strcmp(n, "modern") == 0) opt.modernStyle = on ? 1 : 0;
  else if (std::strcmp(n, "auto_restore") == 0) opt.autoNonVnRestore = on ? 1 : 0;
  else if (std::strcmp(n, "spell_check") == 0) opt.spellCheckEnabled = on ? 1 : 0;
  else if (std::strcmp(n, "free_marking") == 0) opt.freeMarking = on ? 1 : 0;
  env->ReleaseStringUTFChars(name, n);
  UnikeySetOptions(&opt);
}

JNIEXPORT jstring JNICALL
Java_com_titankeys_unikey_UnikeyNative_nativeKey(JNIEnv *env, jclass, jint ch, jboolean shift) {
  setupOnce();
  feedKey(static_cast<unsigned int>(ch), shift == JNI_TRUE);
  return env->NewStringUTF(g_composing.c_str());
}

JNIEXPORT jstring JNICALL
Java_com_titankeys_unikey_UnikeyNative_nativeBackspace(JNIEnv *env, jclass) {
  setupOnce();
  UnikeyBackspacePress();
  applyLastDiff();
  return env->NewStringUTF(g_composing.c_str());
}

// Non-destructive preview of what Space will write (after auto-restore),
// without disturbing the live composing state.
JNIEXPORT jstring JNICALL
Java_com_titankeys_unikey_UnikeyNative_nativePreviewCommit(JNIEnv *env, jclass) {
  setupOnce();
  if (g_composing.empty()) return env->NewStringUTF("");
  UkEngine savedEngine = MyKbEngine;
  std::string savedComposing = g_composing;
  finishWordInPlace();
  std::string result = g_composing;
  MyKbEngine = savedEngine;
  g_composing = std::move(savedComposing);
  return env->NewStringUTF(result.c_str());
}

// Word end, as Windows UniKey does it on Space: auto-restores non-Vietnamese
// words, keeps valid Vietnamese words, then resets the engine for the next word.
JNIEXPORT jstring JNICALL
Java_com_titankeys_unikey_UnikeyNative_nativeCommit(JNIEnv *env, jclass) {
  setupOnce();
  if (g_composing.empty()) return env->NewStringUTF("");
  finishWordInPlace();
  std::string result = g_composing;
  UnikeyResetBuf();
  g_composing.clear();
  return env->NewStringUTF(result.c_str());
}

JNIEXPORT void JNICALL
Java_com_titankeys_unikey_UnikeyNative_nativeReset(JNIEnv *, jclass) {
  setupOnce();
  UnikeyResetBuf();
  g_composing.clear();
}

} // extern "C"
