"""The map Studio's renders made ahead, in a process of its own at the lowest priority
(mapstudio.warm_later): for every map whose row is stale (its record or the Studio's code
changed), its views, its 3DS look kits and its row, the map last touched first."""
import os

import look
import mapstudio as ms


def main():
    server = os.getppid()
    os.nice(19)
    for m in sorted(ms.opened(), key=lambda m: -(p.stat().st_mtime if (p := ms.RECORDS / ('%03d.json' % m)).exists() else 0)):
        if os.getppid() != server:              # the server left: its tree may be changing
            return
        if ms._kept(m)[0]:
            continue
        for rot in range(4):
            try:
                ms.source_view(m, rot)
                look.kit_bytes(m, rot)
            except Exception as e:
                print('warm %d/%d: %s' % (m, rot, e), flush=True)
        ms.keep_row(m)


if __name__ == '__main__':
    main()
