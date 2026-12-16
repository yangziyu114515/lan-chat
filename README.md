# LAN CHAT

局域网即时通讯工具，Windows 原生界面（Win32 API + GDI），双端静态链接，单文件运行。

当前版本：**9.0.0**。本版新增**游戏空间**：狼人杀 / 剧本杀 / 谁是卧底三款玩法，服务端权威裁定，AI 玩家真实调用大模型出题、发言、投票。

## 功能一览

- 聊天：房间 / 私聊 `/w`、@ 提及、引用回复、消息撤回与编辑、未读分割线、搜索、导出（关键词 + 日期筛选）
- 文件：拖入即发、大文件分块断点续传、图片应用内预览、复制图片自动同步
- 语音：按住说话、上滑取消、程序内播放、16k / 8k 两档
- AI 助手：独立对话窗，支持代码块与长文本断行
- 账号：云端登录、设置与历史同步
- 稳定性：断线自动重连（退避阶梯封顶 30s）、离线发件箱按序补发
- **游戏空间（v9.0 新增）**：
  - 谁是卧底 —— AI 现场出一对近义词，轮流描述、投票揪人
  - 狼人杀 —— 狼人 / 预言家 / 女巫 / 平民，夜间行动 + 白天发言 + 放逐投票
  - 剧本杀 —— AI 现写剧本（角色 / 秘密 / 凶手 / 线索），分幕搜证后投票指认
  - 房间可邀请服务器内他人，也可加 AI 玩家补位；进房带转场动画

## 工程结构

```
LanChat/
├─ src/
│  ├─ client/client.cpp        客户端（UTF-8 源，约 7.5k 行）
│  ├─ server/server.cpp        服务端（UTF-8 源，约 5k 行，含游戏引擎）
│  └─ common/                  v9.0 协议公共层预留
├─ resources/
│  ├─ lanchat.ico              程序图标
│  ├─ LanChatClient.rc         客户端版本资源（9.0.0.0）
│  └─ LanChatServer.rc         服务端版本资源（9.0.0.0）
├─ installer/LanChat.nsi       NSIS 安装包脚本
├─ tools/
│  ├─ make-installer.ps1       打安装包
│  └─ stress_test.cpp          长稳压测器
├─ docs/                       各版本方案与验收归档
├─ build/                      中间产物（编译副本、.o，可随时清空）
├─ dist/                       发布产物（exe、setup.exe）
├─ build.ps1                   一键编译
├─ README.txt                  随安装包分发的用户说明
└─ LICENSE.txt                 使用许可
```

## 游戏空间协议

GBK 文本帧，`|` 分隔字段，`\n` 分隔记录。

| 方向 | 帧 | 说明 |
| --- | --- | --- |
| C→S | `[GAME_HALL]` | 拉大厅房间列表 |
| C→S | `[GAME_NEW]类型\|上限` | 1 狼人杀 / 2 剧本杀 / 3 谁是卧底 |
| C→S | `[GAME_JOIN]id` / `[GAME_QUIT]` | 进出房间 |
| C→S | `[GAME_ADD_AI]` / `[GAME_START]` | 加 AI 玩家 / 房主开始 |
| C→S | `[GAME_SAY]文本` | 发言阶段说话 |
| C→S | `[GAME_VOTE]昵称` | 投票 |
| C→S | `[GAME_ACT]昵称` | 夜间行动（点自己 = 不动） |
| C→S | `[GAME_WHO]` | 请求可邀请的在线用户 |
| C→S | `[GAME_INVITE]昵称` | 邀请进房 |
| S→C | `[GAME_HALL]` | 每行 `id\|类型\|房主\|人数\|上限\|是否开始` |
| S→C | `[GAME_ROOM]` | 首行表头，其后每个玩家独占一行 |
| S→C | `[GAME_LOG]` `[GAME_WORD]` `[GAME_ENTER]` `[GAME_EXIT]` `[GAME_ERR]` `[GAME_INV]` | 日志 / 我的词 / 进出房 / 错误 / 邀请条 |
| S→C | `[GAME_PRIV]标题\|正文` | 只发给本人（身份牌、验人结果），正文可多行 |

## 工具链

| 项目 | 值 |
| --- | --- |
| 编译器 | MinGW-w64 GCC **16.2.0**（MSYS2，位于 `D:\msys64\mingw64`） |
| 资源编译 | windres（GNU Binutils 2.47） |
| 安装包 | NSIS **3.13**（`makensis`） |
| 语言标准 | `-std=c++11`，`-O2`，静态链接 `-static -s` |
| 目标 | Windows x64 |

## 构建

```powershell
cd D:\局域网聊天\LanChat
.\build.ps1                 # 编译双端到 dist\
.\build.ps1 -Clean          # 先清空 build\
.\build.ps1 -Version 9.0.0.0 # 换版本号（同步 rc + 产物名）
.\tools\make-installer.ps1  # 出安装包 dist\LanChat_v9.0.0_setup.exe
```

## 几个必须知道的坑

1. **源码统一 UTF-8，编译副本转 GBK**：`build.ps1` 会自动转码到 `build\*_gbk.cpp`，不要手改 build 里的副本。
2. **编译时把 `D:\msys64\mingw64\bin` 加进 PATH**：否则 `g++` 找不到 cc1plus，只会静默返回 exit=1。
3. **windres / ld 不能吃中文绝对路径**：会编码成乱码导致 "No such file"。资源与链接一律在 `build\` 内用相对路径，成品再用 PowerShell 复制到 `dist\`。
4. **GBK 源要显式 `-finput-charset=GBK -fexec-charset=GBK`**：GCC 16 默认按 UTF-8 读，不加会报 illegal byte sequence。
5. **安装到 `%LOCALAPPDATA%\LanChat`**：程序把 `client_config.ini` 写在 exe 同目录，装 Program Files 会因无写权限丢设置。因此安装包 `RequestExecutionLevel user`、注册表写 HKCU。
6. **协议帧有长度前缀**：一帧内可以带 `\n`，所以多行记录（`[GAME_ROOM]`、`[GAME_PRIV]`）不会被拆帧；但字段清洗必须把 `|` 换掉，否则列会错位。

## 安装包

- 输出：`dist\LanChat_v9.0.0_setup.exe`（约 908 KB）
- 安装目录：`%LOCALAPPDATA%\LanChat`，免管理员
- 组件：客户端（必装）、服务端（可选）、快捷方式
- 附：卸载程序、控制面板卸载项、开始菜单组、桌面图标、许可页

## 后续路线

见 `docs/9.0方案.md`：模块化拆分（client 多文件 / server 多文件）、协议 v2 二进制帧、
SQLite 持久化、CNG 加密。狼人杀目前为精简角色组（狼人 / 预言家 / 女巫 / 平民），
猎人、守卫、白痴等扩展角色按后续需求再加。
