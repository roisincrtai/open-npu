import SwiftUI
extension Command {
    static let modelRun = Command(id: "model-run", title: "Load model", symbol: "square.and.arrow.down",
        detail: "Choose a trusted TorchScript model with one token tensor input. Enter space-separated token IDs for greedy decoding on the compiled RTL.")
}
struct InferenceSettings {
    var path = "", ids = "1 2 3", steps = 1
    var environment: [String:String] {
        ["MODEL_PATH":path, "MODEL_IDS":ids, "MODEL_STEPS":String(steps), "MODEL_BACKEND":"opennpu-sim"]
    }
}
struct ModelPanel: View {
    @Binding var settings: InferenceSettings
    var body: some View {
        HStack {
            Button("Select model…") {
                let panel = NSOpenPanel()
                if panel.runModal() == .OK { settings.path = panel.url?.path ?? "" }
            }
            Text(settings.path).lineLimit(1).truncationMode(.middle)
        }
        HStack {
            Text("Token IDs")
            TextField("Token IDs", text: $settings.ids).textFieldStyle(.roundedBorder)
            Stepper("Steps \(settings.steps)", value: $settings.steps, in: 1...4096)
        }
    }
}
