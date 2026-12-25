/*
PapyrusLexer.hpp — macOS port of the Papyrus Script external lexer.

This file is part of Papyrus Plugin for Nextpad++ (macOS port of the
Papyrus Plugin for Notepad++).

Copyright (C) 2016 - 2017 Tschilkroete <tschilkroete@gmail.com> (original author)
Copyright (C) 2021 blu3mania <blu3mania@hotmail.com>
macOS port (C) 2026, lexer subset.

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/
#pragma once

#include <cassert>
#include <cstdint>
#include <cstring>
#include <string>

#include "ILexer.h"
#include "Scintilla.h"

// Lexilla headers rely on this ordering (they don't self-include).
#include "LexAccessor.h"
#include "Accessor.h"
#include "StyleContext.h"
#include "WordList.h"

#include <list>
#include <mutex>
#include <set>
#include <string>
#include <vector>

namespace papyrus {

  using namespace Lexilla;
  using namespace Scintilla;

  using ILexer = ILexer5;

  constexpr char LEXER_NAME[] = "Papyrus Script";
  // Start at a big number to avoid potential conflict with other lexers
  constexpr int SCLEX_PAPYRUS_SCRIPT = 18000;

  class Lexer : public ILexer {
    public:
      Lexer();
      virtual ~Lexer();

      inline static char* name() { return const_cast<char*>(LEXER_NAME); }
      inline static ILexer* factory() { return new Lexer(); }

      // NPPN_EXTERNALLEXERBUFFER: the host tells us which buffer the newest
      // lexer instance belongs to (used to route SCN_MODIFIED line updates).
      static void assignBufferID(uintptr_t bufferID);

      // SCN_MODIFIED routing from the plugin shell: keep the property-line
      // cache of the matching lexer instance in sync (upstream did this via
      // its internal change-event bus).
      static void onContentChange(uintptr_t bufferID, Sci_Position line,
                                  Sci_Position linesAdded);

      // ILexer4 interface
      int SCI_METHOD Version() const override { return lvRelease5; }
      void SCI_METHOD Release() override { delete this; }
      const char* SCI_METHOD PropertyNames() override { return ""; }
      int SCI_METHOD PropertyType(const char*) override { return 0; }
      const char* SCI_METHOD DescribeProperty(const char*) override { return ""; }
      Sci_Position SCI_METHOD PropertySet(const char*, const char*) override { return -1; }
      const char* SCI_METHOD DescribeWordListSets() override { return ""; }
      Sci_Position SCI_METHOD WordListSet(int n, const char* wl) override;
      void SCI_METHOD Lex(Sci_PositionU startPos, Sci_Position lengthDoc, int initStyle, IDocument* pAccess) override;
      void SCI_METHOD Fold(Sci_PositionU startPos, Sci_Position lengthDoc, int initStyle, IDocument* pAccess) override;
      void* SCI_METHOD PrivateCall(int, void*) override { return nullptr; }
      int SCI_METHOD LineEndTypesSupported() override { return SC_LINE_END_TYPE_DEFAULT; }
      int SCI_METHOD AllocateSubStyles(int, int) override { return -1; }
      int SCI_METHOD SubStylesStart(int) override { return -1; }
      int SCI_METHOD SubStylesLength(int) override { return 0; }
      int SCI_METHOD StyleFromSubStyle(int subStyle) override { return subStyle; }
      int SCI_METHOD PrimaryStyleFromStyle(int style) override { return style; }
      void SCI_METHOD FreeSubStyles() override {}
      void SCI_METHOD SetIdentifiers(int, const char*) override {}
      int SCI_METHOD DistanceToSecondaryStyles() override { return 0; }
      const char* SCI_METHOD GetSubStyleBases() override;
      int SCI_METHOD NamedStyles() override { return 0; }
      const char* SCI_METHOD NameOfStyle(int) override { return ""; }
      const char* SCI_METHOD TagsOfStyle(int) override { return ""; }
      const char* SCI_METHOD DescriptionOfStyle(int) override { return ""; }

      // ILexer5 methods
      const char* SCI_METHOD GetName() override { return LEXER_NAME; }
      int SCI_METHOD GetIdentifier() override { return SCLEX_PAPYRUS_SCRIPT; }
      const char* SCI_METHOD PropertyGet(const char*) override { return ""; }

      // Style states — IDs must match resources/Papyrus.xml.
      enum class State {
        Default,
        Operator,
        FlowControl,
        Type,
        Keyword,
        Keyword2,
        FoldOpen,
        FoldMiddle,
        FoldClose,
        Comment,
        CommentMultiLine,
        CommentDoc,
        Number,
        String,
        Property,
        Class,
        Function
      };

      inline static bool isComment(int style) {
        State s = static_cast<State>(style);
        return s == State::Comment || s == State::CommentMultiLine || s == State::CommentDoc;
      }

    private:
      struct PropertyEntry {
        std::string name;
        Sci_Position line;
        bool needRecheck {false};
      };

      enum class TokenType {
        Identifier,
        Numeric,
        Special
      };

      struct Token {
        std::string content;
        TokenType tokenType;
        Sci_Position startPos;
      };

      std::vector<Token> tokenize(Accessor& accessor, Sci_Position line) const;
      void colorToken(StyleContext& styleContext, Token token, State state) const;
      int getNextChar(Accessor& accessor, Sci_Position& index, Sci_Position& indexNext) const;
      void handleContentChange(Sci_Position line, Sci_Position linesAdded);

      // Word lists for different token groups (filled by the host from the
      // Config XML's instre1/instre2/type1..type6 keyword classes).
      WordList wordListOperators;   // instre1
      WordList wordListFlowControl; // instre2
      WordList wordListTypes;       // type1
      WordList wordListKeywords;    // type2
      WordList wordListKeywords2;   // type3
      WordList wordListFoldOpen;    // type4
      WordList wordListFoldMiddle;  // type5
      WordList wordListFoldClose;   // type6

      const std::vector<WordList*> instreWordLists;
      const std::vector<WordList*> typeWordLists;

      // Property definitions found in this document.
      std::list<PropertyEntry> propertyLines;
      std::set<std::string> propertyNames;

      // Buffer this lexer instance styles (0 until the host tells us).
      uintptr_t bufferID {0};
  };

} // namespace papyrus
