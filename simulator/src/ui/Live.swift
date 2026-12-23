import SwiftUI
import Foundation


@MainActor
final class LiveDevices: ObservableObject {
    @Published var online = Set<Int>()
    @Published var slotCycles: [Int:UInt64] = [:]
    @Published var slotBytes: [Int:UInt64] = [:]
    @Published var slotSteps: [Int:UInt64] = [:]
    @Published var history: [UInt64] = []
    @Published var jobs: [Int:UInt64] = [:]
    @Published var cycles: UInt64 = 0
    @Published var bytes: UInt64 = 0
    @Published var steps: UInt64 = 0
    @Published var usage: [Int:UInt64] = [:]
    @Published var message = "Start the simulator to accept MacVM connections."
    @Published var active = false
    @Published var building = false
    @Published var artifact: Artifact?
    private var ready = Set<Int>()
    private var processes: [Process] = []
    private var generation = UUID()
    private var pending: [Int:String] = [:]
    private var monitor: NSObjectProtocol?

    private var binaries: URL {
        Bundle.main.executableURL!.deletingLastPathComponent()
    }

    func stop() {
        generation = UUID()
        for process in processes where process.isRunning { process.terminate() }
        for process in processes { process.waitUntilExit() }
        processes.removeAll()
        ready.removeAll()
        pending.removeAll()
        online.removeAll()
        active = false
        building = false
        message = "Stopped. PCI functions remain enumerated until the guest shuts down."
    }
    func reset() {
        jobs = [:]; cycles = 0; bytes = 0; steps = 0
        slotCycles = [:]; slotBytes = [:]; slotSteps = [:]; history = []
    }
    func start(_ cfg: ClusterSettings, gb: Int, force: Bool = false) {
        guard !active && !building else { return }
        let model = gb < 80 ? "tiny-\(gb)G" : cfg.model
        for id in [cfg.product,model] {
            guard id.range(of: "^[A-Za-z0-9_.-]{1,31}$", options: .regularExpression) != nil
                else { message = "Use 1–31 letters, digits, dots, underscores or hyphens."; return }
        }
        guard let pci = UInt16(cfg.pci, radix: 16), (0x10f0...0x10ff).contains(pci)
            else { message = "Choose a device ID between 10f0 and 10ff."; return }
        let token = UUID()
        generation = token
        building = true
        artifact = nil
        message = "Preparing and checking the RTL artifact…"
        Task {
            do {
                let built = try await Task.detached {
                    try Artifact.prepare(cfg, gb: gb, model: model, force: force)
                }.value
                guard token == generation else { return }
                building = false
                artifact = built
                launch(cfg, gb: gb, model: model, executable: built.executable)
            } catch {
                guard token == generation else { return }
                building = false
                message = "Build failed. " + error.localizedDescription
            }
        }
    }

    private func launch(_ cfg: ClusterSettings, gb: Int, model: String, executable: URL) {
        let folder = URL(fileURLWithPath: NSHomeDirectory()).appendingPathComponent("Library/Caches/ScriptableMacVM/Hardware")
        reset()
        usage = [:]
        let current = UUID()
        generation = current
        do {
            try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true,
                                                    attributes: [.posixPermissions: 0o700])
            for i in 0..<cfg.chips {
                let process = Process(), pipe = Pipe()
                process.executableURL = executable
                process.arguments = [folder.appendingPathComponent("opennpu-\(i).sock").path,model,cfg.product]
                var env = cfg.environment
                env["NPU_MODEL"] = model
                env["NPU_SLOT"] = String(i)
                env["NPU_TRANSPORT"] = "pci"
                env["NPU_HBM_GB"] = String(gb)
                process.environment = env
                process.standardOutput = pipe
                process.standardError = pipe
                pipe.fileHandleForReading.readabilityHandler = { [weak self] handle in
                    let data = handle.availableData
                    if data.isEmpty { handle.readabilityHandler = nil; return }
                    DispatchQueue.main.async {
                        guard let self, self.generation == current else { return }
                        self.read(i, String(decoding: data,as: UTF8.self))
                    }
                }
                process.terminationHandler = { [weak self] p in
                    DispatchQueue.main.async {
                        guard let self, self.generation == current else { return }
                        self.stop()
                        self.message = "Slot \(i) exited (\(p.terminationStatus)). Check for another running simulator."
                    }
                }
                try process.run()
                processes.append(process)
            }
            if monitor == nil {
                monitor = NotificationCenter.default.addObserver(forName: NSApplication.willTerminateNotification,
                    object: nil, queue: .main) { [weak self] _ in MainActor.assumeIsolated { self?.stop() } }
            }
            active = true
            message = "Starting \(cfg.chips) simulator workers…"
        } catch { stop(); message = error.localizedDescription }
    }
    func configure(_ settings: ClusterSettings) {
        let target = FileManager.default.homeDirectoryForCurrentUser
            .appendingPathComponent("Documents/macvm/vms/opennpu-rtl/Hardware.json")
        do {
            let process = Process(), pipe = Pipe()
            process.executableURL = binaries.appendingPathComponent("npu-hardware")
            process.arguments = [String(settings.chips), settings.pci]
            process.standardOutput = pipe
            try process.run()
            let data = pipe.fileHandleForReading.readDataToEndOfFile()
            process.waitUntilExit()
            guard process.terminationStatus == 0 else { message = "Check PCI device ID and chip count."; return }
            if FileManager.default.fileExists(atPath: target.path) {
                let prior = try JSONSerialization.jsonObject(with: Data(contentsOf: target))
                guard let entries = prior as? [[String:Any]], entries.enumerated().allSatisfy({ index, device in
                    device["socket"] as? String == "opennpu-\(index)" &&
                    device["configuration"] as? [Int] == [79,78,80,85,1,0,0,0]
                }) else { message = "The VM has a custom hardware configuration. Left unchanged."; return }
            }
            try data.write(to: target, options:.atomic)
            message = "Saved \(settings.chips) devices for opennpu-rtl. Restart the VM to apply the PCI layout."
        } catch { message = error.localizedDescription }
    }

    private func read(_ i: Int, _ chunk: String) {
        var lines = ((pending[i] ?? "") + chunk).components(separatedBy: "\n")
        pending[i] = lines.removeLast()
        for line in lines {
            let f = line.split(separator: " ")
            if f.last == "ready" {
                ready.insert(i)
                if ready.count == processes.count {
                    message = "Listening on \(ready.count) local sockets. Run a Linux PCI workload to connect."
                }
                continue
            }
            switch f.first {
            case "ATTACHED":
                online.insert(i)
                message = "Scriptable MacVM connected to the macOS RTL simulator."
            case "DETACHED": online.remove(i)
            case "JOB":
                guard f.count == 6 else { continue }
                jobs[i,default: 0] += 1
                let elapsed = UInt64(f[2]) ?? 0
                cycles += elapsed
                slotCycles[i,default:0] += elapsed
                slotBytes[i,default:0] += UInt64(f[3]) ?? 0
                slotSteps[i,default:0] += UInt64(f[4]) ?? 0
                if history.count == 64 { history.removeFirst() }
                history.append(elapsed)
                bytes += UInt64(f[3]) ?? 0
                steps += UInt64(f[4]) ?? 0
                usage[i] = UInt64(f[5])
            default: break
            }
        }
    }
}

struct LivePanel: View {
    @ObservedObject var live: LiveDevices
    @Binding var settings: ClusterSettings
    @Binding var gb: Int
    let configuring: Bool
    var body: some View {
        VStack(alignment: .leading, spacing: 16) {
            HStack {
                Label("Scriptable MacVM  /  opennpu-rtl", systemImage: "desktopcomputer")
                if live.building { ProgressView().controlSize(.small) }
                Spacer()
                if !configuring { Button("Reset counters") { live.reset() } }
                Button(live.active ? "Stop simulator" : "Start simulator") {
                    if live.active { live.stop() } else { live.start(settings,gb:gb) }
                }.buttonStyle(.borderedProminent).disabled(live.building)
            }
            Divider()
            if configuring {
                Text("Stop the simulator to edit the profile. Save the PCI layout before changing the device count or ID at the next VM boot.").foregroundStyle(.secondary)
                VStack(alignment: .leading,spacing: 12) {
                    HStack {
                        Text("Product")
                        TextField("OpenNPU", text:$settings.product)
                        Text("Model")
                        if gb < 80 { Text("tiny-\(gb)G").bold() }
                        else { TextField("Model", text:$settings.model) }
                        DevicePicker(id: $settings.pci).frame(width: 150)
                    }.textFieldStyle(.roundedBorder)
                    HStack {
                        Stepper("Chips  \(settings.chips)",value:$settings.chips,in:1...16)
                        Picker("HBM per chip",selection:$gb) {
                            ForEach([80,160,2,8],id:\.self) { Text($0 < 80 ? "\($0) GB · VM test" : "\($0) GB") }
                        }
                    }
                    HStack {
                        Stepper("Cores  \(settings.cores)", value: $settings.cores, in: 1...32)
                        Stepper("Contexts  \(settings.contexts)", value: $settings.contexts, in: 1...16)
                        Picker("Packed bits", selection: $settings.precision) {
                            ForEach(["1","1.58","3","4","8","16","32"], id: \.self) { Text($0) }
                        }
                    }
                    HStack {
                        Text("MHz")
                        TextField("MHz", text: $settings.frequency)
                        Text("Cap mW")
                        TextField("Cap", text: $settings.cap)
                        Text("Core mW")
                        TextField("Power", text: $settings.active)
                    }.textFieldStyle(.roundedBorder)
                    Text("The PCI queue runs one INT8 8 × 8 tile at a time. Core count and power budget control the RTL issue rate. Contexts are configuration metadata. The packed lane runs separately at startup.")
                        .foregroundStyle(.secondary)
                }.disabled(live.active || live.building)
                HStack {
                    Button("Save PCI layout for next boot") { live.configure(settings) }
                    Button("Rebuild and start") { live.start(settings, gb: gb, force: true) }.disabled(live.active || live.building)
                }
            } else {
                HStack(spacing: 18) {
                    Label(gb < 80 ? "tiny-\(gb)G" : settings.model, systemImage: "cpu")
                    Text("\(settings.chips) NPUs × \(gb) GB")
                    Text("\(settings.chips * gb) GB total")
                    Spacer()
                    Text("PCI 1af4:\(settings.pci)").monospaced()
                }.padding(14).background(.quaternary.opacity(0.5), in: RoundedRectangle(cornerRadius: 10))
                Text("Counters").font(.headline)
                Statistics(output:"STAT jobs \(live.jobs.values.reduce(0,+))\nSTAT cycles \(live.cycles)\nSTAT bytes \(live.bytes)\nSTAT MAC-steps \(live.steps)")
                Text("\(live.online.count) connected  /  \(settings.chips) slots     •     \(live.usage.values.reduce(0,+)) bytes of sparse HBM allocated").foregroundStyle(.secondary)
                Text("Completed jobs by device").font(.headline)
                LazyVGrid(columns:Array(repeating:GridItem(.flexible()),count:4),spacing:8) {
                    ForEach(0..<settings.chips,id:\.self) { i in
                        HStack {
                            Circle().fill(live.online.contains(i) ? Color.green : Color.secondary).frame(width:8,height:8)
                            Text("NPU \(i)").fontWeight(.medium)
                            Spacer()
                            Text("\(live.jobs[i,default:0])").monospacedDigit()
                        }.padding(9).background(.quaternary.opacity(0.45),in:RoundedRectangle(cornerRadius:8))
                    }
                }
            }
            Text(live.message).font(.callout)
            if let artifact = live.artifact, configuring {
                Text(artifact.report).font(.system(.caption, design: .monospaced))
                Text(artifact.executable.path).font(.caption).foregroundStyle(.secondary).textSelection(.enabled)
            }
            Spacer()
        }
    }
}
