#!/usr/bin/env python3
"""An English voice sample for the bug-report dictation test, synthesised offline with the system's
libespeak-ng (no audio device): make_sample.py OUT.wav ["text"] (mono 16-bit, 22050 Hz)."""
import ctypes
import struct
import sys
import wave

TEXT = 'Ramza gets stuck on the bridge after the second turn, and the menu does not close.'


def synth(text):
    lib = ctypes.CDLL('libespeak-ng.so.1')
    samples = []
    CB = ctypes.CFUNCTYPE(ctypes.c_int, ctypes.POINTER(ctypes.c_short), ctypes.c_int, ctypes.c_void_p)

    def on_audio(wav, n, events):
        if wav and n > 0:
            samples.extend(wav[:n])
        return 0
    cb = CB(on_audio)
    rate = lib.espeak_Initialize(2, 0, None, 0)          # AUDIO_OUTPUT_SYNCHRONOUS: callback only
    if rate <= 0:
        sys.exit('espeak-ng: no data')
    lib.espeak_SetSynthCallback(cb)
    lib.espeak_SetVoiceByName(b'en-us')
    lib.espeak_SetParameter(1, 150, 0)                   # espeakRATE, words per minute
    buf = text.encode()
    lib.espeak_Synth(buf, len(buf) + 1, 0, 0, 0, 0, None, None)   # espeakCHARS_AUTO
    lib.espeak_Synchronize()
    return rate, samples


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else 'sample-en.wav'
    rate, s = synth(sys.argv[2] if len(sys.argv) > 2 else TEXT)
    with wave.open(out, 'wb') as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(rate)
        w.writeframes(struct.pack(f'<{len(s)}h', *s))
    print(f'{out}: {len(s) / rate:.1f} s at {rate} Hz')


if __name__ == '__main__':
    main()
