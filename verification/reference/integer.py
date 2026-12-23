"""Exact integer reference for the Open-NPU v0.1 inference path."""


def int32(x):
    return (x + 2**31) % 2**32 - 2**31


def gemm(a, b):
    """Multiply rectangular signed byte matrices. Return signed words."""
    if not a or not b or not b[0]:
        raise ValueError("empty matrix")
    if any(len(row) != len(b) for row in a) or any(len(row) != len(b[0]) for row in b):
        raise ValueError("incompatible shapes")
    if any(not isinstance(x, int) or not -128 <= x <= 127
           for matrix in (a, b) for row in matrix for x in row):
        raise ValueError("invalid INT8 element")
    columns = list(zip(*b))
    return [[int32(sum(x * y for x, y in zip(row, col))) for col in columns]
            for row in a]


def requantize(value, shift):
    """Scale by 2**-shift, round to nearest with ties to even, saturate."""
    if not 0 <= shift <= 31:
        raise ValueError("shift outside 0..31")
    scale = 1 << shift
    q, rem = divmod(value, scale)
    if 2 * rem > scale or (2 * rem == scale and q % 2):
        q += 1
    return min(127, max(-128, q))


def projection(a, weights, bias, shift):
    """Apply a per-output-channel bias and a shared binary scale."""
    product = gemm(a, weights)
    if len(bias) != len(product[0]) or any(int32(x) != x for x in bias):
        raise ValueError("expected one INT32 bias per channel")
    return [[requantize(int32(x + b), shift) for x, b in zip(row, bias)]
            for row in product]
