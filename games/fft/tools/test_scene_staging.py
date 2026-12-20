"""scene_staging: MS_FACE only where a scene record's staging in force is 'face'."""
import json
import tempfile
import unittest
from pathlib import Path

import scene_staging as s


def rec(staging, events, state='approved', previous=None):
    d = {} if staging is None else {'staging': dict(value=staging, state=state, previous=previous)}
    return {'events': events, 'decisions': d}


class Staging(unittest.TestCase):
    def test_face_only_in_force(self):
        with tempfile.TemporaryDirectory() as t:
            d = Path(t)
            (d / '003.json').write_text(json.dumps(rec('face', [3, 4, 5, 6])))
            (d / '009.json').write_text(json.dumps(rec('face', [9, 10], 'proposed', {'value': 'normal'})))
            (d / '001.json').write_text(json.dumps(rec(None, [1, 2])))     # before the decision
            (d / '00f.json').write_text(json.dumps(rec('normal', [15, 16])))
            faces = s.face_events(d)
        self.assertEqual(faces, {3, 4, 5, 6})
        self.assertEqual(s.flags(4, 2, faces), 2 | s.MS_FACE)
        self.assertEqual(s.flags(5, 0, faces), s.MS_FACE)
        self.assertEqual(s.flags(6, 15, faces), 15)       # placed by the beats: one camera
        self.assertEqual(s.flags(10, 2, faces), 2)        # a proposal is not in force


if __name__ == '__main__':
    unittest.main()
