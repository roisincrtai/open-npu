enum Catalog {
    static let title = "OpenNPU Design"
    static let items: [Command] = [
        .budget,
        Command(id: "silicon", title: "Process projections", symbol: "chart.bar",
                detail: "Estimate device time for 7 nm and 4 nm clock assumptions. Physical timing remains unverified.")
    ]
}
