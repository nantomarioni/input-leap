# File copy/paste between computers: design

Status: proposed 2026-12-23. The trial (step F0) is built, not yet run on the
real computers; the rest is not. Written against `79d4037c`.

## 1. Goal

Copy files in Explorer or Finder, move the cursor to another computer, paste.
Any file type, several files, folders. Mouse and keyboard stay smooth while
files travel, nothing is overwritten silently, and a failure says so.

In scope: Windows ↔ macOS first, then Mac ↔ Mac through the server.
Out of scope: Linux, drag and drop across the edge, folder synchronisation,
resuming an interrupted transfer, and computers where the app is not running.

## 2. Where things stand

- **Copy/paste of files does not exist.** The core's clipboard carries text,
  HTML and images (`IClipboard::EFormat`), no file list.
- **Drag and drop exists and does not work.** Tried on 2026-12-23 with the
  option on, Windows → Mac and Mac → Windows: both failed. That morning
  (09:08) the Mac client crashed while sending a file: `m_server` was already
  null in `Client::send_file_chunk`, so the connection had gone mid-transfer.
  Why it dropped, and why Windows → Mac failed, is not known. Even working,
  it is one file, no folders, no progress, loaded whole into memory and sent
  over the input connection. Deskflow removed the same feature as broken.
- **Copying a file disturbs the other clipboard today.** The core announces
  every clipboard change, so other computers lose what they held and get at
  most the file's name as text.

## 3. Decision: the app copies files, the core does not

The GUI app (`src/gui/app/`) detects, transfers and publishes the files,
beside its settings channel (`SyncService`, docs/ui-redesign.md §4.7).

| | In the app (chosen) | In the core |
|---|---|---|
| Permissions | runs as the logged-in user | may run elevated from the Windows service |
| Connection | its own, next to the settings channel | shared with input, or a new one |
| Clipboard | Qt writes native file lists on both systems | new code per platform |
| Trust | fingerprint check and Read/Write levels exist | certificate check only |
| Progress, errors | overlay and window at hand | log lines the app must parse |
| Cost | both apps must be running | works with the daemon alone |

The core needs one small change, to stay out of the way (§6).

## 4. How it behaves

1. **Copy** on A. A's app sees a file list and sends the server an *offer*:
   names, count, total size. No file content moves. Copying anything else
   later, on any computer, withdraws it.
2. **Cross** to B. B starts fetching at once if the total is within the
   automatic limit (default 200 MB). Above it, the overlay on B says
   "3 items, 2.1 GB copied on mac-studio" and the app offers **Get files**.
3. **Fetch.** Files land in a private folder on B. Past one second, the
   overlay shows progress and the app offers **Cancel**.
4. **Ready.** B's clipboard now holds the received files and the overlay
   says "Ready to paste". Ctrl+V / Cmd+V is then an ordinary local copy:
   Explorer or Finder shows its progress and asks about existing names.

Pasting before "Ready" pastes what B's clipboard held before. A cut
(Ctrl+X) counts as a copy: the original is never deleted.

**Why fetch on crossing, not on paste.** Finder wants files that exist on
disk; file promises are for dragging, not pasting. Producing files during the
paste risks freezing Finder, and clipboard managers can trigger it by
accident. Windows has a streaming alternative, but some apps do not accept
it. One behaviour on both systems is simpler, and the limit bounds the waste.

## 5. Transfer

### 5.1 Control messages

On the existing settings channel, one JSON line each, protocol 4. The server
holds the single current offer: the newest copy wins.

| Message | From → to | Content |
|---|---|---|
| `files-offer` | owner → server | offer id, first name, count, bytes |
| `files-withdraw` | owner → server | offer id |
| `files-available` | server → computer with the cursor | the offer and its owner |
| `files-open` | server → client | offer id, transfer id, `send` or `receive` |

The full file list never goes here: a line is capped at 1 MiB. Peers below
protocol 4 are never sent these, and the overlay says the other computer
needs an update.

The server's app already knows where the cursor is (`m_activeScreen`).

### 5.2 Data connection

- One new TLS connection per transfer, to the same port (24802 by default,
  already in the Windows firewall rule). **The client always dials**, whichever
  way the files go, because only the server accepts peers today.
- Its first line is `files`, not `hello`. A second `hello` would replace the
  peer's settings connection, since `SyncService` keeps one per name.
- It is accepted only if its certificate fingerprint is that of a connected
  peer with **Write** access, and the transfer id is one the server issued
  to that peer, unused and under 30 seconds old.
- Runs on a worker thread with at most 1 MiB queued, so memory stays flat and
  neither the window nor the core's input waits on it.

Stream: for each entry, a JSON line (`path`, `type`, `size`, `mtime`, `exec`)
followed by exactly `size` raw bytes, then an `end` line with the totals. A
missing `end`, a short file or a wrong total discards the whole transfer. TLS
already protects the content, so there is no separate checksum.

**Mac ↔ Mac:** the server passes the bytes between two data connections
without storing them.

### 5.3 What is sent

- File content, folder structure, modification time, executable bit.
- Not sent: permissions, ACLs, extended attributes, resource forks.
- Symbolic links are never followed; they are skipped and counted in the
  final message. Some macOS `.app` bundles rely on them and will not survive:
  send those zipped.
- Cloud-only files (iCloud, OneDrive) download when read, so they may be slow.

### 5.4 Receiving safely

Names come from the network, so B checks each path before creating anything:

- refuse absolute paths, `..`, drive letters and empty components, treating
  both `/` and `\` as separators;
- replace what the system does not allow (Windows: `< > : " | ? *`, control
  characters, trailing dots and spaces, `CON`, `NUL` and the like);
- give names that then collide a suffix (`report (2).pdf`);
- stop at the announced size, at 100,000 entries, and before the disk has
  less than 1 GB free.

Files go to `<app cache>/Received/<transfer id>/`, readable by the user only,
and are renamed from a partial folder once complete. A folder is deleted when
a newer transfer replaces it, but not within an hour of its creation, as a
paste may still be reading it. Leftovers over 24 hours old go at startup.

## 6. Clipboard rules

Two programs now watch one clipboard, which is where this could go wrong.

**The app**

- Windows: Qt's `dataChanged`. macOS: Qt only notices changes when the app is
  activated, so poll `NSPasteboard.changeCount` every 500 ms, and read the
  file list only when the change contains one.
- Publishes with `QMimeData::setUrls` plus a private marker type. A clipboard
  with the marker is never offered again, which prevents loops. `setText("")`
  first, or Qt also exports the paths as text.
- Before publishing, checks that the user copied nothing on B since the fetch
  began. If they did, their copy stays and the files are dropped.

**The core** (in `src/lib/platform`, through a `fork_*` hook)

- A clipboard holding a file list is not shared: no grab, no data. This
  covers both the user's copy on A and what the app publishes on B.
- On Windows, do this at both places: `onClipboardChange` / `checkClipboards`
  (the grab) and the read when the cursor leaves. A skipped grab must not
  clear `m_ownClipboard`: the grab is only sent on that change, so the next
  text copy would go unannounced.
- On macOS, mark what the core writes, as Windows does with
  `InputLeapOwnership`. The app needs it to tell synced text from a copy the
  user made, which would withdraw the offer.

## 7. Trust and settings

- Files need **Write** access in both directions: each computer trusts the
  other's certificate. Read access is not enough, and with TLS off there is
  no file copy. The app says which computer has to trust which.
- A **restricted client** neither offers nor accepts files. It enforces this
  itself, and the server does not offer to it either.
- New settings on the Server page, shared with the fleet like the others:
  **Copy files between computers** (on) and **Fetch automatically up to**
  (200 MB). Turning clipboard sharing off also turns this off.
- Received files are not marked as downloaded from the internet: they come
  from the user's own trusted computers.

## 8. The old drag and drop

Retire it once Windows ↔ Mac copy works: the app stops passing
`--enable-drag-drop` and the switch leaves the Server page. The core code can
go later; its messages must still be read and discarded, for older peers.

One visible effect: with that option off, the core does not let the cursor
change screens while the left button is held.

## 9. Code

| Where | What |
|---|---|
| `src/gui/app/FileOffer.{h,cpp}` | offers, the limit, which computer fetches |
| `src/gui/app/FileTransfer.{h,cpp}` | worker, stream format, path checks, received folder |
| `src/gui/app/FileClipboard.{h,cpp}`, `_mac.mm` | detect and publish; `changeCount` polling |
| `src/gui/app/SyncService.*` | protocol 4, the `files` connection |
| `src/fork/lib/platform/` + hooks | the core rules of §6 |
| `src/gui/qml/` | settings, **Get files**, progress, **Cancel** |

The `.mm` needs `SKIP_UNITY_BUILD_INCLUSION TRUE`.

## 10. Steps

| # | Scope | Done when |
|---|---|---|
| F0 | Spike on the real computers: publish local files from the app and paste them; read a copied file list in the background; confirm the settings channel connects Windows and Mac | the three assumptions in §11 hold |
| F1 | Core rules (§6) | copying a file leaves the other clipboard alone; text and image copy unchanged |
| F2 | Transfer engine with loopback tests, no clipboard | both directions, folders, hostile paths, cut connections, full disk |
| F3 | Offers, automatic fetch, publishing, overlay, settings | a picture, a folder and 1 GB copy both ways, with the mouse smooth |
| F4 | Mac ↔ Mac through the server; retire drag and drop | the same checks between two Macs |

The trial is the **File copy trial** switch on the Settings page (off by
default; both computers need it on). `FileClipboard` is meant to stay;
`FileTrial` is throwaway: up to 20 files and 512 KB inside one settings
message, sent when copied, put on the clipboard 1.5 s after the cursor
arrives. F1's first two rules (files are not shared, the grab flag on Windows)
are in the core; marking what the core writes on macOS is not.

F1 is useful alone. Unit tests cover the stream, path checks, limits and the
offer rules; pasting in Explorer and Finder needs a manual check per release.

## 11. Risks

| Risk | Response |
|---|---|
| macOS starts asking before apps read the clipboard. Announced by Apple, apparently not enforced as of 27.2 | tell the user where to allow it; F0 checks this |
| macOS asks for access to Desktop, Documents or Downloads when the app reads a copied file | expected once per folder; F0 confirms, and a refusal is reported by name |
| The settings channel is not yet verified between two real computers (docs/ui-redesign.md, status of 2026-10-31) | F0 checks it first; everything depends on it |
| The server's app falls back to a random port when 24802 is taken, which the firewall rule does not cover | report it as the reason when a transfer cannot connect |
| Fast Wi-Fi use by a transfer still delays input packets | measure in F3; add a speed limit if it shows |

## 12. Decisions to confirm

1. **Automatic limit:** 200 MB (recommended), another size, or always ask.
2. **Drag and drop:** retire it (recommended), or diagnose and repair it too.
3. **Mac ↔ Mac:** in F4 (recommended), or leave it out.
