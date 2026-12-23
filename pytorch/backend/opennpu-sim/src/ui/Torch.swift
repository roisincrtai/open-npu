extension Command {
    static let torchTests = Command(id: "torch-test", title: "PyTorch backend", symbol: "square.3.layers.3d",
        detail: "Compare compiled inference with eager PyTorch. Requires the Python environment.")
    static let llm = Command(id: "llm", title: "Language generation", symbol: "text.bubble",
        detail: "Compare three greedy predictions on a local trained checkpoint. Run make llm-data first.")
}
