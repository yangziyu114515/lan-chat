# LAN Chat v9.0.7

A native Windows instant-messaging app for local networks — Win32 + GDI, statically linked, single-exe, no runtime dependencies.

> **Source code of the current release lives in this repository** (`src/`, `tools/`, `installer/`); prebuilt binaries and installers are on the [Releases](https://github.com/yangziyu114515/lan-chat/releases) page. Separate per-version snapshots up to v9.0.0 are kept under `src/v8.9.x` and `src/v9.0` for history only.

## ⬇️ Download

| Program | File | Role |
| --- | --- | --- |
| Client | `client_v9.0.7.exe` | Install on every machine that joins the chat |
| Server | `server_v9.0.7.exe` | Run on one machine; others connect to it |
| Offline setup (NSIS) | `LanChat_v9.0.7_setup.exe` | Full installer, bundles the libVLC decode pack |
| Online setup (native) | `LanChat_v9.0.7_native_setup.exe` | Small WinHTTP installer; reads `latest.json`, downloads and verifies SHA256 |

Getting started: run the server first (default port 8888, IP shown in its window), then run the client, enter a nickname, hit **Scan** or type the server IP, and connect. Cloud sign-in is optional.

**Requirements:** Windows 7 / 10 / 11 (64-bit). Statically linked — no redistributables needed. Windows 7 is target-supported but not yet validated on real hardware.

## ✨ Features

- **Chat**: rooms and `/w` private messages, `@` mentions, quote-reply, message recall and edit, unread dividers, search, export (keyword + date filters), colored emoji, rounded bubbles with read receipts, avatar zoom card.
- **Files**: drag & drop, chunked resumable transfer, in-app image preview, clipboard image sync; default 20 GB per file (`max_upload_mb` in `client_config.ini`, `0` = unlimited), resumable across reconnects.
- **Voice & video**: hold-to-talk voice notes with in-bubble player (drag seek, speed 1.0–2.0x, remembered per user); video messages as 16:9 first-frame thumbnails, played by the built-in libVLC player; playback falls back to the system player when the decode pack is missing.
- **AI assistant**: separate window, code blocks, long-text wrapping, optional web search.
- **Accounts**: cloud sign-in with settings and history sync.
- **Themes**: dark / light / warm, follow-system or manual; global font scaling with window-follow.
- **Stability**: automatic reconnect with backoff (capped at 30 s), offline outbox delivered in order.
- **Auto-update (v9.0.5+)**: on startup the client silently compares `latest.json`, downloads, verifies SHA256 and swaps the binary — no confirmation prompt. A dedicated update window (never top-most, never bottom-most) renders the changelog as selectable rich text; the splash animation only plays after the update finishes.
- **Game space (v9.0+)**:
  - Undercover — the AI generates a near-synonym word pair, players describe in turn and vote.
  - Werewolf (v9.0.7) — up to 16 players; werewolf / wolf king / white wolf king, seer / witch / hunter / guard / idiot / knight / cupid, villagers. The role deck auto-balances with player count, everyone reviews the roles and their abilities and must confirm before the game starts; night actions, daytime speeches, exile votes.
  - Murder mystery — the AI writes the script (roles / secrets / culprit / clues) with fixed names for readability, multi-act investigation, then a final accusation vote.
  - Roulette duel (v9.0.5) — 2 or 4 players, easy / hard AI with a pseudo-thinking pause, a signed contract before play, item system (both item bars are visible), reload-round supplies, input locked during transition animations, 30-second action timer, invites and room-state cleanup.
  - Rooms can invite other users of the same server or fill seats with AI players; bottom-bar buttons wrap by measured text width so nothing is pushed off-screen when the window or font size changes.

## 🛡️ Security & License

- Traffic is plain TCP — use it only on trusted local networks, never expose it directly to the internet.
- Local-config secrets (`src/server/secrets_local.h`) are intentionally excluded from this repository; the published source compiles with zeroed key blobs.
- Licensed for installation and use of the shipped binaries; see [LICENSE](LICENSE). Report issues with version, OS build and reproduction steps.

## 📄 Changelog

**v9.0.7** — roulette-duel bottom bar adapts to measured text width; owner check is whitespace-tolerant; AI seat cap follows the server limit; the contract window opens automatically on start; werewolf expanded to 16 players with new roles and a pre-game role confirmation gate; hand-written native online installer.
**v9.0.6** — first-run connection wizard, richer in-game feedback, update-window layering and crash fixes, notification/efficiency work, game-window scaling, accessibility details, Windows 7 hardening (TLS probe, PowerShell 2.0-compatible update helper, embedded manifest, post-build compatibility gate).
**v9.0.5** — 2/4-player roulette duel, item system and item animations, AI pseudo-thinking, 30-second action timer, global font scaling, manifest-driven self-update on both executables.
**v9.0.4** — engineering groundwork: split server modules, externalized secrets, protocol tags centralized, crash dumps, logic tests as a build gate.
**Earlier** — see the Releases page.
