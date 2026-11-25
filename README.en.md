# LAN Chat v8.9.0

A native Windows instant-messaging app for local networks — small, fast, no runtime dependencies.

> **This repository distributes the finished application only.** No source code is provided, and redistribution of the software is not permitted. Downloads are available on the [Releases](https://gitee.com/yangziyu114515/lan-chat/releases) page.
>
> New in v8.9.0: double-click any file bubble to view images, play videos or music inside the app.

## ⬇️ Download

| Program | File | Role |
| --- | --- | --- |
| Client | `client_v8.9.0.exe` | Install on every machine that joins the chat |
| Server | `服务器_v8.9.0.exe` | Run on one machine; others connect to it |

Getting started: run the server first (default port 8888, IP shown in its window), then run the client, enter a nickname, hit **Scan** or type the server IP, and connect. Cloud sign-in is optional.

**Requirements:** Windows 10 / 11 (64-bit). Windows 7 runs but is not fully validated. No redistributables needed — statically linked.

## ✨ Features

- **Chat**: multiple rooms (up to 100 users per server), Markdown-lite rendering, code highlighting, `/w` private messages, `@mentions`, server announcements, message recall within 2 minutes.
- **File transfer**: drag & drop, multi-select, 64 KB chunks, resumable transfer, up to 5 GB per file, clipboard image sync.
- **In-app preview (v8.9.0)**: double-click a file bubble to view images (fit / 1:1 / zoom / pan / Esc), play videos with in-window rendering and a time axis, or play mp3 / wav / flac / m4a / aac / ogg audio.
- **AI assistant**: streaming answers, cancellable, multi-turn context, real web search with cited sources, visible tool calls.
- **Server administration**: rooms, kick, mute, IP ban, online users and IPs, access password, dated logs, dark/light UI.
- **Optional cloud accounts**: register / sign in, message archiving, offline delivery.
- Dark / light / warm themes, adjustable font size, high-DPI aware, tray icon, automatic updates, LAN auto-discovery.

## 🛡️ Security & License

- Traffic is plain TCP — use it only on trusted local networks, never expose it directly to the internet.
- Proprietary software: licensed for installation and use of the shipped binaries only. Reverse engineering, re-distribution and resale are prohibited. See [LICENSE](LICENSE).
- Report issues on this repository's Issue page with version, OS build and reproduction steps.

## 📄 Changelog

**v8.9.0** — in-app image viewer, video player and audio player via double-click; sender-side and receiver-side preview; DPI-aware preview windows.
**v8.8.6** — flat input wells, rebuilt user list, full high-DPI support, central settings dialog, date separators, jump-to-latest, collapsible sidebar, server dark mode, plus fixes for off-screen window, half-painted dialogs, wrong tray version, disappearing exe after update.
**v8.8.5** — automatic reconnection, server password across restarts, cloud history paging, account sign-out, AI panel fixes, redesigned sign-in window.
**Earlier** — see the Releases page.
