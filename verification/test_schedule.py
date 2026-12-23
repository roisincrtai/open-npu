import csv
import subprocess
import unittest


class SchedulingTests(unittest.TestCase):
    def compare(self, name, clusters, tb, gpu_rate, gpu_bw):
        output = subprocess.check_output(["build/"+name],text=True)
        rows = list(csv.DictReader(output.splitlines()))
        self.assertEqual(len(rows),6)
        for row in rows:
            m,n,k = [int(row[x]) for x in ("M","N","K")]
            tiles = ((m+63)//64)*((n+63)//64)
            ops = m*n*k*2
            traffic = m*k+k*n+m*n*4
            rounds,offset = divmod(tiles-1,clusters)
            cycles = rounds*max(clusters,k)+offset+k
            self.assertEqual(int(row["tiles"]),tiles)
            self.assertEqual(int(row["cycles"]),cycles)
            self.assertEqual(int(row["active"]),min(tiles,clusters))
            memory = traffic/tb/1e6
            if name == "h100":
                bursts = (traffic+4095)//4096
                memory = ((bursts*768+624)//625)/1200
            self.assertAlmostEqual(float(row["memory_us"]),memory,places=6)
            us = max(cycles/1200,memory)
            self.assertAlmostEqual(float(row["model_us"]),us,places=6)
            self.assertAlmostEqual(float(row["useful_TOPS"]),ops/us/1e6,places=5)
            self.assertAlmostEqual(float(row["gpu_floor_us"]),
                                   max(ops/gpu_rate,traffic/gpu_bw)/1e6,places=6)

    def test_a100(self):
        self.compare("a100",64,2,624,2.039)

    def test_h100(self):
        self.compare("h100",208,4,1979,3.35)
