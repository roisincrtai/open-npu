import Foundation

// The simulator only consumes a tested worker. Synthesis of the executable
// and generated sources belongs to the external product/compiler targets.
struct Artifact {
    let executable: URL
    let report: String
    struct Failure: LocalizedError {
        let detail: String
        var errorDescription: String? { detail }
    }

    static func prepare(_ cfg: ClusterSettings, gb: Int, model: String, force: Bool) throws -> Artifact {
        let project = Bundle.main.bundleURL.deletingLastPathComponent().deletingLastPathComponent()
        var env = cfg.environment
        env["NPU_HBM_GB"] = String(gb)
        env["NPU_MODEL"] = model
        env["PATH"] = "/usr/bin:/bin:/usr/sbin:/sbin"
        func run(_ executable: URL, _ args: [String], inProject: Bool = false) throws -> String {
            let process = Process(), pipe = Pipe()
            process.environment = env
            if inProject { process.currentDirectoryURL = project }
            process.executableURL = executable
            process.arguments = args
            process.standardOutput = pipe
            process.standardError = pipe
            try process.run()
            let data = pipe.fileHandleForReading.readDataToEndOfFile()
            process.waitUntilExit()
            let text = String(decoding: data, as: UTF8.self).trimmingCharacters(in: .whitespacesAndNewlines)
            guard process.terminationStatus == 0 else { throw Failure(detail: String(text.suffix(600))) }
            return text
        }
        let url: URL
        if let file = ProcessInfo.processInfo.environment["OPENNPU_ARTIFACT"] {
            url = URL(fileURLWithPath: file)
        } else if !force && gb == 2 && cfg.isDefaultHardware {
            url = Bundle.main.executableURL!.deletingLastPathComponent().appendingPathComponent("npu-rtld")
        } else {
            let result = try run(URL(fileURLWithPath: "/usr/bin/make"), ["artifact"], inProject: true)
            guard let line = result.split(separator: "\n").last(where: { $0.hasPrefix("ARTIFACT build/artifacts/rtl-v1-") }) else {
                throw Failure(detail: "The compiler returned no RTL artifact.")
            }
            url = project.appendingPathComponent(String(line.dropFirst(9)))
        }
        let report = try run(url, ["--probe"])
        guard report.hasPrefix("OpenNPU-RTL/1 ") else { throw Failure(detail: "Unsupported RTL artifact.") }
        return Artifact(executable: url, report: report)
    }
}
