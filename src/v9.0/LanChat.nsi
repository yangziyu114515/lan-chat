Unicode true
!include "MUI2.nsh"
!include "FileFunc.nsh"

!define PRODUCT_NAME      "LAN CHAT"
!define PRODUCT_VERSION   "9.0.0"
!define PRODUCT_PUBLISHER "杨子"
!define PRODUCT_WEB       "https://github.com/yangziyu114515/lan-chat"
!define APP_DIR           "LanChat"
!define EXE_CLIENT        "client_v9.0.0.exe"
!define EXE_SERVER        "server_v9.0.0.exe"
!define UNINST_KEY        "Software\Microsoft\Windows\CurrentVersion\Uninstall\LanChat"

Name "${PRODUCT_NAME} ${PRODUCT_VERSION}"
OutFile "..\dist\LanChat_v9.0.0_setup.exe"
InstallDir "$LOCALAPPDATA\${APP_DIR}"
InstallDirRegKey HKCU "Software\${APP_DIR}" "InstallDir"
RequestExecutionLevel user
SetCompressor /SOLID lzma
SetCompressorDictSize 32
ShowInstDetails show
ShowUninstDetails show

VIProductVersion "9.0.0.0"
VIAddVersionKey /LANG=2052 "ProductName"     "${PRODUCT_NAME}"
VIAddVersionKey /LANG=2052 "FileDescription" "${PRODUCT_NAME} 安装程序"
VIAddVersionKey /LANG=2052 "FileVersion"     "${PRODUCT_VERSION}"
VIAddVersionKey /LANG=2052 "ProductVersion"  "${PRODUCT_VERSION}"
VIAddVersionKey /LANG=2052 "CompanyName"     "${PRODUCT_PUBLISHER}"
VIAddVersionKey /LANG=2052 "LegalCopyright"  "Copyright (c) 2026 ${PRODUCT_PUBLISHER}"

!define MUI_ABORTWARNING
!define MUI_ICON   "..\resources\lanchat.ico"
!define MUI_UNICON "..\resources\lanchat.ico"

; 组件页右侧描述框的默认内容（MUI 原生只在鼠标悬停组件名时刷新单项描述，
; 这里把默认区改成四个组件的总览，避免点击/键盘选中时右侧一直是占位提示）
!define MUI_COMPONENTSPAGE_TEXT_DESCRIPTION_INFO "客户端（必需）：局域网聊天、AI 助手、语音消息、游戏空间（狼人杀/剧本杀/谁是卧底），必装。$\r$\n服务端（可选）：中转服务器程序，仅在自己搭建联机服务器时安装。$\r$\n客户端快捷方式：在开始菜单和桌面创建客户端图标。$\r$\n服务端快捷方式：在开始菜单和桌面创建服务端图标。$\r$\n$\r$\n将鼠标移到左侧组件名称上，可查看该组件的详细说明。"

!define MUI_WELCOMEPAGE_TEXT "欢迎使用 LAN CHAT ${PRODUCT_VERSION} 安装向导。$\r$\n$\r$\n本程序将安装局域网聊天客户端，并可选择安装中转服务器与桌面快捷方式。$\r$\n作者：杨子$\r$\n$\r$\n点击「下一步(N)」继续，或点击「取消(C)」退出安装。"

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "..\LICENSE.txt"
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_RUN "$INSTDIR\${EXE_CLIENT}"
!define MUI_FINISHPAGE_RUN_TEXT "立即启动 LAN CHAT 客户端"
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "SimpChinese"

LangString DESC_SEC_CLIENT       ${LANG_SIMPCHINESE} "聊天客户端：局域网互通、AI 助手、语音消息、游戏空间（狼人杀/剧本杀/谁是卧底）。必装。"
LangString DESC_SEC_SERVER        ${LANG_SIMPCHINESE} "中转服务器程序。只有需要自己搭建联机服务器时才安装，普通用户无需安装。"
LangString DESC_SEC_LINK_CLIENT   ${LANG_SIMPCHINESE} "在开始菜单和桌面创建客户端快捷方式，方便启动 LAN CHAT。"
LangString DESC_SEC_LINK_SERVER   ${LANG_SIMPCHINESE} "在开始菜单和桌面创建服务端快捷方式，方便启动中转服务器。"

Section "客户端（必需）" SEC_CLIENT
    SectionIn RO
    SetOutPath "$INSTDIR"
    SetOverwrite on
    File "..\dist\${EXE_CLIENT}"
    File "..\README.txt"
    WriteRegStr HKCU "Software\${APP_DIR}" "InstallDir" "$INSTDIR"
SectionEnd

Section "服务端（可选）" SEC_SERVER
    SetOutPath "$INSTDIR"
    SetOverwrite on
    File "..\dist\${EXE_SERVER}"
SectionEnd

Section "客户端快捷方式" SEC_LINK_CLIENT
    CreateDirectory "$SMPROGRAMS\LAN CHAT"
    CreateShortCut "$SMPROGRAMS\LAN CHAT\LAN CHAT 客户端.lnk" "$INSTDIR\${EXE_CLIENT}" "" "$INSTDIR\${EXE_CLIENT}" 0
    CreateShortCut "$DESKTOP\LAN CHAT 客户端.lnk" "$INSTDIR\${EXE_CLIENT}" "" "$INSTDIR\${EXE_CLIENT}" 0
SectionEnd

Section "服务端快捷方式" SEC_LINK_SERVER
    ; 服务端程序未安装时不创建指向不存在文件的无效快捷方式
    IfFileExists "$INSTDIR\${EXE_SERVER}" server_link_ok 0
    Goto server_link_done
  server_link_ok:
    CreateDirectory "$SMPROGRAMS\LAN CHAT"
    CreateShortCut "$SMPROGRAMS\LAN CHAT\LAN CHAT 服务端.lnk" "$INSTDIR\${EXE_SERVER}" "" "$INSTDIR\${EXE_SERVER}" 0
    CreateShortCut "$DESKTOP\LAN CHAT 服务端.lnk" "$INSTDIR\${EXE_SERVER}" "" "$INSTDIR\${EXE_SERVER}" 0
  server_link_done:
SectionEnd

Section -Post
    WriteUninstaller "$INSTDIR\uninst.exe"
    CreateDirectory "$SMPROGRAMS\LAN CHAT"
    CreateShortCut "$SMPROGRAMS\LAN CHAT\卸载 LAN CHAT.lnk" "$INSTDIR\uninst.exe"
    WriteRegStr   HKCU "${UNINST_KEY}" "DisplayName"     "${PRODUCT_NAME} ${PRODUCT_VERSION}"
    WriteRegStr   HKCU "${UNINST_KEY}" "DisplayVersion"  "${PRODUCT_VERSION}"
    WriteRegStr   HKCU "${UNINST_KEY}" "Publisher"       "${PRODUCT_PUBLISHER}"
    WriteRegStr   HKCU "${UNINST_KEY}" "URLInfoAbout"    "${PRODUCT_WEB}"
    WriteRegStr   HKCU "${UNINST_KEY}" "DisplayIcon"     "$INSTDIR\${EXE_CLIENT}"
    WriteRegStr   HKCU "${UNINST_KEY}" "InstallLocation" "$INSTDIR"
    WriteRegStr   HKCU "${UNINST_KEY}" "UninstallString" '"$INSTDIR\uninst.exe"'
    WriteRegStr   HKCU "${UNINST_KEY}" "QuietUninstallString" '"$INSTDIR\uninst.exe" /S'
    WriteRegDWORD HKCU "${UNINST_KEY}" "NoModify" 1
    WriteRegDWORD HKCU "${UNINST_KEY}" "NoRepair" 1
    ${GetSize} "$INSTDIR" "/S=0K" $0 $1 $2
    IntFmt $0 "0x%08X" $0
    WriteRegDWORD HKCU "${UNINST_KEY}" "EstimatedSize" "$0"
SectionEnd

!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
    !insertmacro MUI_DESCRIPTION_TEXT ${SEC_CLIENT}       $(DESC_SEC_CLIENT)
    !insertmacro MUI_DESCRIPTION_TEXT ${SEC_SERVER}        $(DESC_SEC_SERVER)
    !insertmacro MUI_DESCRIPTION_TEXT ${SEC_LINK_CLIENT}   $(DESC_SEC_LINK_CLIENT)
    !insertmacro MUI_DESCRIPTION_TEXT ${SEC_LINK_SERVER}   $(DESC_SEC_LINK_SERVER)
!insertmacro MUI_FUNCTION_DESCRIPTION_END

Function .onInit
    SetShellVarContext current
FunctionEnd

Section "Uninstall"
    SetShellVarContext current
    Delete "$INSTDIR\${EXE_CLIENT}"
    Delete "$INSTDIR\${EXE_SERVER}"
    Delete "$INSTDIR\README.txt"
    Delete "$INSTDIR\client_config.ini"
    Delete "$INSTDIR\uninst.exe"

    Delete "$SMPROGRAMS\LAN CHAT\LAN CHAT 客户端.lnk"
    Delete "$SMPROGRAMS\LAN CHAT\LAN CHAT 服务端.lnk"
    Delete "$SMPROGRAMS\LAN CHAT\卸载 LAN CHAT.lnk"
    RMDir  "$SMPROGRAMS\LAN CHAT"
    Delete "$DESKTOP\LAN CHAT 客户端.lnk"
    Delete "$DESKTOP\LAN CHAT 服务端.lnk"
    Delete "$DESKTOP\LAN CHAT.lnk"

    DeleteRegKey HKCU "${UNINST_KEY}"
    DeleteRegKey HKCU "Software\${APP_DIR}"
    RMDir "$INSTDIR"
SectionEnd
