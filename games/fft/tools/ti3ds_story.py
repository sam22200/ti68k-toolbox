#!/usr/bin/env python3
"""Drive a headless ti3ds-pc (TiEmu's core, the real AMS: VAT, heap, archive, program size)
through FFT's story start to the Orbonne battle, frame by frame and by RAM -- no X11, no
screenshot, many times faster than TiEmu's window -- then save a state to start from.

    ti3ds-pc IMAGE --load installed.t3s --serve 8091 &      (core + chapter sent, see fft-debug)
    TI3DS_HOST=127.0.0.1:8091 ti3ds_story.py [--save NAME] [--until CAM_REGEX]

Prints the battle State when it is reached (fftmem.py), saves state NAME on the host.
"""
import argparse
import os
import re
import sys
import urllib.request

os.environ.setdefault('TI_TARGET', '3ds')
import fftmem  # noqa: E402  (reads TI_TARGET when it builds its memory reader)

HOST = os.environ.get('TI3DS_HOST', '127.0.0.1:8089')


def post(path, body=b''):
    req = urllib.request.Request(f'http://{HOST}{path}', data=body, method='POST')
    return urllib.request.urlopen(req, timeout=120).read().decode()


def battle():
    try:
        b = fftmem.Battle()
        return b.read()
    except SystemExit:
        return None


def line(st):
    return (f"mode {st['mode']} act u{st['act']} ai {st['ai']} cam {st['cam']} "
            f"opening {st['opening']} banner {st['banner']}")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--save')
    ap.add_argument('--until', help='regex on the State line, waited for after the battle starts')
    ap.add_argument('--prog', default='fftstory')
    a = ap.parse_args()
    post(f'/run?prog={a.prog}&args=')
    post('/wait')
    post('/frames?n=240')
    st = None
    for _ in range(200):                      # ENTER through the title and the opening's beats
        st = battle()
        if st and st['opening'].get('stage') == 0:
            break
        post('/keys', b'ENTER'); post('/wait'); post('/frames?n=40')
    if not st or st['opening'].get('stage') != 0:
        sys.exit('no battle reached')
    print('battle:', line(st))
    if a.until:
        for _ in range(2000):
            st = battle()
            if st and not st['banner'] and re.search(a.until, line(st)):
                break
            post('/frames?n=1')
        print('until:', line(st))
    if a.save:
        print(post(f'/state/save?name={a.save}'))
    print(post('/frames?n=0'))


if __name__ == '__main__':
    main()
