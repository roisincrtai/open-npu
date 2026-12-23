from pathlib import Path
import subprocess
import tempfile
import unittest


class CompilerTests(unittest.TestCase):
    def test_invalid_source(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "bad.sv"
            for value in ("missing", "x[8]", "x @ 2", "8'd256"):
                path.write_text("module bad (\ninput wire [7:0] x,\noutput wire y\n);\n"
                                f"assign y = {value};\nendmodule\n")
                result = subprocess.run(["build/npu-vlog", path], capture_output=True, text=True)
                self.assertEqual(result.returncode, 1)
                self.assertIn("bad.sv:5:", result.stderr)

    def test_external_ansi_source(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "external.v"
            path.write_text("module example(input [7:0] a,b, output [7:0] y); "
                            "assign y=(a+b)^8'b10101010; endmodule")
            header = subprocess.check_output(["build/npu-vlog",path],text=True)
            self.assertIn("struct example",header)
            self.assertIn("170u",header)
            path.write_text("module x(input wire a,output wire y); assign y=a; endmodule")
            parent = Path(temp)/"parent.sv"
            parent.write_text("module top(input [7:0] a,output y); x cell0 (.a(a), .y(y)); endmodule")
            bad = subprocess.run(["build/npu-vlog",path,parent],capture_output=True,text=True)
            self.assertEqual(bad.returncode,1)
            self.assertIn("width mismatch",bad.stderr)
