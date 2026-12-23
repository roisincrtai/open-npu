import Foundation

struct Command: Identifiable {
    let id: String
    let title: String
    let symbol: String
    let detail: String
    static let all = [
        .cluster,
        .verify,
        .full,
        .compile,
        Command(id: "firmware", title: "Firmware ROM", symbol: "memorychip",
                detail: "Assemble the RV32 monitor and inspect the generated instruction ROM."),
        .cpu,
        Command(id: "tile", title: "Tensor tile", symbol: "square.grid.3x3",
                detail: "Check partial tiles, stalls and integer wraparound."),
        .soc,
        .socketTest,
        .guestTest,
        .cycles,
        .transformer,
        .products,
        .network,
        .models,
        .torchTests,
        .llm,
        .modelRun,
        .budget,
        .fpga,
        .transfer,
        .a100,
        .h100,
        .demo,
        Command(id: "study", title: "Performance study", symbol: "chart.bar",
                detail: "Inspect throughput and memory bandwidth ceilings.")
    ]
    static let root: URL = {
        let bundle = Bundle.main.bundleURL
        if bundle.pathExtension == "app" {
            return bundle.deletingLastPathComponent().deletingLastPathComponent()
        }
        return URL(fileURLWithPath: CommandLine.arguments[0]).resolvingSymlinksInPath()
            .deletingLastPathComponent().deletingLastPathComponent()
    }()

    func task(files: [String] = [], settings: [String:String] = [:]) -> Process {
        let process = Process()
        process.currentDirectoryURL = Self.root
        process.executableURL = URL(fileURLWithPath: "/usr/bin/make")
        process.arguments = [id]
        if id == "products", let width = files.first {
            process.arguments = ["product", "PRECISION=" + width]
        }
        if id == "compile" && !files.isEmpty {
            process.executableURL = Self.root.appendingPathComponent("build/npu-vlog")
            process.arguments = files
        }
        var env = ProcessInfo.processInfo.environment
        env["PATH"] = "/opt/homebrew/bin:/usr/local/bin:" + (env["PATH"] ?? "/usr/bin:/bin")
        if id == "socket-test" && files.count == 2 {
            env["NPU_PRODUCT"] = files[0]
            env["NPU_MODEL"] = files[1]
        }
        process.environment = env.merging(settings) { _, value in value }
        return process
    }
}
