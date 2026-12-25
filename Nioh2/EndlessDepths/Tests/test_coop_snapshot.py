import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'Tools'))
from coop_snapshot import decode


class NativeSessionTests(unittest.TestCase):
    def test_host_role_does_not_imply_offline(self):
        result = decode(14, 0, [1, 1, 0, 0], 0, 1)
        self.assertTrue(result['native_host_role'])
        self.assertTrue(result['native_online_play'])
        self.assertEqual(result['other_players'], 1)

    def test_stale_slots_outside_online_state(self):
        result = decode(0, 0, [1, 1, 1, 1], 0, 0)
        self.assertFalse(result['native_online_play'])
        self.assertEqual(result['other_players'], 0)

    def test_guest_local_slot_is_excluded(self):
        result = decode(14, 2, [1, 0, 1, 1], 1, 1)
        self.assertTrue(result['native_guest_role'])
        self.assertEqual(result['other_players'], 2)

    def test_empty_online_state(self):
        self.assertFalse(decode(14, 0, [0]*4, 0, 0)['native_online_play'])

    def test_invalid_slot_fails_closed(self):
        with self.assertRaises(ValueError):
            decode(14, 4, [1]*4, 0, 0)


if __name__ == '__main__':
    unittest.main()
