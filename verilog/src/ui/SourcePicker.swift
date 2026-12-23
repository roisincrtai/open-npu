import SwiftUI

struct SourcePicker: View {
    @Binding var files: [String]
    var body: some View {
        HStack {
            Button("Choose Verilog files…") {
                let panel = NSOpenPanel()
                panel.allowsMultipleSelection = true
                panel.canChooseDirectories = false
                if panel.runModal() == .OK { files = panel.urls.map { $0.path } }
            }
            if !files.isEmpty {
                Text(files.map { URL(fileURLWithPath: $0).lastPathComponent }.joined(separator: ", "))
                    .lineLimit(1)
                Button("Use project") { files = [] }
            }
        }
    }
}
