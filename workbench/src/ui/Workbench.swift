import SwiftUI

@main
struct Workbench: App {
    init() {
        let args = CommandLine.arguments
        if args.count > 1 {
            let product = args[1] == "products" && args.count == 3 &&
                ["1","1.58","4","8","16","32"].contains(args[2])
            guard args.count == 2 || args[1] == "compile" || product, let action = Command.all.first(where: { $0.id == args[1] }) else {
                print("Usage: npu [" + Command.all.map(\.id).joined(separator: "|") + "]")
                print("npu compile [CHILD.v ... TOP.sv]  |  npu products [1|1.58|4|8|16|32]")
                exit(args[1] == "--help" ? 0 : 2)
            }
            let process = action.task(files: product ? [args[2]] : args.dropFirst(2).map {
                URL(fileURLWithPath: $0).standardizedFileURL.path
            })
            do { try process.run() } catch { print(error); exit(1) }
            process.waitUntilExit()
            exit(process.terminationStatus)
        }
    }

    var body: some Scene {
        Window("Open-NPU", id: "workbench") { Console().frame(minWidth: 980, minHeight: 680).background(WindowControls()) }
            .windowStyle(.titleBar)
            .windowToolbarStyle(.expanded)
    }
}

struct Console: View {
    @State private var inference = InferenceSettings()
    @State private var config = ClusterSettings()
    @State private var transfer = TransferSettings()
    @State private var productID = "OpenNPU"
    @State private var modelID = "Micro-8x8"
    @State private var precision = "All"
    @State private var files: [String] = []
    @State private var selected: String? = "cluster"
    @State private var running: String?
    @State private var logs: [String: String] = [:]
    @State private var results: [String: Int32] = [:]

    var body: some View {
        NavigationSplitView {
            List(Command.all, selection: $selected) { item in
                HStack {
                    Label(item.title, systemImage: item.symbol)
                    Spacer()
                    if let status = results[item.id] {
                        Image(systemName: status == 0 ? "checkmark.circle.fill" : "xmark.circle.fill")
                            .foregroundStyle(status == 0 ? Color.green : .red)
                    }
                }
            }.navigationSplitViewColumnWidth(min: 225, ideal: 245)
        } detail: {
            if let action = Command.all.first(where: { $0.id == selected }) {
                VStack(alignment: .leading, spacing: 14) {
                    HStack {
                        Text(action.title).font(.title.bold())
                        Spacer()
                        if running == action.id { ProgressView().controlSize(.small) }
                        Button("Run", systemImage: "play.fill") { launch(action) }
                            .buttonStyle(.borderedProminent).disabled(running != nil)
                            .keyboardShortcut(.return, modifiers: .command)
                    }
                    if action.id == "cluster" {
                        ClusterPanel(settings: $config).disabled(running != nil)
                        Statistics(output: logs[action.id] ?? "")
                    }
                    if action.id == "model-run" {
                        ModelPanel(settings: $inference).disabled(running != nil)
                    }
                    if action.id == "transfer" {
                        TransferPanel(settings: $transfer).disabled(running != nil)
                    }
                    if action.id == "compile" {
                        SourcePicker(files: $files).disabled(running != nil)
                    }
                    if action.id == "products" {
                        Picker("Precision", selection: $precision) {
                            ForEach(["All", "1", "1.58", "4", "8", "16", "32"], id: \.self) { Text($0) }
                        }.pickerStyle(.segmented).disabled(running != nil)
                    }
                    if action.id == "socket-test" {
                        HStack {
                            Text("Product ID")
                            TextField("OpenNPU", text: $productID)
                            Text("Model ID")
                            TextField("Micro-8x8", text: $modelID)
                        }.textFieldStyle(.roundedBorder).disabled(running != nil)
                    }
                    Text(action.detail).foregroundStyle(.secondary)
                    ScrollView([.vertical, .horizontal]) {
                        Text(logs[action.id] ?? "$ build/npu " + action.id)
                            .font(.system(.body, design: .monospaced)).textSelection(.enabled).padding()
                    }.frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading)
                        .background(.background, in: RoundedRectangle(cornerRadius: 10))
                    Text("Local emulator   /   Physical verification pending").font(.caption)
                }.padding(24)
            }
        }
    }

    func launch(_ command: Command) {
        running = command.id
        results[command.id] = nil
        logs[command.id] = "$ build/npu " + command.id + "\n"
        let inputs = command.id == "socket-test" ? [productID, modelID] : command.id == "products" ? (precision == "All" ? [] : [precision]) : files
        let settings: [String:String]
        switch command.id {
        case "cluster": settings = config.environment
        case "transfer": settings = transfer.environment
        case "model-run": settings = inference.environment
        default: settings = [:]
        }
        DispatchQueue.global().async {
            let process = command.task(files: inputs, settings: settings)
            let pipe = Pipe()
            process.standardOutput = pipe
            process.standardError = pipe
            let summary = ["verify", "models", "full-test", "functional"].contains(command.id)
            var output = Data()
            var status: Int32 = 1
            do {
                try process.run()
                while true {
                    let bytes = pipe.fileHandleForReading.availableData
                    if bytes.isEmpty { break }
                    if summary { output.append(bytes); continue }
                    let message = String(decoding: bytes, as: UTF8.self)
                    DispatchQueue.main.async { logs[command.id, default: ""] += message }
                }
                process.waitUntilExit()
                status = process.terminationStatus
                if summary {
                    let path = "build/" + command.id + ".log"
                    try output.write(to: Command.root.appendingPathComponent(path), options: .atomic)
                    let text = String(decoding: output, as: UTF8.self)
                    let rows = text.split(separator: "\n").filter {
                        $0.hasPrefix("PASS ") || $0.hasPrefix("ULX3S RTL") || $0.hasPrefix("Packed ") ||
                        $0.hasPrefix("open-link ") || $0.hasPrefix("FAILED")
                    }.joined(separator: "\n")
                    DispatchQueue.main.async {
                        logs[command.id, default: ""] += rows + "\nFull log in " + path + "\n"
                    }
                }
            } catch {
                DispatchQueue.main.async { logs[command.id] = error.localizedDescription }
            }
            let code = status
            DispatchQueue.main.async {
                results[command.id] = code
                logs[command.id, default: ""] += "\nExit status \(code)"
                running = nil
            }
        }
    }
}
