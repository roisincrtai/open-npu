import SwiftUI
import Charts

struct Profiler: View {
    @ObservedObject var live: LiveDevices
    let count: Int
    @Binding var mhz: Int

    var body: some View {
        HStack {
            Stepper("Assumed clock  \(mhz) MHz", value: $mhz, in: 1...10000, step: 1)
            Spacer()
            Button("Reset counters") { live.reset() }
        }
        Text("RTL cycles per submission").font(.headline)
        if live.history.isEmpty {
            ContentUnavailableView("Waiting for PCI work", systemImage: "waveform.path.ecg",
                description: Text("Completed jobs appear here while the simulator is running."))
        } else {
            Chart(Array(live.history.enumerated()), id: \.offset) { index, value in
                BarMark(x: .value("Submission", index + 1), y: .value("Cycles", value))
                    .foregroundStyle(.blue.gradient).cornerRadius(2)
            }.frame(height: 165)
            Text("Most recent \(live.history.count) completed jobs across all devices.").foregroundStyle(.secondary)
        }
        Divider()
        Text("Per-device totals").font(.headline)
        Grid(alignment: .trailing, horizontalSpacing: 20, verticalSpacing: 10) {
            GridRow {
                Text("Slot"); Text("Jobs"); Text("Cycles"); Text("DMA bytes"); Text("MAC steps"); Text("Est. ms")
            }.font(.callout.bold())
            ForEach(0..<count, id: \.self) { i in
                GridRow {
                    Text("NPU \(i)")
                    Text("\(live.jobs[i, default: 0])")
                    Text("\(live.slotCycles[i, default: 0])")
                    Text("\(live.slotBytes[i, default: 0])")
                    Text("\(live.slotSteps[i, default: 0])")
                    Text(String(format: "%.4f", Double(live.slotCycles[i, default: 0]) / (Double(mhz)*1000)))
                }
            }
        }.monospacedDigit()
        Text("Estimated device time excludes host work, PCI transport and VM scheduling.").foregroundStyle(.secondary)
    }
}
