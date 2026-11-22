# LAN Chat System v8.9.0

A high-performance, lightweight LAN chat software developed with C++ and Win32 API. It supports text/file transfers, AI assistant dialogues, Gitee auto-updates, and rich administrative features.

## ✨ Core Features

### 💬 Chat & Communication
- **LAN Instant Messaging**: Built on a custom TCP protocol, supporting multi-room switching.
- **Rich Text & Custom UI**: Supports Dark/Light/Warm themes, auto-adapting to system settings. Features chat bubbles and code highlighting.
- **File Transfer**: Supports drag-and-drop, clipboard image sync, and **resumable transfer** (chunked) for large files.
- **Message Recall**: Allows recalling sent messages within 2 minutes.
- **In-App Preview**: Double-click any file bubble to view images, play videos or music right inside the app — no external player needed.

### 🤖 AI Assistant (Powered by DeepSeek)
- **Multi-turn Conversation**: Maintains context memory with a streaming typewriter output effect.
- **Function Calling**: Supports web search (Bocha), weather checking, math calculation, online user queries, setting reminders, etc.
- **Encoding Protection**: Precise UTF-8/GBK conversion handling to ensure perfect Chinese output.

### 🛡️ Admin & Security (Server-side)
- **Room Management**: Create private rooms (password required), room announcements.
- **User Management**: Kick, mute/unmute, view user IP.
- **IP Banning**: One-click blacklist for troublemakers.
- **Sensitive Word Filter**: Built-in dictionary to automatically block inappropriate content.

### 🔄 Other Features
- **v8.9.0**: flat input wells, owner-drawn user list with IP / mute badge, high-DPI scaling (main window + dialogs), unified settings dialog, chat date separators, "jump to latest", collapsible sidebar (Ctrl+B), server dark theme; fixed window restored off-screen, input boxes blending into cards, dialogs painted only half at high DPI.
- **v8.8.5**: auto-reconnect after connection loss, cloud history paging, cloud account sign-out, AI panel fixes.
- **Auto Update**: Based on Gitee Releases API, detects new versions on startup, and precisely matches client/server download URLs.
- **System Tray**: Supports minimizing to tray and balloon notifications for new messages.

## 🚀 Build Guide

This project is developed with **Dev-C++ (MinGW64)**. No extra environment setup is required.

### Server Compilation
1. Open `服务器.cpp`.
2. Go to **Project Properties -> Parameters -> Linker** and add:
   ```text
   -lws2_32 -lcomctl32 -lgdi32 -lcomdlg32 -lshell32