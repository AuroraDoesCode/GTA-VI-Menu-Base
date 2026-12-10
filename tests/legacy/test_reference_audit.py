import sys
import unittest
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools'))
from audit_legacy_reference import inspect, REFERENCE, EXPECTED_COUNT, EXPECTED_SHA256


def fixture(body, declared=3):
    return f'constexpr std::array<Hash, {declared}> g_crossmap = {{{body}}};'.encode()


class ReferenceAuditTests(unittest.TestCase):
    def test_archived_reference(self):
        self.assertTrue(inspect(REFERENCE.read_bytes(), EXPECTED_COUNT, EXPECTED_SHA256)['passed'])

    def test_valid(self):
        self.assertTrue(inspect(fixture('0x1,0x2,0x3'), 3)['passed'])

    def test_duplicate(self):
        self.assertFalse(inspect(fixture('0x1,0x2,0x1'), 3)['passed'])

    def test_zero(self):
        self.assertFalse(inspect(fixture('0x1,0x2,0x0'), 3)['passed'])

    def test_count(self):
        self.assertFalse(inspect(fixture('0x1,0x2', 3), 3)['passed'])
        self.assertFalse(inspect(fixture('0x1,0x2', 2), 3)['passed'])

    def test_malformed(self):
        for body in ('0x1,nope,0x3', '0x1,,0x3', '0x1,0x10000000000000000,0x3'):
            with self.subTest(body=body), self.assertRaises(ValueError):
                inspect(fixture(body), 3)

    def test_digest(self):
        original = inspect(fixture('0x1,0x2,0x3'), 3)
        self.assertFalse(inspect(fixture('0x3,0x2,0x1'), 3, original['sha256'])['passed'])


if __name__ == '__main__':
    unittest.main()
