extension Command {
    static let demo = Command(id: "demo", title: "Projection", symbol: "square.grid.3x3",
        detail: "Compare compiled RTL with a known integer projection.")
    static let socketTest = Command(id: "socket-test", title: "RTL socket", symbol: "point.3.connected.trianglepath.dotted",
        detail: "Start a temporary RTL socket, read its chip identity and verify a matrix job. IDs label this INT8 build.")
    static let guestTest = Command(id: "guest-test", title: "Linux PCIe", symbol: "cable.connector",
        detail: "Check enumeration and submit a test job in the running opennpu-rtl guest.")
    static let cycles = Command(id: "cycles", title: "RTL performance", symbol: "speedometer",
        detail: "Inspect RTL cycle counts, data movement and throughput at an assumed clock of 100 MHz.")
}
