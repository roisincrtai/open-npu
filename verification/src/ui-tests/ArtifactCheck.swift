import Foundation

@main
struct ArtifactCheck {
    static func main() throws {
        let cfg = ClusterSettings(pci: "10f0", cores: 2, contexts: 2, servers: 1, chips: 4, cap: "250")
        let artifact = try Artifact.prepare(cfg, gb: 2, model: "tiny-2G", force: true)
        precondition(artifact.report.hasSuffix("cycles=185"))
        print("PASS simulator loaded", artifact.report)
    }
}
