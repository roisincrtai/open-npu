enum Catalog {
    static let title = "OpenNPU Compiler"
    static let items: [Command] = [.compile, .products, Command(id: "firmware", title: "Firmware ROM", symbol: "memorychip",
        detail: "Assemble the RV32 monitor and inspect the instruction ROM.")]
}
