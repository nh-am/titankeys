package com.titankeys.keyboard

import com.titankeys.unikey.UnikeyNative

/**
 * Vietnamese Telex through UniKey's ukengine (native/unikey/), so the Titan types Vietnamese the way UniKey on
 * Windows does: syllable spell-checking, retrospective marks (free marking: the tone key may come before the vowel
 * it lands on is finished), and auto-restore of the raw keystrokes when a finished word is not Vietnamese
 * ("status" stays "status"). Tone style is traditional by default ("hòa"); `vi_modern_tone` turns on UniKey's
 * modern style ("hoà") in the engine itself.
 *
 * The word list work is still [TelexComposer]'s: the choices on the bar, the bigger menu, EngineSlips and the
 * is-the-first-choice-what-Space-writes rule. Where libunikey_tk.so cannot load (no native library in this build),
 * every key goes to that plain-Kotlin engine instead, so Vietnamese keeps working exactly as before.
 *
 * The keys typed are kept (inherited `typed`) alongside the engine's composing word: Backspace takes the last key
 * off both, and [writtenWord] asks the engine what Space would write (after auto-restore) by restoring, then
 * replaying the keys, which leaves the engine composing the same word.
 */
open class UnikeyTelexComposer : TelexComposer() {
    /** Whether libunikey_tk.so loaded and the engine started; false means [TelexComposer] types. */
    private var nativeReady = false

    /** The word the engine is composing, as it shows. */
    private var nativeComposing = ""

    /** What Space would write for [writtenCacheKeys], worked out once per word being typed. */
    private var writtenCacheKeys: String? = null
    private var writtenCache = ""

    override fun start(method: InputMethod, dataDir: java.io.File): Boolean {
        nativeReady = UnikeyNative.setup()
        if (nativeReady) {
            UnikeyNative.reset()
            nativeComposing = ""
        }
        return true
    }

    override fun code(): String = if (nativeReady) nativeComposing else super.code()

    override fun key(char: Char): EngineState {
        if (!nativeReady) return super.key(char)
        if (char !in 'a'..'z' && char !in 'A'..'Z') return commitAndPass()
        typed.append(char)
        nativeComposing = UnikeyNative.key(char, char.isUpperCase())
        writtenCacheKeys = null
        return state()
    }

    override fun backspace(): EngineState {
        if (!nativeReady) return super.backspace()
        if (typed.isEmpty()) return EngineState.UNHANDLED
        typed.setLength(typed.length - 1)
        nativeComposing = UnikeyNative.backspace()
        writtenCacheKeys = null
        return state()
    }

    override fun pick(index: Int): EngineState {
        val state = super.pick(index)
        clearNativeAfterPick(state)
        return state
    }

    override fun pickAt(index: Int): EngineState {
        val state = super.pickAt(index)
        clearNativeAfterPick(state)
        return state
    }

    override fun reset(): EngineState {
        if (nativeReady) {
            UnikeyNative.reset()
            nativeComposing = ""
        }
        writtenCacheKeys = null
        return super.reset()
    }

    override fun option(name: String, on: Boolean) {
        super.option(name, on)
        if (nativeReady && name == "vi_modern_tone") UnikeyNative.setOption("modern", on)
    }

    override fun stop() {
        if (nativeReady) {
            UnikeyNative.reset()
            nativeComposing = ""
        }
        writtenCacheKeys = null
        super.stop()
    }

    /**
     * The word [keys] spell, as Space writes it. For the keys being typed that is the engine's word after
     * auto-restore ([writtenWord]); for any other keys (a slipped-key candidate) it is [TelexComposer.spell]'s.
     */
    override fun spoken(keys: String): String {
        if (!nativeReady) return super.spoken(keys)
        if (keys == typed.toString()) return writtenWord()
        return TelexComposer.spell(keys, modernToneStyle)
    }

    /** Space, Enter, a mark or a digit: writes the word (restored if it is not Vietnamese) and goes on as usual. */
    override fun commitAndPass(): EngineState {
        if (!nativeReady) return super.commitAndPass()
        if (typed.isEmpty()) return EngineState.UNHANDLED
        val text = writtenWord()
        typed.setLength(0)
        choices = emptyList()
        UnikeyNative.reset()
        nativeComposing = ""
        writtenCacheKeys = null
        return EngineState(commit = text, handled = false)
    }

    /** A picked choice ends the word in the engine too, or the next key would join the picked one. */
    private fun clearNativeAfterPick(state: EngineState) {
        if (nativeReady && state.handled) {
            UnikeyNative.reset()
            nativeComposing = ""
            writtenCacheKeys = null
        }
    }

    /**
     * The word Space writes for the keys being typed, with auto-restore applied. Restoring changes the engine, so
     * the keys are replayed afterwards and it composes the same word again. Cached until the keys change.
     */
    private fun writtenWord(): String {
        val keys = typed.toString()
        if (keys.isEmpty()) return ""
        if (writtenCacheKeys == keys) return writtenCache
        val restored = UnikeyNative.restore()
        UnikeyNative.reset()
        var composing = ""
        for (key in keys) composing = UnikeyNative.key(key, key.isUpperCase())
        nativeComposing = composing
        writtenCacheKeys = keys
        writtenCache = restored
        return restored
    }
}
