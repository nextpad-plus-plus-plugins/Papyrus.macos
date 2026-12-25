// PapProbe.mm — in-app probe for Papyrus.macos. DO NOT run from the porting
// fork; the orchestrator installs it beside Papyrus and launches the app.
// Self-driving (no AX driver). Log: /tmp/claude-502/cs-probe/pap-probe.log
#import <Cocoa/Cocoa.h>
#include "Scintilla.h"
#include "NppPluginInterfaceMac.h"
#include <cstdio>
#include <cstring>
#include <string>
#include <sys/stat.h>

static NppData g_npp;
static FILE *g_log = nullptr;
static int g_fail = 0;

#define DIR_ "/tmp/claude-502/cs-probe"
#define F_PSC DIR_ "/pap-test.psc"

static const char *kDoc =
    "ScriptName MyQuestScript extends Quest\n"
    "{ Doc comment }\n"
    "; plain comment line\n"
    "int Property MyCount Auto\n"
    "Function DoThing(int value)\n"
    "  string s = \"hello world\"\n"
    "  If value > 0\n"
    "    MyCount = value\n"
    "  EndIf\n"
    "EndFunction\n";

static void P(bool ok, const char *what) {
    if (!ok) g_fail++;
    fprintf(g_log, "[%s] %s\n", ok ? "PASS" : "FAIL", what);
    fflush(g_log);
}
static intptr_t npp(uint32_t msg, uintptr_t w = 0, intptr_t l = 0) {
    return g_npp._sendMessage(g_npp._nppHandle, msg, w, l);
}
static intptr_t sci(uint32_t msg, uintptr_t w = 0, intptr_t l = 0) {
    return g_npp._sendMessage(g_npp._scintillaMainHandle, msg, w, l);
}
static void touch(const char *p) { FILE *f = fopen(p, "w"); if (f) fclose(f); }

static void runStep(int step);
static void next(int step, double delay) {
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(delay * NSEC_PER_SEC)),
                   dispatch_get_main_queue(), ^{ runStep(step); });
}

static intptr_t posOf(const char *needle, int occurrence = 1) {
    std::string t(kDoc);
    size_t pos = 0;
    for (int i = 0; i < occurrence; i++) {
        pos = t.find(needle, i ? pos + 1 : 0);
        if (pos == std::string::npos) return -1;
    }
    return (intptr_t)pos;
}
static intptr_t styleOf(const char *needle, int occurrence = 1) {
    intptr_t p = posOf(needle, occurrence);
    return p < 0 ? -1 : sci(SCI_GETSTYLEAT, (uintptr_t)p);
}

static void runStep(int step) {
    switch (step) {
    case 0: {
        g_log = fopen(DIR_ "/pap-probe.log", "w");
        if (!g_log) return;
        FILE *f = fopen(F_PSC, "w");
        if (f) { fputs(kDoc, f); fclose(f); }
        P(npp(NPPM_DOOPEN, 0, (intptr_t)F_PSC) == 1, "DOOPEN pap-test.psc");
        next(1, 2.5); // give the host time to attach the external lexer + style
        break;
    }
    case 1: {
        // Force full restyle in case only the visible range was lexed lazily.
        sci(SCI_COLOURISE, 0, (uintptr_t)-1);
        next(2, 1.0);
        break;
    }
    case 2: {
        fprintf(g_log, "  lexer id: %ld\n", (long)sci(SCI_GETLEXER));
        P(styleOf("ScriptName") == 4, "'ScriptName' styled Keyword (4)");
        P(styleOf("Doc comment") == 11, "{...} styled CommentDoc (11)");
        P(styleOf("plain comment") == 9, "; line styled Comment (9)");
        P(styleOf("MyCount") == 14, "property name styled Property (14)");
        P(styleOf("DoThing") == 16, "function name styled Function (16)");
        P(styleOf("hello") == 13, "string styled String (13)");
        P(styleOf("If value") == 2, "'If' styled FlowControl (2)");
        intptr_t funcLine = sci(SCI_LINEFROMPOSITION, (uintptr_t)posOf("Function DoThing"));
        intptr_t level = sci(SCI_GETFOLDLEVEL, (uintptr_t)funcLine);
        fprintf(g_log, "  Function line fold level: 0x%lx\n", (long)level);
        P((level & SC_FOLDLEVELHEADERFLAG) != 0, "Function line is a fold header");
        sci(SCI_SETSAVEPOINT);
        npp(NPPM_MENUCOMMAND, 0, 41003 /*IDM_FILE_CLOSE*/);
        next(3, 1.0);
        break;
    }
    case 3: {
        fprintf(g_log, "RESULT: %s\n", g_fail == 0 ? "ALL PASS" : "FAILURES");
        fclose(g_log);
        g_log = nullptr;
        touch(DIR_ "/pap-probe-done");
        break;
    }
    }
}

static void noop(void) {}
static FuncItem g_items[1];

NPP_EXPORT void setInfo(struct NppData d) { g_npp = d; }
NPP_EXPORT const char *getName(void) { return "PapProbe"; }
NPP_EXPORT FuncItem *getFuncsArray(int *count) {
    strncpy(g_items[0]._itemName, "PapProbe noop", sizeof(g_items[0]._itemName) - 1);
    g_items[0]._pFunc = noop;
    *count = 1;
    return g_items;
}
NPP_EXPORT void beNotified(SCNotification *n) {
    if (n && n->nmhdr.code == NPPN_READY) {
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(2.5 * NSEC_PER_SEC)),
                       dispatch_get_main_queue(), ^{ runStep(0); });
    }
}
NPP_EXPORT intptr_t messageProc(uint32_t, uintptr_t, intptr_t) { return 1; }
