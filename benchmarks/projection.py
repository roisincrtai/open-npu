"""Small synthetic linear layer with two tokens and three output channels."""

from struct import unpack

from compiler import commands
from runtime.functional import run
from verification.reference import integer


def main():
    tokens = [[2, -3, 5, 1], [1, 0, -2, 4]]
    weights = [[1, -2, 3], [4, 5, -6], [-2, 3, 1], [7, 0, -4]]
    bias = [3, 2, -1]
    shift = 1
    expected = integer.projection(tokens, weights, bias, shift)
    queue, host, count = commands.projection(tokens, weights, bias, shift)
    data = run(queue, host)
    result = unpack(f"<{count}b", data[:count])
    print(f"{len(queue) // commands.DESCRIPTOR.size} commands, {len(host)} host bytes")
    for i, row in enumerate(expected):
        actual = list(result[i * len(row):(i + 1) * len(row)])
        if actual != row:
            raise SystemExit(f"token {i} expected {row}, got {actual}")
        print(f"token {i} -> {actual}")


if __name__ == "__main__":
    main()
