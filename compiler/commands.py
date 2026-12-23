"""Encode v0.1 descriptors and lower a dense projection to one cluster."""

from enum import IntEnum
from struct import Struct, pack


class Op(IntEnum):
    LOAD = 1
    STORE = 2
    GEMM = 3
    ADD = 4
    REQUANT = 5


DESCRIPTOR = Struct("<8I")
SCRATCH_BYTES = 128 * 1024


def command(op, dst, a, b=0, m=0, n=0, k=0, shift=0):
    return DESCRIPTOR.pack(op, dst, a, b, m, n, k, shift)


def projection(a, weights, bias, shift):
    """Return (queue, host input image, result byte count). Output starts at 0."""
    m, k, n = len(a), len(weights), len(bias)
    if not (m and k and n) or any(len(row) != k for row in a):
        raise ValueError("expected nonempty M x K input")
    if any(len(row) != n for row in weights) or not 0 <= shift <= 31:
        raise ValueError("invalid weight width or shift")

    # Scratchpad holds A, W, bias, accumulators, then quantized output.
    w = m * k
    bias_addr = (w + k * n + 3) & ~3
    acc = bias_addr + 4 * n
    out = acc + 4 * m * n
    count = m * n
    if out + count > SCRATCH_BYTES:
        raise ValueError("projection exceeds scratchpad capacity")
    host = bytearray(max(acc, count))
    for base, matrix in ((0, a), (w, weights)):
        for row in matrix:
            host[base:base + len(row)] = pack(f"<{len(row)}b", *row)
            base += len(row)
    host[bias_addr:acc] = pack(f"<{n}i", *bias)
    queue = [
        command(Op.LOAD, 0, 0, m=acc),
        command(Op.GEMM, acc, 0, w, m, n, k),
        command(Op.ADD, acc, acc, bias_addr, m, n),
        command(Op.REQUANT, out, acc, m=count, shift=shift),
        command(Op.STORE, 0, out, m=count),
    ]
    return b"".join(queue), host, count
