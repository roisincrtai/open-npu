import AppKit
import SwiftUI

struct WindowControls: NSViewRepresentable {
    final class Host: NSView {
        override func viewDidMoveToWindow() {
            super.viewDidMoveToWindow()
            guard let window else { return }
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
