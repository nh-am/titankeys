package com.titankeys.unikey

/**
 * The JNI layer over UniKey's ukengine, native/unikey/unikey_jni.cc, in libunikey_tk.so. One engine for the whole
 * keyboard, on the keyboard's main thread, like [com.titankeys.rime.RimeNative]. Each call returns the whole word
 * being composed (the JNI layer applies ukengine's backspace diffs and pass-through keys), or "" when nothing is
 * being composed. [com.titankeys.keyboard.UnikeyTelexComposer] uses it; where the library cannot load, that
 * composer types with [com.titankeys.keyboard.TelexComposer] instead, so Vietnamese never stops working.
 */
object UnikeyNative {
    @Volatile private var loaded = false
    @Volatile private var ready = false

    /** Loads the library once. False if it can't load (no arm64 library on this device, say). */
    fun load(): Boolean {
        if (loaded) return true
        loaded = runCatching { System.loadLibrary("unikey_tk") }.isSuccess
        return loaded
    }

    /** Loads the library and starts the engine (Telex, UTF-8, traditional tone style, auto-restore on). */
    fun setup(): Boolean {
        if (ready) return true
        if (!load()) return false
        nativeInit()
        ready = true
        return true
    }

    /** One typed letter, as it arrived (case included). Returns the composing word after it. */
    fun key(char: Char, shift: Boolean): String = nativeKey(char.code, shift) ?: ""

    /** Backspace. Returns the composing word after it. */
    fun backspace(): String = nativeBackspace() ?: ""

    /** Non-destructive preview of what Space writes (after auto-restore for non-Vietnamese words). */
    fun previewCommit(): String = nativePreviewCommit() ?: ""

    /** Word end (Space/Enter/mark): runs ukengine's auto-restore check, returns the committed word, and resets. */
    fun commit(): String = nativeCommit() ?: ""

    /** Drops the word being composed (field changed, word committed, choice picked). */
    fun reset() {
        if (ready) nativeReset()
    }

    /** An engine option: "modern", "auto_restore", "spell_check" or "free_marking". */
    fun setOption(name: String, on: Boolean) {
        if (setup()) nativeSetOption(name, on)
    }

    @JvmStatic private external fun nativeInit()
    @JvmStatic private external fun nativeSetOption(name: String, on: Boolean)
    @JvmStatic private external fun nativeKey(ch: Int, shift: Boolean): String?
    @JvmStatic private external fun nativeBackspace(): String?
    @JvmStatic private external fun nativePreviewCommit(): String?
    @JvmStatic private external fun nativeCommit(): String?
    @JvmStatic private external fun nativeReset()
}
