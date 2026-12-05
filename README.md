# 局域网聊天 LAN Chat

**一个 1 MB 的 Windows 局域网聊天工具。两个 exe，双击就能用，不用装运行库、不用配服务器、不需要联网。**

用 C++ 和 Win32 API 从零写的，单文件源码，静态链接。服务端开在一台机器上，其他人的客户端点「扫描」就能在同一网段里找到它，然后聊天、传文件、发语音。

![界面预览](docs/screenshots/hero.png)

## 它能做什么

| 分类 | 能力 |
| --- | --- |
| 聊天 | 多房间、私聊、@提醒、@所有人、引用回复、消息回执（√ / √√）、2 分钟内撤回 |
| 消息 | 彩色 emoji、Markdown 片段、Ctrl+F 搜索、Shift+回车换行 |
| 文件 | 拖拽发送、200 MB 大文件分块传输、断点续传、图片同步与预览 |
| 语音 | 30 秒语音消息，8 kHz WAV，直接走现有消息通道，不开新端口 |
| 记录 | 一键导出当前房间为自包含 HTML，双击就能用浏览器看 |
| AI | 内置 AI 助手窗口，走服务端转发，和聊天界面同一套观感 |
| 服务端 | 房间管理、踢人、禁言、封 IP、公告、房间密码、在线列表 |
| 外观 | 深浅主题、跟随系统、字号调节、圆角卡片界面、无原生灰边 |

## 两张界面截图

主窗口（未连接状态，空态提示都在）：

![客户端](docs/screenshots/client.png)

服务端（日志、在线用户、房间列表、管理按钮）：

![服务端](docs/screenshots/server.png)

## 30 秒上手

1. 到 [Releases](https://github.com/yangziyu114515/lan-chat/releases) 下载 `lan-chat_v8.9.6.zip`，解压。
2. 在一台机器上双击 `服务器_v8.9.6.exe`，窗口会显示本机 IP 和端口（默认 8888，被占用会自动顺延）。
3. 其他机器双击 `client_v8.9.6.exe`，填昵称 → 点「扫描」→ 双击找到的服务器。连不上就手动填 `IP:端口`。

两台机器在同一个路由器 / 同一个交换机下就行，不需要公网 IP，也不需要改防火墙（首次运行 Windows 会问一次，允许即可）。

## 下载

| 平台 | 地址 |
| --- | --- |
| GitHub Releases | <https://github.com/yangziyu114515/lan-chat/releases> |
| Gitee 发行版 | <https://gitee.com/yangziyu114515/lan-chat/releases> |

每个版本提供整包 zip、客户端 exe、服务端 exe 三种下载。程序是绿色版，不写注册表，删掉文件夹就干净了（配置存在同目录的 `client_config.ini` / `server_config.ini`）。

## 从源码编译

源码在 `src/v8.9.6/`，两个 cpp 各自独立，互相不引用。用 Dev-C++ 自带的 MinGW64 就行，不需要任何第三方库：

```bat
g++ -c client_v8.9.6.cpp -o client.o -std=c++11 -O2
windres -i LanChatClient.rc -o client_res.o
g++ client.o client_res.o -o client_v8.9.6.exe ^
    -lws2_32 -lshell32 -lcomctl32 -lgdi32 -lcomdlg32 -lwinhttp ^
    -lgdiplus -ldwmapi -lole32 -luuid -lversion -lwinmm ^
    -std=c++11 -O2 -mwindows -static -s
```

服务端把 `client` 换成 `server`、`LanChatClient.rc` 换成 `LanChatServer.rc` 即可。

> 仓库里的源码是 UTF-8 编码。用 Dev-C++ 打开如果中文变乱码，在「工具 → 编辑器选项 → 显示」里把编码设成 UTF-8；或者用 VS Code 打开后另存为 GBK 再编译。

## 云端历史（可选）

v8.9.x 起支持把聊天记录同步到自建的 Supabase 项目，服务端在 `server_config.ini` 里配置：

```ini
supabase_url_1 = https://your-proxy.example.com/api/supabase/chat
supabase_url_2 = https://your-project-ref.supabase.co
supabase_apikey = sb_publishable_REMOVED
supabase_client_token = your-client-token
```

不配这四项也不影响使用，只是「历史」按钮会提示未启用。**仓库里不包含任何真实密钥，配置文件也不会提交。**

## 常见问题

**扫描不到服务器？** 两台机器要在同一网段，且服务端窗口里显示的 IP 不是 `127.0.0.1`。虚拟机和宿主机之间通常需要把网卡改成桥接。

**连上了但收不到消息？** 客户端和服务端版本差异太大时，新报文会被降级成纯文本。建议两端一起更新。

**双击 exe 被杀毒软件拦了？** 没做代码签名，静态链接的单文件 exe 容易被误报，加个信任即可。

**能不能跨互联网用？** 设计目标是局域网。要跨网需要自己做端口映射，且没有加密，不建议在公网直接用。

## 版本

当前 `v8.9.6`。完整更新记录见各版本的 release 说明，历史版本源码在 `src/` 下按版本分目录存放。

## 许可

[MIT](LICENSE)
