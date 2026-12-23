import AppKit
import SwiftUI

struct WindowControls: NSViewRepresentable {
    final class Host: NSView {
        override func viewDidMoveToWindow() {
            super.viewDidMoveToWindow()
            guard let window else { return }
            if let url = Bundle.main.url(forResource: "OpenNPU", withExtension: "icns"),
               let image = NSImage(contentsOf: url) {
                NSApp.applicationIconImage = image
                NSApp.dockTile.display()
            }
            window.styleMask.formUnion([.titled, .closable, .miniaturizable, .resizable])
            window.titleVisibility = .visible
            window.collectionBehavior.insert(.fullScreenPrimary)
            let controls: [NSWindow.ButtonType] = [.closeButton, .miniaturizeButton, .zoomButton]
            for type in controls {
                window.standardWindowButton(type)?.isHidden = false
            }
            if ProcessInfo.processInfo.environment["OPENNPU_CHECK_WINDOW"] == "1" {
                DispatchQueue.main.asyncAfter(deadline: .now() + 0.6) {
                    for type in controls {
                        guard let button = window.standardWindowButton(type),
                              button.isEnabled, !button.isHiddenOrHasHiddenAncestor,
                              !button.frame.isEmpty else { exit(1) }
                    }
                    print("Native close, minimize and zoom controls are visible and enabled")
                    exit(0)
                }
            }
        }
    }
    func makeNSView(context: Context) -> Host { Host() }
    func updateNSView(_ view: Host, context: Context) {}
}

struct Wordmark: View {
    @Environment(\.colorScheme) var appearance
    var body: some View {
        let name = appearance == .dark ? "OpenNPU-dark" : "OpenNPU"
        if let url = Bundle.main.url(forResource: name, withExtension: "svg"),
           let image = NSImage(contentsOf: url) {
            Image(nsImage: image).resizable().scaledToFit().frame(width: 149)
                .accessibilityLabel("OpenNPU").padding(.vertical, 12)
                .frame(maxWidth: .infinity, alignment: .leading).padding(.leading, 19)
        }
    }
}
