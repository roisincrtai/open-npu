"""Ideal INT8 ceilings. Decimal units throughout. No timing or power model."""

from dataclasses import dataclass


@dataclass(frozen=True)
class Design:
    clusters: int
    side: int
    mhz: int

    @property
    def lanes(self):
        return self.clusters * self.side**2

    @property
    def tops(self):
        return 2 * self.lanes * self.mhz / 1e6

    def bounded_tops(self, bandwidth_tb_s, ops_per_byte):
        if bandwidth_tb_s <= 0 or ops_per_byte <= 0:
            raise ValueError("bandwidth and intensity must be positive")
        return min(self.tops, bandwidth_tb_s * ops_per_byte)


DESIGNS = {
    "Micro": Design(1, 8, 100),
    "Small": Design(1, 16, 150),
    "FPGA": Design(1, 64, 250),
    "A": Design(64, 64, 1200),
    "H": Design(208, 64, 1200),
}


def intensity(m, n, k):
    """Cold GEMM. Read each INT8 operand once and write each INT32 result once."""
    if min(m, n, k) <= 0:
        raise ValueError("expected positive dimensions")
    return 2 * m * n * k / (m * k + k * n + 4 * m * n)


if __name__ == "__main__":
    print("Design    Lanes     MHz   Ideal INT8 TOPS")
    for name, design in DESIGNS.items():
        print(f"{name:6} {design.lanes:8} {design.mhz:7} {design.tops:17.6f}")
    print("\nH at hypothetical 4 TB/s, cold GEMM with N = K = 4096")
    for tokens in (1, 32, 512):
        ratio = intensity(tokens, 4096, 4096)
        bound = DESIGNS["H"].bounded_tops(4, ratio)
        print(f"M = {tokens:3}: {ratio:7.2f} ops/byte, ceiling {bound:8.2f} TOPS")
