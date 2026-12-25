// Papyrus.mm — plugin shell for the Papyrus Script external lexer, macOS.
// Original Windows plugin: Papyrus Plugin for Notepad++, GPL-3,
// Copyright (C) 2016 Tschilkroete, (C) 2021 blu3mania.
// https://github.com/blu3mania/npp-papyrus
//
// The lexer is registered by the HOST: Nextpad++ 1.1.5's
// NppExternalLexerManager probes this dylib for GetLexerCount / GetLexerName /
// CreateLexer and reads plugins/Config/Papyrus.xml (shipped as the install
// zip's top-level Config/ entry). Hosts before 1.1.5 have no external-lexer
// support and refuse lexer plugins — catalog npp-min 1.1.5, no degraded mode.
//
// macOS v1.0.0 scope: the LEXER subset (styling + folding + property
// tracking). The compiler pipeline (PapyrusCompiler.exe), error list panel,
// inline error indicators, class-link hotspots and hover call tips are
// Windows/Creation-Kit-bound and are NOT ported — see README.

#include "NppPluginInterfaceMac.h"
#include "Scintilla.h"
#import <Cocoa/Cocoa.h>

#include <dlfcn.h>
#include <string>
#include <sys/stat.h>

#include "PapyrusLexer.hpp"

const int nbFunc = 1;
FuncItem funcItem[nbFunc];
NppData nppData;

static const char *PLUGIN_NAME = "Papyrus";

static void showAbout()
{
    @autoreleasepool {
        NSAlert *a = [[NSAlert alloc] init];
        a.alertStyle = NSAlertStyleInformational;
        a.messageText = @"Papyrus Script";
        a.informativeText =
            @"Papyrus v1.0.0 (macOS)\n\n"
            @"Syntax highlighting, folding and property recognition for "
            @"Papyrus Script (.psc), the scripting language of Bethesda's "
            @"Creation Engine games, as a real external lexer.\n\n"
            @"Styles are configured in Settings → Style Configurator → "
            @"Papyrus Script; the keyword lists live in "
            @"plugins/Config/Papyrus.xml.\n\n"
            @"The Windows plugin's compiler integration (PapyrusCompiler.exe, "
            @"error list, class links) is Creation-Kit-bound and not part of "
            @"this port.\n\n"
            @"Requires Nextpad++ 1.1.5 or newer.\n"
            @"Original plugin by Tschilkroete and blu3mania (GPL-3).\n"
            @"https://github.com/blu3mania/npp-papyrus";
        [a addButtonWithTitle:@"OK"];
        [a runModal];
    }
}

// Safety net for hand installs: if plugins/Config/Papyrus.xml is missing,
// copy the bundled one there so the NEXT launch registers the lexer. Never
// overwrite — the host writes the user's Style Configurator edits into it.
static void ensureConfigXml()
{
    char configPath[2048] = {0};
    nppData._sendMessage(nppData._nppHandle, NPPM_GETPLUGINSCONFIGDIR,
                         (uintptr_t)sizeof(configPath), (intptr_t)configPath);
    if (!configPath[0])
        return;
    std::string dest = std::string(configPath) + "/Papyrus.xml";
    struct stat st {};
    if (stat(dest.c_str(), &st) == 0)
        return;
    Dl_info info;
    if (!dladdr((const void *)&PLUGIN_NAME, &info) || !info.dli_fname)
        return;
    std::string src(info.dli_fname);
    size_t slash = src.find_last_of('/');
    if (slash == std::string::npos)
        return;
    src.resize(slash);
    src += "/resources/Papyrus.xml";
    @autoreleasepool {
        [[NSFileManager defaultManager]
            copyItemAtPath:[NSString stringWithUTF8String:src.c_str()]
                    toPath:[NSString stringWithUTF8String:dest.c_str()]
                     error:nil];
    }
}

extern "C" NPP_EXPORT void setInfo(NppData notpadPlusData)
{
    nppData = notpadPlusData;
    memset(funcItem, 0, sizeof(funcItem));
    strncpy(funcItem[0]._itemName, "About Papyrus...", NPP_MENU_ITEM_SIZE - 1);
    funcItem[0]._pFunc = showAbout;
    ensureConfigXml();
}

extern "C" NPP_EXPORT const char *getName()
{
    return PLUGIN_NAME;
}

extern "C" NPP_EXPORT FuncItem *getFuncsArray(int *nbF)
{
    *nbF = nbFunc;
    return funcItem;
}

extern "C" NPP_EXPORT void beNotified(SCNotification *notifyCode)
{
    if (!notifyCode)
        return;
    switch (notifyCode->nmhdr.code)
    {
        case NPPN_EXTERNALLEXERBUFFER:
            // The host tells us which buffer the lexer it just created is
            // for; route it so SCN_MODIFIED updates reach the right instance.
            papyrus::Lexer::assignBufferID((uintptr_t)notifyCode->nmhdr.idFrom);
            break;

        case SCN_MODIFIED:
            if (notifyCode->modificationType & (SC_MOD_INSERTTEXT | SC_MOD_DELETETEXT))
            {
                uintptr_t buf = (uintptr_t)nppData._sendMessage(
                    nppData._nppHandle, NPPM_GETCURRENTBUFFERID, 0, 0);
                int which = -1;
                nppData._sendMessage(nppData._nppHandle, NPPM_GETCURRENTSCINTILLA, 0, (intptr_t)&which);
                if (which != -1)
                {
                    NppHandle h = (which == 0) ? nppData._scintillaMainHandle
                                               : nppData._scintillaSecondHandle;
                    Sci_Position line = (Sci_Position)nppData._sendMessage(
                        h, SCI_LINEFROMPOSITION, (uintptr_t)notifyCode->position, 0);
                    papyrus::Lexer::onContentChange(buf, line, notifyCode->linesAdded);
                }
            }
            break;

        case NPPN_DARKMODECHANGED:
        case NPPN_BUFFERACTIVATED:
        case NPPN_WORDSTYLESUPDATED:
        {
            // The host may have reset styles; restyle the visible document.
            int which = -1;
            nppData._sendMessage(nppData._nppHandle, NPPM_GETCURRENTSCINTILLA, 0, (intptr_t)&which);
            if (which != -1)
            {
                NppHandle curScintilla =
                    (which == 0) ? nppData._scintillaMainHandle : nppData._scintillaSecondHandle;
                nppData._sendMessage(curScintilla, SCI_COLOURISE, 0, -1);
            }
            break;
        }
        default:
            return;
    }
}

extern "C" NPP_EXPORT intptr_t messageProc(uint32_t, uintptr_t, intptr_t)
{
    return 1;
}
