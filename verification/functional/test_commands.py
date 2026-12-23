import random
import struct
import subprocess
import unittest

from compiler.commands import Op, SCRATCH_BYTES, command, projection
from runtime.functional import run
from verification.reference import integer


class FunctionalTests(unittest.TestCase):
    def reject(self, queue, message, host=bytes(16)):
        with self.assertRaises(subprocess.CalledProcessError) as error:
            run(queue, host)
        self.assertEqual(error.exception.returncode, 1)
        self.assertIn(message, error.exception.stderr)

    def test_wire_format(self):
        # Literal descriptor independent of the simulator's decoder.
        self.assertEqual(command(Op.GEMM, 256, 1, 2, 3, 4, 5), bytes.fromhex(
            "03000000 00010000 01000000 02000000 03000000 04000000 05000000 00000000"))

    def test_known_projection(self):
        args = ([[2, -3, 5, 1], [1, 0, -2, 4]],
                [[1, -2, 3], [4, 5, -6], [-2, 3, 1], [7, 0, -4]], [3, 2, -1], 1)
        expected = [[-5, -1, 12], [18, -3, -8]]
        self.assertEqual(integer.projection(*args), expected)
        queue, host, count = projection(*args)
        self.assertEqual(run(queue, host), bytes.fromhex("fb ff 0c 12 fd f8") + host[count:])

    def test_seeded_projections(self):
        rng = random.Random(17)

        def matrix(rows, cols):
            return [[rng.randint(-128, 127) for _ in range(cols)] for _ in range(rows)]

        for shift in range(32):
            m, n, k = rng.randint(1, 9), rng.randint(1, 13), rng.randint(1, 17)
            bias = [rng.choice([2**31 - 1, -2**31, rng.randint(-500, 500)]) for _ in range(n)]
            args = matrix(m, k), matrix(k, n), bias, shift
            with self.subTest(shape=(m, n, k), shift=shift):
                queue, host, count = projection(*args)
                expected = integer.projection(*args)
                self.assertEqual(run(queue, host)[:count],
                                 bytes(x % 256 for row in expected for x in row))

    def test_all_int8_products(self):
        # Export all 65536 signed byte pairs in four outer products.
        # Use small batches so that input and output fit together in local SRAM.
        for start in range(-128, 128, 64):
            a = range(start, start + 64)
            b = range(-128, 128)
            host = struct.pack("<320b", *a, *b).ljust(65536, b"\0")
            queue = (command(Op.LOAD, 0, 0, m=320)
                     + command(Op.GEMM, 320, 0, 64, 64, 256, 1)
                     + command(Op.STORE, 0, 320, m=65536))
            expected = b"".join(struct.pack("<i", x * y) for x in a for y in b)
            self.assertEqual(run(queue, host), expected)

    def test_bias_wrap(self):
        host = struct.pack("<4i", 2**31 - 1, -2**31, 1, -1)
        queue = (command(Op.LOAD, 0, 0, m=16)
                 + command(Op.ADD, 16, 0, 8, 1, 2)
                 + command(Op.STORE, 0, 16, m=8))
        self.assertEqual(struct.unpack_from("<ii", run(queue, host)), (-2**31, 2**31 - 1))

    def test_rounding_and_clipping(self):
        values = [-2**31, -257, -7, -5, -3, -1, 0, 1, 3, 5, 7, 255, 2**31 - 1]
        expected = [-128, -128, -4, -2, -2, 0, 0, 0, 2, 2, 4, 127, 127]
        self.assertEqual([integer.requantize(x, 1) for x in values], expected)
        size = len(values)
        host = struct.pack(f"<{size}i", *values)
        queue = (command(Op.LOAD, 0, 0, m=len(host))
                 + command(Op.REQUANT, len(host), 0, m=size, shift=1)
                 + command(Op.STORE, 0, len(host), m=size))
        self.assertEqual(list(struct.unpack_from(f"<{size}b", run(queue, host))), expected)

    def test_dma_order_and_reset(self):
        last = SCRATCH_BYTES - 1
        queue = (command(Op.LOAD, last, 1, m=1)
                 + command(Op.STORE, 0, last - 1, m=2)
                 + command(Op.LOAD, 0, 1, m=1)
                 + command(Op.STORE, 2, 0, m=1))
        self.assertEqual(run(queue, b"abc"), b"\0bb")
        self.assertEqual(run(command(Op.STORE, 0, last, m=1), b"x"), b"\0")

    def test_bad_queues(self):
        self.reject(b"", "invalid queue length")
        self.reject(bytes(31), "invalid queue length")
        self.reject(command(Op.LOAD, 0, 0, m=1) + command(99, 0, 0),
                    "command 1: unknown opcode")
        for descriptor, reason in [
            (command(Op.LOAD, 0, 0, m=0), "range"),
            (command(Op.LOAD, 0, 15, m=2), "range"),
            (command(Op.STORE, 0, SCRATCH_BYTES, m=1), "range"),
            (command(Op.STORE, 0, 0, m=1, n=1), "reserved"),
            (command(Op.GEMM, 1, 8, 9, 1, 1, 1), "unaligned"),
            (command(Op.GEMM, 0, 0, 8, 1, 1, 1), "overlap"),
            (command(Op.GEMM, 0, 0, 0, 2**32-1, 1, 2**32-1), "range"),
            (command(Op.ADD, 4, 0, 16, 1, 2), "overlap"),
            (command(Op.ADD, 0, 0, 0, 1, 1), "overlap"),
            (command(Op.ADD, 0, 0, 0, 2**31, 2**31), "range"),
            (command(Op.REQUANT, 3, 0, m=1), "overlap"),
            (command(Op.REQUANT, 8, 0, m=1, shift=32), "invalid"),
        ]:
            with self.subTest(descriptor=descriptor):
                self.reject(descriptor, reason)

    def test_compiler_limits(self):
        with self.assertRaisesRegex(ValueError, "capacity"):
            projection([[0]] * 256, [[0] * 256], [0] * 256, 0)
        with self.assertRaises(ValueError):
            projection([[1, 2]], [[3]], [4], 0)
        with self.assertRaises(ValueError):
            projection([[1]], [[3]], [4], -1)
