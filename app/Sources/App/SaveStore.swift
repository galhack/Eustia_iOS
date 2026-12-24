import Foundation

/// One save file found in the player's save directory.
///
/// The engine writes `AiyokunoEustiaNNN.sud` (000 is the first normal slot,
/// 152 is the quick-save slot used by Q-SAVE / Q-LOAD).  The launcher only
/// reads the file names and their metadata here: it never opens, rewrites or
/// deletes a save.
struct SaveSlotSummary: Identifiable, Equatable {
    let slot: Int
    let fileName: String
    let modified: Date?
    let byteCount: Int64

    var id: String { fileName.lowercased() }

    var isQuickSave: Bool { slot == SaveStore.quickSaveSlot }

    /// A short label for the launcher.  Unknown numbers are still shown as a
    /// slot instead of being hidden, so newer game variants cannot make a
    /// real save disappear from this card.
    var displayName: String {
        let number = String(format: "%03d", slot)
        return isQuickSave ? "槽位 \(number) · 快速存档" : "槽位 \(number)"
    }
}

/// A read-only snapshot of the saves the launcher can currently see.
struct SaveSummary: Equatable {
    let slots: [SaveSlotSummary]

    static let empty = SaveSummary(slots: [])

    var hasSaves: Bool { !slots.isEmpty }
    var count: Int { slots.count }
    var totalBytes: Int64 { slots.reduce(0) { $0 + $1.byteCount } }

    /// The most recently modified save.  Saves without a modification date
    /// sort last, but remain visible in the list.
    var latest: SaveSlotSummary? {
        slots.max {
            ($0.modified ?? .distantPast) < ($1.modified ?? .distantPast)
        }
    }
}

/// Read-only discovery of save files for the launcher's status card.
///
/// The engine owns the real save format and directory redirection.  Keeping
/// this scanner pure (a root URL in, a value out) makes it independent of the
/// UI and lets the launcher state refresh whenever the app returns to front.
enum SaveStore {
    static let userDataDirectoryName = "UserData"
    static let fileNamePrefix = "AiyokunoEustia"
    static let quickSaveSlot = 152

    /// Scan `<saveRoot>/UserData` for regular `AiyokunoEustiaNNN.sud` files.
    /// A missing directory is a normal first launch and yields `.empty`.
    static func summary(in saveRoot: URL) -> SaveSummary {
        let userData = saveRoot.appendingPathComponent(userDataDirectoryName, isDirectory: true)
        let keys: [URLResourceKey] = [
            .isRegularFileKey, .contentModificationDateKey, .fileSizeKey,
        ]
        let urls =
            (try? FileManager.default.contentsOfDirectory(
                at: userData,
                includingPropertiesForKeys: keys,
                options: [.skipsHiddenFiles]
            )) ?? []

        var slots: [SaveSlotSummary] = []
        for url in urls {
            guard let slot = slotNumber(inFileName: url.lastPathComponent) else { continue }
            let values = try? url.resourceValues(forKeys: Set(keys))
            // A directory with a matching name is not a save.  Some file
            // providers report nil for isRegularFile; only reject an explicit
            // false so ordinary files are not dropped.
            if values?.isRegularFile == false { continue }
            slots.append(
                SaveSlotSummary(
                    slot: slot,
                    fileName: url.lastPathComponent,
                    modified: values?.contentModificationDate,
                    byteCount: Int64(values?.fileSize ?? 0)
                ))
        }
        slots.sort {
            if $0.slot != $1.slot { return $0.slot < $1.slot }
            return $0.fileName.localizedCaseInsensitiveCompare($1.fileName) == .orderedAscending
        }
        return SaveSummary(slots: slots)
    }

    /// `AiyokunoEustia152.sud` -> 152.  Matching is case-insensitive because
    /// the game's original data assumes a case-insensitive file system.
    /// Files with a missing number, a non-numeric number, a leading minus or
    /// another extension are ignored.
    static func slotNumber(inFileName name: String) -> Int? {
        let lower = name.lowercased()
        let prefix = fileNamePrefix.lowercased()
        guard lower.hasPrefix(prefix), lower.hasSuffix(".sud") else { return nil }
        let start = lower.index(lower.startIndex, offsetBy: prefix.count)
        let end = lower.index(lower.endIndex, offsetBy: -4)
        guard start < end else { return nil }
        let digits = lower[start..<end]
        guard digits.allSatisfy({ $0.isASCII && $0.isNumber }),
            let value = Int(digits),
            value <= Int(Int32.max)
        else { return nil }
        return value
    }
}
