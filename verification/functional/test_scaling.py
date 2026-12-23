import unittest

from research.scaling import DESIGNS, intensity


class ScalingTests(unittest.TestCase):
    def test_designs(self):
        for name, lanes, tops in [
            ("Micro", 64, 0.0128), ("Small", 256, 0.0768), ("FPGA", 4096, 2.048),
            ("A", 262144, 629.1456), ("H", 851968, 2044.7232),
        ]:
            self.assertEqual(DESIGNS[name].lanes, lanes)
            self.assertAlmostEqual(DESIGNS[name].tops, tops)

    def test_memory_bound(self):
        self.assertAlmostEqual(intensity(1, 1, 1), 2 / 6)
        self.assertLess(intensity(1, 4096, 4096), 2)
        self.assertEqual(DESIGNS["H"].bounded_tops(4, 2), 8)
        self.assertEqual(DESIGNS["Micro"].bounded_tops(4, 2), 0.0128)
        with self.assertRaises(ValueError):
            intensity(0, 1, 1)
