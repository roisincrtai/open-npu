from pathlib import Path
import subprocess
import tempfile
import unittest


class CompilerTests(unittest.TestCase):
    def test_invalid_source(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "bad.sv"
            for value in ("missing", "x[8]", "x @ 2", "8'd1"):
                path.write_text("module bad (\ninput wire [7:0] x,\noutput wire y\n);\n"
                                f"assign y = {value};\nendmodule\n")
                result = subprocess.run(["build/npu-vlog", path], capture_output=True, text=True)
                self.assertEqual(result.returncode, 1)
                self.assertIn("bad.sv:5:", result.stderr)
