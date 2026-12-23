// 真实起播对照：GBK 直传 vs UTF-8 传 libVLC，静音、无窗口、--no-video，3 秒后读状态/时长。
#include <windows.h>
#include <cstdio>
#include <string>

typedef void* vlc_inst; typedef void* vlc_media; typedef void* vlc_player;
typedef vlc_inst (*PFN_new)(int, const char* const*);
typedef void    (*PFN_rel)(vlc_inst);
typedef const char* (*PFN_ver)(void);
typedef vlc_media (*PFN_mp)(vlc_inst, const char*);
typedef void    (*PFN_mrel)(vlc_media);
typedef vlc_player (*PFN_pnew)(vlc_inst);
typedef void    (*PFN_prel)(vlc_player);
typedef void    (*PFN_setmedia)(vlc_player, vlc_media);
typedef int     (*PFN_play)(vlc_player);
typedef void    (*PFN_stop)(vlc_player);
typedef int     (*PFN_state)(vlc_player);
typedef long long (*PFN_plen)(vlc_player);
typedef long long (*PFN_ptime)(vlc_player);
typedef int     (*PFN_mute)(vlc_player, int);

static std::string wide_to(const wchar_t* w, UINT cp) {
    int n = WideCharToMultiByte(cp, 0, w, -1, NULL, 0, NULL, NULL);
    if (n <= 1) return std::string();
    std::string s(n - 1, '\0');
    WideCharToMultiByte(cp, 0, w, -1, &s[0], n, NULL, NULL);
    return s;
}

static const char* stname(int s) {
    switch(s){case 0:return "idle";case 1:return "opening";case 2:return "buffering";
    case 3:return "playing";case 4:return "paused";case 5:return "stopped";case 6:return "ended";
    case 7:return "error";default:return "?";}
}

int main() {
    const wchar_t* wpath = L"C:\\Users\\18065\\AppData\\Local\\LanChat\\\u6536\u5230\u7684\u6587\u4ef6\\1.mp4";
    std::string dir = "C:\\Users\\18065\\AppData\\Local\\LanChat\\vlc";
    SetEnvironmentVariableA("VLC_PLUGIN_PATH", (dir + "\\plugins").c_str());
    HMODULE m = LoadLibraryExA((dir + "\\libvlc.dll").c_str(), NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!m) { printf("LoadLibrary fail %lu\n", GetLastError()); return 2; }
    PFN_new vlc_new=(PFN_new)GetProcAddress(m,"libvlc_new");
    PFN_rel vlc_rel=(PFN_rel)GetProcAddress(m,"libvlc_release");
    PFN_ver vlc_ver=(PFN_ver)GetProcAddress(m,"libvlc_get_version");
    PFN_mp mp=(PFN_mp)GetProcAddress(m,"libvlc_media_new_path");
    PFN_mrel mrel=(PFN_mrel)GetProcAddress(m,"libvlc_media_release");
    PFN_pnew pnew=(PFN_pnew)GetProcAddress(m,"libvlc_media_player_new");
    PFN_prel prel=(PFN_prel)GetProcAddress(m,"libvlc_media_player_release");
    PFN_setmedia setmedia=(PFN_setmedia)GetProcAddress(m,"libvlc_media_player_set_media");
    PFN_play play=(PFN_play)GetProcAddress(m,"libvlc_media_player_play");
    PFN_stop stop=(PFN_stop)GetProcAddress(m,"libvlc_media_player_stop");
    PFN_state state=(PFN_state)GetProcAddress(m,"libvlc_media_player_get_state");
    PFN_plen plen=(PFN_plen)GetProcAddress(m,"libvlc_media_player_get_length");
    PFN_ptime ptime=(PFN_ptime)GetProcAddress(m,"libvlc_media_player_get_time");
    PFN_mute mute=(PFN_mute)GetProcAddress(m,"libvlc_audio_set_mute");
    printf("VLC %s\n", vlc_ver?vlc_ver():"?");
    const char* args[] = { "--no-video-title-show","--no-osd","--no-spu","--no-video" };
    vlc_inst inst = vlc_new(4, args);
    if (!inst) { printf("vlc_new fail\n"); return 3; }

    std::string gbk = wide_to(wpath, CP_ACP);
    std::string u8  = wide_to(wpath, CP_UTF8);
    const char* tags[2] = { "GBK ", "UTF8" };
    const std::string* ps[2] = { &gbk, &u8 };
    for (int i=0;i<2;i++) {
        vlc_media md = mp(inst, ps[i]->c_str());
        if (!md) { printf("[%s] media=NULL\n", tags[i]); continue; }
        vlc_player p = pnew(inst);
        setmedia(p, md);
        if (mute) mute(p, 1);
        int rc = play(p);
        Sleep(3000);
        printf("[%s] play_rc=%d state=%s(%d) length=%lldms time=%lldms\n",
               tags[i], rc, stname(state(p)), state(p), plen(p), ptime(p));
        stop(p); Sleep(300);
        prel(p); mrel(md);
    }
    vlc_rel(inst);
    return 0;
}
