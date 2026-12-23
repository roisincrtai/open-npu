enum Catalog {
    static let title = "OpenNPU Verification"
    static let items: [Command] = [
        .verify, .full, .cpu, .soc,
        Command(id: "tile", title: "Tensor tile", symbol: "square.grid.3x3", detail: "Check partial tiles and stalls."),
        Command(id: "fma-test", title: "Wide arithmetic", symbol: "multiply.circle", detail: "Verify FP16, BF16, TF32, FP32, FP64 and INT64 through both compiler outputs and the command queue."),
        Command(id: "burst-test", title: "SRAM bursts", symbol: "memorychip", detail: "Sweep four banks, then check byte enables, unaligned bursts, backpressure and reset."),
        Command(id: "pcie-test", title: "PCIe transactions", symbol: "cable.connector", detail: "Issue memory requests, submit GEMM and DOT through the BAR and stall completions."),
        Command(id: "peer-test", title: "Peer DMA", symbol: "arrow.left.arrow.right", detail: "Clock two chips through a direct SerDes link at four lane widths."),
        .network,
        Command(id: "rack-test", title: "Rack routing", symbol: "server.rack", detail: "Check eight server processes, 16 chips per node and a single PCIe switch."),
        .transformer, .models
    ]
}
