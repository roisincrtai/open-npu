import SwiftUI


struct ClusterSettings {
    var product = "OpenNPU", model = "Micro-8x8", pci = "10f0", precision = "8"
    var cores = 1, contexts = 1, servers = 2, chips = 2, lanes = 4
    var frequency = "100", cap = "2000", active = "250"
    var isDefaultHardware: Bool {
        chips == 4 && pci == "10f0" && cores == 1 && contexts == 1 && precision == "8"
            && frequency == "100" && cap == "2000" && active == "250"
    }
    var environment: [String:String] {
        ["NPU_PRODUCT":product,"NPU_MODEL":model,"NPU_PCI":pci,"NPU_PRECISION":precision,
         "NPU_CORES":String(cores),"NPU_THREADS":String(contexts),"NPU_SERVERS":String(servers),
         "NPU_CHIPS":String(chips),"NPU_LANES":String(lanes),"NPU_MHZ":frequency,
         "NPU_MW":cap,"NPU_CORE_MW":active]
    }
}

struct ClusterPanel: View {
    @Binding var settings: ClusterSettings
    var body: some View {
        Grid(alignment: .leading, horizontalSpacing: 18, verticalSpacing: 12) {
            GridRow {
                field("Product ID", $settings.product)
                field("Model ID", $settings.model)
                DevicePicker(id: $settings.pci)
            }
            GridRow {
                Stepper("Cores  \(settings.cores)", value: $settings.cores, in: 1...32)
                Stepper("Threads  \(settings.contexts)", value: $settings.contexts, in: 1...16)
                Picker("Bits", selection: $settings.precision) {
                    ForEach(["1","1.58","3","4","8","16","32"], id: \.self) { Text($0) }
                }
            }
            GridRow {
                Stepper("Servers  \(settings.servers)", value: $settings.servers, in: 1...8)
                Stepper("Chips/server  \(settings.chips)", value: $settings.chips, in: 1...16)
                Picker("SerDes lanes per peer", selection: $settings.lanes) {
                    ForEach([1,2,4,8], id: \.self) { Text(String($0)) }
                }
            }
            GridRow {
                field("MHz", $settings.frequency)
                field("Cap mW", $settings.cap)
                field("Core mW", $settings.active)
            }
        }.padding(12).background(.quaternary.opacity(0.35), in: RoundedRectangle(cornerRadius: 10))
    }
    func field(_ label: String, _ text: Binding<String>) -> some View {
        HStack {
            Text(label).fixedSize()
            TextField(label, text: text).textFieldStyle(.roundedBorder)
        }
    }
}

struct Statistics: View {
    let output: String
    var body: some View {
        HStack(spacing: 10) {
            ForEach(output.split(separator: "\n").filter { $0.hasPrefix("STAT ") }, id: \.self) { line in
                let tokens = line.split(separator: " ")
                if tokens.count == 3 {
                    VStack(alignment: .leading, spacing: 4) {
                        Text(tokens[1] == "us" ? "µs" : String(tokens[1])).font(.caption).foregroundStyle(.secondary)
                        Text(tokens[2]).font(.title3.monospacedDigit().weight(.medium)).lineLimit(1).minimumScaleFactor(0.6)
                    }.padding(10).frame(maxWidth: .infinity, alignment: .leading)
                        .background(Color.accentColor.opacity(0.10), in: RoundedRectangle(cornerRadius: 9))
                }
            }
        }
    }
}

struct DevicePicker: View {
    @Binding var id: String
    var body: some View {
        Picker("PCI 1af4", selection: $id) {
            ForEach(0x10f0...0x10ff, id: \.self) { value in
                Text(String(value, radix: 16)).tag(String(value, radix: 16))
            }
        }
    }
}
