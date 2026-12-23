enum Catalog {
    static let title = "OpenNPU Compiler"
    static let items: [Command] = [.compile, Command(id: "oncc", title: "Operator compiler", symbol: "square.stack.3d.up",
        detail: "Compile an operator to a native launch object in build/operator.o or run the bundled projection example."), .products, Command(id: "firmware", title: "Firmware ROM", symbol: "memorychip",
        detail: "Assemble the RV32 monitor and inspect the instruction ROM.")]
}
