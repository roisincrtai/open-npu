import SwiftUI

struct OperatorPicker: View {
    @Binding var files: [String]
    var body: some View {
        HStack {
            Button("Choose operator…") {
                let panel = NSOpenPanel()
                panel.canChooseDirectories = false
                if panel.runModal() == .OK, let url = panel.url { files = [url.path] }
            }
            if let file = files.first {
                Text(URL(fileURLWithPath: file).lastPathComponent)
                Button("Use example") { files = [] }
            }
        }
    }
}
