import random
import subprocess
import tempfile
import unittest
from pathlib import Path
from compiler.commands import projection, command, Op
from runtime.functional import run


def emulate(queue, host, stall=0, trace=None):
    with tempfile.TemporaryDirectory() as temp:
        q, src, dst = (Path(temp)/name for name in ("queue", "in", "out"))
        q.write_bytes(queue)
        src.write_bytes(host)
        args = ["build/npu-emu", q, src, dst, str(stall)]
        if trace:
            args.append(trace)
        result = subprocess.run(args, capture_output=True, check=True, text=True, timeout=30)
        return dst.read_bytes(), dict(pair.split("=") for pair in result.stdout.split())


class SystemTests(unittest.TestCase):
    def test_tile_edges_and_backpressure(self):
        rng = random.Random(18)
        for m,n,k in [(1,1,1), (2,3,4), (8,8,7), (9,17,11), (19,3,8)]:
            def data(x,y):
                return [[rng.randint(-128,127) for _ in range(y)] for _ in range(x)]
            q,host,_ = projection(data(m,k),data(k,n),[17]*n,8)
            expected = run(q,host)
            for stalls in (0,2,7):
                output,stats = emulate(q,host,stalls)
                self.assertEqual(expected, output)
                self.assertEqual(int(stats["steps"]), ((m+7)//8)*((n+7)//8)*k)
                self.assertEqual(int(stats["stalled"])>0, stalls!=0)

    def test_trace_and_validation(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp)/"trace.csv"
            q = command(Op.LOAD,131071,0,m=1) + command(Op.STORE,1,131071,m=1)
            self.assertEqual(emulate(q,b"ab",2,path)[0], b"aa")
            rows = path.read_text().splitlines()
            self.assertEqual(sum(r.endswith(",1") for r in rows), 2)
            self.assertEqual(rows[1].split(",")[1], "0")
        for q in (bytes(31), bytes(32), command(1,0,0,m=3), command(3,0,1,2,1,1,1)):
            with self.assertRaises(subprocess.CalledProcessError):
                emulate(q,b"ab")
