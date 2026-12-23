import SwiftUI

struct FabricPanel: View {
    @Binding var settings: ClusterSettings
    @Binding var output: String
    @Binding var running: Bool

    var body: some View {
        Text("Rack topology").font(.headline)
        Text("Each server uses a full mesh of open-link SerDes pairs. One PCIe open-switch connects all servers in the rack. These settings drive a separate simulation on this Mac and leave the VM’s PCI devices unchanged.")
            .foregroundStyle(.secondary)
        ClusterPanel(settings: $settings).disabled(running)
        let links = settings.chips * (settings.chips - 1) / 2
        HStack {
            Label("\(links) direct links per server", systemImage: "point.3.connected.trianglepath.dotted")
            Spacer()
            Text(settings.servers == 1 ? "Switch idle" : "\(settings.servers) PCIe switch ports")
            Button(running ? "Running…" : "Simulate traffic", action: run)
                .buttonStyle(.borderedProminent).disabled(running)
        }
        Text("The selected precision applies to the packed arithmetic lane. The firmware queue uses INT8. Power limits and clock rates are estimates.").font(.callout).foregroundStyle(.secondary)
        Statistics(output: output)
        Text(output.split(separator: "\n").filter { !$0.hasPrefix("STAT ") }.joined(separator: "\n"))
            .font(.system(.callout, design: .monospaced)).textSelection(.enabled)
    }

    private func run() {
        running = true
        output = ""
        let environment = settings.environment
        DispatchQueue.global().async {
            let process = Process(), pipe = Pipe()
            process.executableURL = Bundle.main.executableURL!.deletingLastPathComponent().appendingPathComponent("cluster")
            process.environment = environment
            process.standardOutput = pipe
            process.standardError = pipe
            let report: String
            do {
                try process.run()
                let data = pipe.fileHandleForReading.readDataToEndOfFile()
                process.waitUntilExit()
                report = String(decoding: data, as: UTF8.self) + (process.terminationStatus == 0 ? "" : "\nSimulation failed")
            } catch { report = error.localizedDescription }
            DispatchQueue.main.async { output = report; running = false }
        }
    }
}
