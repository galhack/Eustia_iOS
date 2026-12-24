import Foundation

// Standalone regression checks for the launcher's read-only save scanner.
// Run with tools/apple/test_save_store.sh (no game data or simulator needed).

func expect(
    _ condition: @autoclosure () -> Bool, _ message: String,
    file: StaticString = #file, line: UInt = #line
) {
    guard condition() else {
        fputs("FAIL \(file):\(line): \(message)\n", stderr)
        exit(1)
    }
}

@main
enum SaveStoreTests {
    static func main() throws {
        let fm = FileManager.default
        let root = fm.temporaryDirectory.appendingPathComponent(
            "eustia-save-store-tests-\(UUID().uuidString)", isDirectory: true)
        defer { try? fm.removeItem(at: root) }

        // 1. Missing directory and empty directory are normal first-launch states.
        expect(SaveStore.summary(in: root) == .empty, "missing save directory should be empty")
        let userData = root.appendingPathComponent(
            SaveStore.userDataDirectoryName, isDirectory: true)
        try fm.createDirectory(at: userData, withIntermediateDirectories: true)
        expect(SaveStore.summary(in: root) == .empty, "empty UserData should be empty")

        // 2. Only AiyokunoEustiaNNN.sud regular files count.
        try Data(repeating: 0, count: 12).write(
            to: userData.appendingPathComponent("AiyokunoEustia000.sud"))
        try Data(repeating: 0, count: 34).write(
            to: userData.appendingPathComponent("AiyokunoEustia152.SUD"))
        try Data(repeating: 0, count: 5).write(
            to: userData.appendingPathComponent("aiyokunoeustia007.sud"))
        for ignored in [
            "AiyokunoEustia.sud", "AiyokunoEustia12x.sud", "AiyokunoEustia-1.sud",
            "AiyokunoEustia001.sud.bak", "AiyokunoEustia999.txt", "Other000.sud",
        ] {
            try Data([1]).write(to: userData.appendingPathComponent(ignored))
        }
        try fm.createDirectory(
            at: userData.appendingPathComponent("AiyokunoEustia099.sud"),
            withIntermediateDirectories: true)

        let t0 = Date(timeIntervalSince1970: 1_700_000_000)
        let t1 = Date(timeIntervalSince1970: 1_700_000_200)
        try fm.setAttributes(
            [.modificationDate: t0],
            ofItemAtPath: userData.appendingPathComponent("AiyokunoEustia000.sud").path)
        try fm.setAttributes(
            [.modificationDate: t1],
            ofItemAtPath: userData.appendingPathComponent("AiyokunoEustia152.SUD").path)
        try fm.setAttributes(
            [.modificationDate: t0],
            ofItemAtPath: userData.appendingPathComponent("aiyokunoeustia007.sud").path)

        let summary = SaveStore.summary(in: root)
        expect(summary.count == 3, "three real saves should be found")
        expect(summary.slots.map(\.slot) == [0, 7, 152], "slots should be sorted numerically")
        expect(summary.slots.last?.isQuickSave == true, "slot 152 is the quick save")
        expect(summary.slots.first?.isQuickSave == false, "slot 000 is not a quick save")
        expect(summary.latest?.slot == 152, "latest should use the modification date")
        expect(summary.latest?.displayName == "槽位 152 · 快速存档", "quick save label")
        expect(summary.slots[1].displayName == "槽位 007", "normal save label is zero padded")
        expect(summary.totalBytes == 12 + 34 + 5, "total bytes ignores directories and other files")
        expect(summary.latest?.modified == t1, "modification date should be preserved")

        // 3. Pathological names are rejected without trapping on Int overflow.
        expect(
            SaveStore.slotNumber(inFileName: "AiyokunoEustia999999999999999999999.sud") == nil,
            "overflowing slot should be ignored")
        expect(
            SaveStore.slotNumber(inFileName: "AiyokunoEustia2147483648.sud") == nil,
            "slot outside Int32 should be ignored")
        expect(
            SaveStore.slotNumber(inFileName: "AiyokunoEustia2147483647.sud") == 2_147_483_647,
            "largest Int32 slot should parse")

        // 4. A real launch after adding a newer save updates the snapshot.
        try Data(repeating: 0, count: 99).write(
            to: userData.appendingPathComponent("AiyokunoEustia001.sud"))
        try fm.setAttributes(
            [.modificationDate: t1.addingTimeInterval(60)],
            ofItemAtPath: userData.appendingPathComponent("AiyokunoEustia001.sud").path)
        let refreshed = SaveStore.summary(in: root)
        expect(refreshed.count == 4, "new save should appear after rescan")
        expect(refreshed.latest?.slot == 1, "newest save should be selected")
        expect(refreshed.totalBytes == 12 + 34 + 5 + 99, "total bytes should be refreshed")

        print("SaveStoreTests: all checks passed")
    }
}
