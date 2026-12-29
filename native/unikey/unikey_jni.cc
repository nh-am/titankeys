// TitanKeys' JNI layer over UniKey's ukengine (ukengine/, LGPL-2.0/GPL-2.0,
// Pham Kim Long), built as libunikey_tk.so. See CMakeLists.txt and SOURCES.md.
//
// ukengine speaks in desktop diffs: after each key it reports how many
// characters to delete (UnikeyBackspaces, in Unicode code points for
// CONV_CHARSET_XUTF8) and the replacement bytes to append. TitanKeys' engines
// instead return the whole word being composed, so this layer keeps that word
// as UTF-8 (g_composing) and applies each diff to it. The engine is a global
// singleton driven from the keyboard's main thread only, so no locking.
//
// Options match UniKey on Windows with the defaults in ukengine/unikey.cpp,
// except auto-restore, which is on: a finished word that is not Vietnamese
// gets its raw keystrokes back ("status" stays "status"). Tone style is the
// traditional one ("hòa"), as UniKey's modernStyle=0.
#include <jni.h>
#include <cctype>
#include <cstring>
#include <string>
#include "ukengine/unikey.h"
#include "ukengine/vnconv.h"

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
// to the composing word. For UkKeyOutput (auto-restore) the bytes are raw
// ASCII key codes; popping code points and appending them is still correct.
void applyLastDiff() {
  if (UnikeyBackspaces > 0) popCodePoints(g_composing, UnikeyBackspaces);
  if (UnikeyBufChars > 0) g_composing.append(reinterpret_cast<const char *>(UnikeyBuf), UnikeyBufChars);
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
  UnikeySetCapsState(shift ? 1 : 0, 0);
  UnikeyFilter(static_cast<unsigned int>(ch));
  applyLastDiff();
  return env->NewStringUTF(g_composing.c_str());
}

JNIEXPORT jstring JNICALL
Java_com_titankeys_unikey_UnikeyNative_nativeBackspace(JNIEnv *env, jclass) {
  setupOnce();
  UnikeyBackspacePress();
  applyLastDiff();
  return env->NewStringUTF(g_composing.c_str());
}

// Word end, as Windows UniKey does it on Space: if the word is not Vietnamese
// and auto-restore is on, the composing word becomes the raw keystrokes.
JNIEXPORT jstring JNICALL
Java_com_titankeys_unikey_UnikeyNative_nativeRestore(JNIEnv *env, jclass) {
  setupOnce();
  UnikeyRestoreKeyStrokes();
  applyLastDiff();
  return env->NewStringUTF(g_composing.c_str());
}

JNIEXPORT void JNICALL
Java_com_titankeys_unikey_UnikeyNative_nativeReset(JNIEnv *, jclass) {
  setupOnce();
  UnikeyResetBuf();
  g_composing.clear();
}

} // extern "C"
