enum Catalog {
    static let title = "OpenNPU Verification"
    static let items: [Command] = [.verify, .full, .cpu, .soc, .network, .transformer, .models, Command(id: "tile", title: "Tensor tile", symbol: "square.grid.3x3", detail: "Check partial tiles and stalls.")]
}
