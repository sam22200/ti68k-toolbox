#!/usr/bin/env python3
"""LZ4W packer: LZ4 with every length and offset counted in WORDS.

The format is Stephane Dallongeville's, documented in SGDK's `bin/lz4w.txt`
(MIT). The point of it is the decoder, not the ratio: a token carries the
literal count, the match length and the match offset in one big-endian word, all
three measured in words, so a 68000 never touches a byte and never shifts an odd
offset. Decoder: `lib/unpack68k.s` (lz4w_asm).

    token = LLLL MMMM OOOOOOOO
      LLLL      literal words that follow the token (0..15)
      MMMM      match length - 1, in words: 1 means two words (0 -> see below)
      OOOOOOOO  match offset - 1, in words: 0 means one word back

    MMMM == 0 and OOOOOOOO != 0   long match: OOOOOOOO is length - 2, and the
                                  word AFTER the literals is offset - 1, with
                                  its top bit clear (match read from the output)
    MMMM == 0 and OOOOOOOO == 0   no match: the block is literals only
    token == 0                    end of stream

WHAT THIS PACKER DOES NOT DO. `lz4w.txt` also lets the top bit of a long match's
offset word say the match is read from the COMPRESSED stream instead of the
output, and defines an ending word whose top bit carries a trailing odd byte.
Neither is emitted here: matches always come from the output, and the input must
have an even length. So a stream from this packer is a subset of LZ4W and is
read by `unpack68k.s`'s `lz4w_asm`; it has NOT been checked against SGDK's own packer or
decoder.
"""
import sys

MAX_LIT = 15            # LLLL
SHORT_LEN = (2, 16)     # MMMM = len - 1, 1..15
SHORT_OFF = 256         # OOOOOOOO = off - 1, 0..255
LONG_LEN = (3, 257)     # OOOOOOOO = len - 2, 1..255
LONG_OFF = 0x4000       # keeps offset*2 inside a signed word for `suba.w`
CHAIN = 64              # candidates examined per position


def _words(data):
    return [int.from_bytes(data[i:i + 2], 'big') for i in range(0, len(data), 2)]


def _best_match(w, pos, heads, prev):
    """Longest match for w[pos:], as (length, offset) in words, or (0, 0)."""
    n = len(w)
    if pos + 2 > n:
        return 0, 0
    key = (w[pos], w[pos + 1])
    best_len = best_off = 0
    cand = heads.get(key, -1)
    seen = 0
    while cand >= 0 and seen < CHAIN:
        off = pos - cand
        if off > LONG_OFF:
            break
        ln = 0
        limit = min(n - pos, LONG_LEN[1])
        while ln < limit and w[cand + ln] == w[pos + ln]:
            ln += 1
        if ln > best_len and (ln >= SHORT_LEN[0] if off <= SHORT_OFF else ln >= LONG_LEN[0]):
            best_len, best_off = ln, off
            if ln == LONG_LEN[1]:
                break
        cand = prev[cand]
        seen += 1
    return best_len, best_off


def pack(data):
    """Raw bytes (even length) -> an LZ4W stream."""
    if len(data) & 1:
        raise ValueError('LZ4W works in words: the input length must be even')
    w = _words(data)
    n = len(w)
    out = bytearray()
    heads, prev = {}, [-1] * n

    def emit(lit, mm, oo, extra=None):
        out.extend((((len(lit) << 12) | (mm << 8) | oo)).to_bytes(2, 'big'))
        for v in lit:
            out.extend(v.to_bytes(2, 'big'))
        if extra is not None:
            out.extend(extra.to_bytes(2, 'big'))

    def index(i):
        if i + 1 < n:
            key = (w[i], w[i + 1])
            prev[i] = heads.get(key, -1)
            heads[key] = i

    lit = []
    pos = 0
    while pos < n:
        ln, off = _best_match(w, pos, heads, prev)
        short = ln and SHORT_LEN[0] <= ln <= SHORT_LEN[1] and off <= SHORT_OFF
        long_ = ln and LONG_LEN[0] <= ln <= LONG_LEN[1] and off <= LONG_OFF
        if not (short or long_):
            lit.append(w[pos])
            index(pos)
            pos += 1
            if len(lit) == MAX_LIT:
                emit(lit, 0, 0)
                lit = []
            continue
        if short:
            ln = min(ln, SHORT_LEN[1])
            emit(lit, ln - 1, off - 1)
        else:
            emit(lit, 0, ln - 2, off - 1)
        lit = []
        for i in range(pos, pos + ln):
            index(i)
        pos += ln
    while lit:
        emit(lit[:MAX_LIT], 0, 0)
        lit = lit[MAX_LIT:]
    out.extend(b'\0\0')
    return bytes(out)


def unpack(stream, size):
    """Reference decoder, for checking the asm against something readable."""
    out = bytearray()
    i = 0
    while True:
        tok = int.from_bytes(stream[i:i + 2], 'big')
        i += 2
        if tok == 0:
            break
        nlit, mm, oo = tok >> 12, (tok >> 8) & 15, tok & 255
        for _ in range(nlit):
            out.extend(stream[i:i + 2])
            i += 2
        if mm:
            ln, off = mm + 1, oo + 1
        elif oo:
            ln = oo + 2
            off = (int.from_bytes(stream[i:i + 2], 'big') & 0x7FFF) + 1
            i += 2
        else:
            continue
        src = len(out) - 2 * off
        for _ in range(ln):
            out.extend(out[src:src + 2])
            src += 2
    if len(out) != size:
        raise ValueError(f'decoded {len(out)} bytes, expected {size}')
    return bytes(out)


if __name__ == '__main__':
    raw = open(sys.argv[1], 'rb').read()
    packed = pack(raw)
    assert unpack(packed, len(raw)) == raw, 'round trip failed'
    open(sys.argv[2], 'wb').write(packed)
    print(f'{len(raw)} -> {len(packed)} ({len(packed) / len(raw) * 100:.1f} %)')
