enum Catalog {
    static let title = "OpenNPU FPGA"
    static let items: [Command] = [
        .transfer, .fpga,
        Command(id: "eval-vpk180", title: "AMD VPK180", symbol: "point.3.connected.trianglepath.dotted", detail: "Portable RTL checks for serial bring-up, external memory transactions and peer links. Physical mapping pending."),
        Command(id: "eval-agilex7", title: "Agilex 7 M-Series", symbol: "memorychip", detail: "Portable DMA, SRAM and PCIe transaction checks. Physical HBM2e integration pending."),
        Command(id: "eval-haps200", title: "Synopsys HAPS-200", symbol: "rectangle.3.group", detail: "Portable checks across chip and switch boundaries. Physical FPGA partitioning pending.")
    ]
}
