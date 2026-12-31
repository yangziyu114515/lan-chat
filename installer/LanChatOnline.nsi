Unicode true
!include "MUI2.nsh"
!include "FileFunc.nsh"

; 产品版本只用于安装包属性与输出文件名；运行时会自动检测最新 Release。
!ifndef PRODUCT_VERSION
!define PRODUCT_VERSION "9.0.7"
!endif

!define PRODUCT_NAME      "LAN CHAT"
!define PRODUCT_PUBLISHER "杨子"
!define PRODUCT_WEB       "https://github.com/yangziyu114515/lan-chat"
!define APP_DIR           "LanChat"
!define LATEST_SETUP_FILE "LanChat_latest_setup.exe"
!define INFO_FILE         "lc_online_info.txt"
!define PATH_FILE         "lc_online_path.txt"

Name "${PRODUCT_NAME} ${PRODUCT_VERSION} 在线安装包"
OutFile "..\dist\LanChat_v${PRODUCT_VERSION}_online_setup.exe"
InstallDir "$LOCALAPPDATA\${APP_DIR}"
RequestExecutionLevel user
SetCompressor /SOLID lzma
ShowInstDetails show

VIProductVersion "${PRODUCT_VERSION}.0"
VIAddVersionKey /LANG=2052 "ProductName"     "${PRODUCT_NAME} 在线安装包"
VIAddVersionKey /LANG=2052 "FileDescription" "${PRODUCT_NAME} 在线安装程序（自动检测并下载最新版）"
VIAddVersionKey /LANG=2052 "FileVersion"     "${PRODUCT_VERSION}"
VIAddVersionKey /LANG=2052 "ProductVersion"  "${PRODUCT_VERSION}"
VIAddVersionKey /LANG=2052 "CompanyName"     "${PRODUCT_PUBLISHER}"
VIAddVersionKey /LANG=2052 "LegalCopyright"  "Copyright (c) 2026 ${PRODUCT_PUBLISHER}"

!define MUI_ABORTWARNING
!define MUI_ICON   "..\resources\lanchat.ico"
!define MUI_UNICON  "..\resources\lanchat.ico"

!define MUI_WELCOMEPAGE_TEXT "欢迎使用 LAN CHAT 在线安装包。$\r$\n$\r$\n本引导程序体积很小，点击「下一步」后会自动检测 Gitee（国内优先）或 GitHub 上的最新正式版，把完整安装包（约 16 MB，含视频解码包）直接保存到当前用户的「下载」文件夹；校验通过后自动启动官方安装向导，安装包会保留在下载文件夹中。$\r$\n$\r$\n若网络较慢或下载失败，请改用离线安装包 LanChat_vX.X.X_setup.exe。$\r$\n作者：杨子"

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_TEXT "安装向导已经结束。最新安装包已保留在当前用户的「下载」文件夹中，可随时重新运行。$\r$\n$\r$\n如未完成安装，可重新运行本在线安装包，或使用下载文件夹中的离线安装包。"
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_LANGUAGE "SimpChinese"

Section "下载最新版并安装 LAN CHAT" SEC_MAIN
    SetOutPath "$TEMP"
    File "online-download.ps1"
    Delete "$TEMP\${INFO_FILE}"
    Delete "$TEMP\${PATH_FILE}"
    Call DownloadLatest

    ; 完整离线包自带组件选择、快捷方式与卸载器，由它完成真正安装。
    ; 下载的 setup 保留在用户“下载”文件夹，不随临时文件删除。
    ExecWait '"$R9"' $R0
    Delete "$TEMP\${INFO_FILE}"
    Delete "$TEMP\${PATH_FILE}"
    Delete "$TEMP\online-download.ps1"
SectionEnd

Function DownloadLatest
    DetailPrint "正在检测 Gitee / GitHub 最新版本…"
    nsExec::ExecToStack 'powershell.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "$TEMP\online-download.ps1" -Latest -Owner "yangziyu114515" -Repo "lan-chat" -MinSize 5000000 -InfoFile "$TEMP\${INFO_FILE}" -PathFile "$TEMP\${PATH_FILE}"'
    Pop $R2
    Pop $R1
    StrCmp $R2 0 download_latest_ok

    DetailPrint "自动检测或下载失败（退出码 $R2）：$R1"
    MessageBox MB_OK|MB_ICONSTOP "在线安装包未能获取最新版本。$\r$\n$\r$\n请检查网络后重试，或直接下载离线安装包：$\r$\nLanChat_vX.X.X_setup.exe$\r$\n$\r$\n发布地址：${PRODUCT_WEB}"
    Abort

  download_latest_ok:
    IfFileExists "$TEMP\${INFO_FILE}" 0 info_done
    FileOpen $R3 "$TEMP\${INFO_FILE}" r
    IfErrors info_done
    FileRead $R3 $R4
    FileRead $R3 $R5
    FileClose $R3
    DetailPrint "检测到最新版本：$R5"
  info_done:
    StrCpy $R9 ""
    IfFileExists "$TEMP\${PATH_FILE}" 0 path_fallback
    FileOpen $R3 "$TEMP\${PATH_FILE}" r
    IfErrors path_fallback
    FileRead $R3 $R9
    FileClose $R3
    Goto path_ready

  path_fallback:
    StrCpy $R9 "$PROFILE\Downloads\${LATEST_SETUP_FILE}"

  path_ready:
    IfFileExists "$R9" 0 setup_file_missing
    DetailPrint "安装包已直接保存到：$R9"
    DetailPrint "校验完成，启动安装向导…"
    Return

  setup_file_missing:
    MessageBox MB_OK|MB_ICONSTOP "下载流程已结束，但没有找到安装包文件：$\r$\n$R9"
    Abort
FunctionEnd
