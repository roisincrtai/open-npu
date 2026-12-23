extension Command {
    static let fpga = Command(id: "fpga", title: "ULX3S self-test", symbol: "cpu.fill",
        detail: "Run the board RTL, inject one bit error and check reset recovery.")
}
