import SwiftUI

@main
struct ToolApp: App {
    var body: some Scene {
        Window(Catalog.title, id: "tool") {
            Console().frame(minWidth: 920, minHeight: 590).background(WindowControls())
        }
        .windowStyle(.titleBar)
        .windowToolbarStyle(.expanded)
    }
}

struct Console: View {
#if FPGA
    @State private var transfer = TransferSettings()
#endif
    @State private var productID = "OpenNPU"
    @State private var modelID = "Micro-8x8"
    @State private var precision = "All"
    @State private var files: [String] = []
    @State private var operators: [String] = []
    @State private var selected: String? = Catalog.items.first?.id
    @State private var running: String?
    @State private var logs: [String: String] = [:]
    @State private var results: [String: Int32] = [:]

    var body: some View {
        NavigationSplitView {
            VStack(spacing: 0) {
                Wordmark()
                List(Catalog.items, selection: $selected) { item in
                    HStack {
                        Label(item.title, systemImage: item.symbol)
                        Spacer()
                        if let status = results[item.id] {
                            Image(systemName: status == 0 ? "checkmark.circle.fill" : "xmark.circle.fill")
                                .foregroundStyle(status == 0 ? Color.green : .red)
                        }
                    }
                }.listStyle(.sidebar)
            }.navigationSplitViewColumnWidth(min: 238, ideal: 255)
        } detail: {
            if let action = Catalog.items.first(where: { $0.id == selected }) {
                VStack(alignment: .leading, spacing: 14) {
                    HStack {
                        Text(action.title).font(.title.bold())
                        Spacer()
                        if running == action.id { ProgressView().controlSize(.small) }
                        Button("Run", systemImage: "play.fill") { launch(action) }
                            .buttonStyle(.borderedProminent).disabled(running != nil)
                            .keyboardShortcut(.return, modifiers: .command)
                    }
#if FPGA
                    if action.id == "transfer" {
                        TransferPanel(settings: $transfer).disabled(running != nil)
                    }
#endif
#if COMPILER
                    if action.id == "oncc" { OperatorPicker(files: $operators).disabled(running != nil) }
                    if action.id == "compile" {
                        SourcePicker(files: $files).disabled(running != nil)
                    }
                    if action.id == "products" {
                        Picker("Precision", selection: $precision) {
                            ForEach(["All", "1", "1.58", "3", "4", "8", "16", "32"], id: \.self) { Text($0) }
                        }.pickerStyle(.segmented).disabled(running != nil)
                    }
#endif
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
                }.padding(24)
            }
        }
    }

    func launch(_ command: Command) {
        running = command.id
        results[command.id] = nil
        logs[command.id] = "$ build/npu " + command.id + "\n"
        let inputs = command.id == "socket-test" ? [productID, modelID] : command.id == "products" ? (precision == "All" ? [] : [precision]) : (command.id == "oncc" ? operators : files)
        let settings: [String:String]
#if FPGA
        settings = transfer.environment
#else
        settings = [:]
#endif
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
