extension Command {
    static let verify = Command(id: "verify", title: "Core verification", symbol: "checkmark.shield",
                detail: "Build and test the RTL, simulators and architecture studies.")
    static let full = Command(id: "full-test", title: "Full verification", symbol: "checkmark.seal",
                detail: "Include PyTorch and local trained generation. Prepare with make torch-env llm-data.")
}
