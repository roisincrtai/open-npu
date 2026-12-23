extension Command {
    static let torchTests = Command(id: "torch-test", title: "PyTorch backend", symbol: "square.3.layers.3d",
        detail: "Test LibTorch C++ graph lowering, quantization and clocked execution.")
    static let llm = Command(id: "llm", title: "Language generation", symbol: "text.bubble",
        detail: "Check three greedy predictions on a trained checkpoint. Run make llm-data first.")
}
