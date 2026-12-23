import SwiftUI

extension Command {
    static let transfer = Command(id: "transfer", title: "FPGA transfer", symbol: "arrow.up.arrow.down",
        detail: "Test compiled UART RTL locally or transfer bytes to the 64 KiB FPGA staging RAM at 115200 baud. Upload overwrites RAM from address zero. Download requires a new file.")
}
struct TransferSettings {
    var mode = "test", port = "", file = "", count = "256"
    var environment: [String:String] {
        ["FPGA_MODE":mode,"FPGA_PORT":port,"FPGA_FILE":file,"FPGA_BYTES":count]
    }
}
struct TransferPanel: View {
    @Binding var settings: TransferSettings
    var body: some View {
        Picker("Operation", selection: $settings.mode) {
            Text("UART test").tag("test")
            Text("Board RTL test").tag("board-test")
            Text("Run on board").tag("run")
            Text("Upload").tag("upload")
            Text("Download").tag("download")
        }.pickerStyle(.segmented).onChange(of: settings.mode) { settings.file = "" }
        if settings.mode != "test" && settings.mode != "board-test" {
            HStack {
                TextField("/dev/cu.usbserial…", text: $settings.port)
                if settings.mode == "download" {
                    Text("Bytes")
                    TextField("256", text: $settings.count).frame(width: 80)
                }
            }.textFieldStyle(.roundedBorder)
        }
        if settings.mode == "upload" || settings.mode == "download" {
            HStack {
                Text(settings.file.isEmpty ? "No file selected" : settings.file).lineLimit(1).truncationMode(.middle)
                Spacer()
                Button("Choose file…") {
                    let panel: NSSavePanel = settings.mode == "download" ? NSSavePanel() : NSOpenPanel()
                    if panel.runModal() == .OK { settings.file = panel.url?.path ?? "" }
                }
            }
        }
    }
}
