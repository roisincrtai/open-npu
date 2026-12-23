import subprocess
import unittest
from research.scaling import DESIGNS, intensity


class BudgetTests(unittest.TestCase):
    def test_bounds(self):
        rows = subprocess.check_output(["build/budget"], text=True).splitlines()[2:]
        self.assertEqual(len(rows),2)
        for row,name,bandwidth in zip(rows,("A","H"),(2,4)):
            d = DESIGNS[name]
            expected = (d.lanes,d.tops,1e6/d.mhz,300e6/d.lanes,400/d.tops,d.tops/bandwidth,
                        *(d.bounded_tops(bandwidth,intensity(m,4096,4096)) for m in (1,512)))
            self.assertEqual(len(row.split()),len(expected))
            for actual,want in zip(row.split(),expected):
                self.assertAlmostEqual(float(actual),want,delta=0.000051)

    def test_invalid_budget(self):
        for value in ("0","-1","nan","1.1"):
            result = subprocess.run(["build/budget","64","64","1","2","400","600",value],
                                    capture_output=True)
            self.assertEqual(result.returncode,1)
