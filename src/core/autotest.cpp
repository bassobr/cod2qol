#include "core/autotest.h"
#include "core/console_log.h"
#include "core/engine.h"
#include "core/game_hooks.h"
#include "core/log.h"
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace qol::autotest {
using namespace engine;
namespace {
dvar_t* g_dvar = nullptr;
std::string g_fileRequest;  // from cod2qol/autotest.next (one-shot, deleted on read)
std::vector<std::string> g_lines;
size_t g_pos = 0;
DWORD g_resumeAt = 0;
bool g_loaded = false;

void load(const char* name) {
    g_loaded = true;
    char path[MAX_PATH];
    snprintf(path, sizeof(path), "%s\\autotest\\%s.cfg", log::modDir(), name);
    FILE* f = fopen(path, "r");
    if (!f) { QOL_LOG("autotest: cannot open %s", path); return; }
    char buf[512];
    while (fgets(buf, sizeof(buf), f)) {
        std::string l(buf);
        while (!l.empty() && (l.back() == '\n' || l.back() == '\r' || l.back() == ' ')) l.pop_back();
        size_t start = l.find_first_not_of(" \t");
        if (start == std::string::npos || l[start] == '#') continue;
        g_lines.push_back(l.substr(start));
    }
    fclose(f);
    QOL_LOG("autotest: '%s' loaded, %u lines", name, unsigned(g_lines.size()));
}

void frame() {
    if (!g_dvar) return;
    const char* name = g_fileRequest.empty() ? g_dvar->current.string : g_fileRequest.c_str();
    if (!name || !*name) return;
    if (!g_loaded) {
        load(name);
        console_log::setForced(true);
    }

    DWORD now = GetTickCount();
    while (g_pos < g_lines.size() && int(now - g_resumeAt) >= 0) {
        const std::string& l = g_lines[g_pos++];
        if (l.compare(0, 5, "wait ") == 0) {
            g_resumeAt = now + DWORD(atoi(l.c_str() + 5));
            QOL_LOG("autotest: %s", l.c_str());
            return;
        }
        QOL_LOG("autotest: exec '%s'", l.c_str());
        std::string cmd = l + "\n";
        Cbuf_AddText(cmd.c_str());
    }
}

void cmdOpenMenu() {
    const char* name = Cmd_Argv(1);
    bool ok = *name && UI_OpenMenu(name);
    QOL_LOG("qol_openmenu %s -> %s", name, ok ? "ok" : "not found");
    if (!ok) Com_Printf("qol_openmenu: menu '%s' not found\n", name);
}

void cmdCloseMenu() {
    const char* name = Cmd_Argv(1);
    bool ok = *name && UI_CloseMenu(name);
    QOL_LOG("qol_closemenu %s -> %s", name, ok ? "ok" : "not found");
}

void registerAll() {
    g_dvar = Dvar_RegisterString("qol_autotest", "", DVAR_CODE);
    Cmd_AddCommand("qol_openmenu", cmdOpenMenu);
    Cmd_AddCommand("qol_closemenu", cmdCloseMenu);
}

void readRequestFile() {
    char path[MAX_PATH];
    snprintf(path, sizeof(path), "%s\\autotest.next", log::modDir());
    FILE* f = fopen(path, "r");
    if (!f) return;
    char buf[128] = {};
    if (fgets(buf, sizeof(buf), f)) {
        g_fileRequest = buf;
        while (!g_fileRequest.empty() && strchr("\r\n ", g_fileRequest.back())) g_fileRequest.pop_back();
    }
    fclose(f);
    DeleteFileA(path);
    QOL_LOG("autotest: request file -> '%s'", g_fileRequest.c_str());
}
} // namespace

bool requested() { return !g_fileRequest.empty(); }

void install() {
    readRequestFile();
    game_hooks::onInitDvars(registerAll);
    game_hooks::onFrame(frame);
}
} // namespace qol::autotest
