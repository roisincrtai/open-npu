import Foundation

struct Command: Identifiable {
    let id: String
    let title: String
    let symbol: String
    let detail: String
    static let all = [
        Command(id: "verify", title: "Full verification", symbol: "checkmark.shield",
                detail: "Build and test every implemented milestone."),
        Command(id: "compile", title: "Verilog compiler", symbol: "cpu",
                detail: "Compile modular RTL into the C++ clock model."),
        Command(id: "cpu", title: "RISC-V and arithmetic", symbol: "memorychip",
                detail: "Exercise the controller, signed products and rounding."),
        Command(id: "demo", title: "Projection", symbol: "square.grid.3x3",
                detail: "Compare the functional simulator and integer reference."),
        Command(id: "study", title: "Performance study", symbol: "chart.bar",
                detail: "Inspect throughput and memory bandwidth ceilings.")
    ]
    static let root = URL(fileURLWithPath: CommandLine.arguments[0]).resolvingSymlinksInPath()
        .deletingLastPathComponent().deletingLastPathComponent()

    func task() -> Process {
        let process = Process()
        process.currentDirectoryURL = Self.root
        process.executableURL = URL(fileURLWithPath: "/usr/bin/make")
        process.arguments = [id]
        var env = ProcessInfo.processInfo.environment
        env["PATH"] = "/opt/homebrew/bin:/usr/local/bin:" + (env["PATH"] ?? "/usr/bin:/bin")
        process.environment = env
        return process
    }
}
