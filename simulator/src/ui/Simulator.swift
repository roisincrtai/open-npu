import SwiftUI

@main
struct Simulator: App {
    var body: some Scene {
        Window("OpenNPU Simulator", id: "simulator") {
            SimulatorView().frame(minWidth: 950, minHeight: 610)
                .background(WindowControls())
        }
        .windowStyle(.titleBar)
        .windowToolbarStyle(.expanded)
        .restorationBehavior(.disabled)
    }
}

private enum Page: String {
    case statistics = "Statistics"
    case profiler = "Performance profiler"
    case chips = "Chip specifications"
    case fabric = "open-switch"
}

struct SimulatorView: View {
    @StateObject private var live = LiveDevices()
    @State private var gb = 2
    @State private var attached = ClusterSettings(pci: "10f0", servers: 1, chips: 4)
    @State private var page: Page? = CommandLine.arguments.contains("settings") ? .chips : .statistics
    @State private var cluster = ClusterSettings()
    @State private var output = ""
    @State private var running = false
    @State private var mhz = 100

    var body: some View {
        NavigationSplitView {
            VStack(alignment: .leading, spacing: 0) {
                Wordmark()
                List(selection: $page) {
                    Section("Simulator") {
                        row(.statistics, "chart.bar.xaxis")
                        row(.profiler, "waveform.path.ecg")
                    }
                    Section("Settings") {
                        row(.chips, "cpu")
                        row(.fabric, "point.3.connected.trianglepath.dotted")
                    }
                }.listStyle(.sidebar)
                Divider()
                Label(live.active ? "Simulator running" : "Simulator offline", systemImage: "circle.fill")
                    .foregroundStyle(live.active ? Color.green : .secondary)
                    .padding(16)
            }.navigationSplitViewColumnWidth(min: 214, ideal: 235)
        } detail: {
            ScrollView {
                VStack(alignment: .leading, spacing: 18) {
                    Text((page ?? .statistics).rawValue).font(.title.bold())
                    switch page ?? .statistics {
                    case .statistics, .chips:
                        LivePanel(live: live, settings: $attached, gb: $gb, configuring: page == .chips)
                    case .profiler:
                        Profiler(live: live, count: attached.chips, mhz: $mhz)
                    case .fabric:
                        FabricPanel(settings: $cluster, output: $output, running: $running)
                    }
                }.padding(26).frame(maxWidth: .infinity, alignment: .leading)
            }
        }
        .onAppear {
            if ProcessInfo.processInfo.environment["OPENNPU_CHECK_WINDOW"] == nil && page != .chips {
                live.start(attached, gb: gb)
            }
        }.onChange(of: attached.frequency) { mhz = Int(attached.frequency).flatMap { (1...10000).contains($0) ? $0 : nil } ?? 100 }
        .onDisappear { live.stop() }
    }

    private func row(_ section: Page, _ icon: String) -> some View {
        Label(section.rawValue, systemImage: icon).tag(section)
    }
}
