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
 */
open class UnikeyTelexComposer : TelexComposer() {
    /** Whether libunikey_tk.so loaded and the engine started; false means [TelexComposer] types. */
    private var nativeReady = false

    /** The word the engine is composing, as it shows. */
    private var nativeComposing = ""

    /** What Space would write for [writtenCacheKey], worked out once per composing state. */
    private var writtenCacheKey: String? = null
    private var writtenCache = ""

    override fun start(method: InputMethod, dataDir: java.io.File): Boolean {
        nativeReady = UnikeyNative.setup()
        if (nativeReady) {
            UnikeyNative.reset()
            nativeComposing = ""
            writtenCacheKey = null
        }
        return true
    }

    override fun code(): String = if (nativeReady) nativeComposing else super.code()

    override fun key(char: Char): EngineState {
        if (!nativeReady) return super.key(char)
        if (char !in 'a'..'z' && char !in 'A'..'Z') return commitAndPass()
        typed.append(char)
        nativeComposing = UnikeyNative.key(char, char.isUpperCase())
        writtenCacheKey = null
        return state()
    }

    override fun backspace(): EngineState {
        if (!nativeReady) return super.backspace()
        if (nativeComposing.isEmpty()) return EngineState.UNHANDLED
        if (typed.isNotEmpty()) typed.setLength(typed.length - 1)
        nativeComposing = UnikeyNative.backspace()
        if (nativeComposing.isEmpty()) typed.setLength(0)
        writtenCacheKey = null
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
            writtenCacheKey = null
        }
        return super.reset()
    }

    override fun option(name: String, on: Boolean) {
        super.option(name, on)
        if (nativeReady && name == "vi_modern_tone") {
            UnikeyNative.setOption("modern", on)
            writtenCacheKey = null
        }
    }

    override fun stop() {
        if (nativeReady) {
            UnikeyNative.reset()
            nativeComposing = ""
            writtenCacheKey = null
        }
        super.stop()
    }

    /**
     * The word [keys] spell, as Space writes it. For the keys being typed that is the engine's non-destructive
     * word-end preview (after auto-restore); for any other keys (a slipped-key candidate) it is [TelexComposer.spell]'s.
     */
    override fun spoken(keys: String): String {
        if (!nativeReady) return super.spoken(keys)
        if (keys == typed.toString()) return writtenWord()
        return TelexComposer.spell(keys, modernToneStyle)
    }

    /** Space, Enter, a mark or a digit: writes the word (restored if it is not Vietnamese) and goes on as usual. */
    override fun commitAndPass(): EngineState {
        if (!nativeReady) return super.commitAndPass()
        if (nativeComposing.isEmpty()) return EngineState.UNHANDLED
        val text = UnikeyNative.commit()
        typed.setLength(0)
        choices = emptyList()
        nativeComposing = ""
        writtenCacheKey = null
        return EngineState(commit = text, handled = false)
    }

    /** A picked choice ends the word in the engine too, or the next key would join the picked one. */
    private fun clearNativeAfterPick(state: EngineState) {
        if (nativeReady && state.handled) {
            UnikeyNative.reset()
            nativeComposing = ""
            writtenCacheKey = null
        }
    }

    private fun writtenWord(): String {
        if (nativeComposing.isEmpty()) return ""
        if (writtenCacheKey == nativeComposing) return writtenCache
        val preview = UnikeyNative.previewCommit()
        writtenCacheKey = nativeComposing
        writtenCache = preview
        return preview
    }
}
