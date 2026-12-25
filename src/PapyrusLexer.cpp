/*
PapyrusLexer.cpp — macOS port of the Papyrus Script external lexer.

Ported from src/Plugin/Lexer/{Lexer.cpp,SimpleLexerBase.cpp,
LexerDefinition.cpp} of the Papyrus Plugin for Notepad++.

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

macOS subset divergences (see README):
  * No game/import-directory awareness: the Class style (15) is never
    assigned automatically because resolving class names requires the
    Creation Kit's import directories; unknown identifiers stay Default.
  * No hover call tips / class-link hotspots (the compiler-era features).
  * Fold-middle keywords (else/elseif) always produce fold headers (the
    Windows build made that a settings toggle; the upstream default is on).
*/

#include "PapyrusLexer.hpp"

#include "Lexilla.h"
#include "NppPluginInterfaceMac.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <map>

namespace papyrus {

  using Lock = std::lock_guard<std::mutex>;

  namespace {
    std::mutex lexerListMutex;
    std::vector<Lexer*> lexerList;
    const char subStyleBases[] {0};
  }

  Lexer::Lexer()
    : instreWordLists{&wordListOperators, &wordListFlowControl},
      typeWordLists{&wordListTypes, &wordListKeywords, &wordListKeywords2,
                    &wordListFoldOpen, &wordListFoldMiddle, &wordListFoldClose} {
    Lock lock(lexerListMutex);
    lexerList.push_back(this);
  }

  Lexer::~Lexer() {
    Lock lock(lexerListMutex);
    auto iter = std::find(lexerList.begin(), lexerList.end(), this);
    if (iter != lexerList.end()) {
      lexerList.erase(iter);
    }
  }

  void Lexer::assignBufferID(uintptr_t bufferID) {
    Lock lock(lexerListMutex);
    if (!lexerList.empty()) {
      // NPPN_EXTERNALLEXERBUFFER always follows the lexer's instantiation, so
      // only the newest instance can be unassigned; never overwrite one that
      // already has a buffer (the notification can be for another plugin).
      Lexer* pLexer = lexerList.back();
      if (pLexer->bufferID == 0) {
        pLexer->bufferID = bufferID;
      }
    }
  }

  void Lexer::onContentChange(uintptr_t bufferID, Sci_Position line,
                              Sci_Position linesAdded) {
    Lock lock(lexerListMutex);
    for (Lexer* pLexer : lexerList) {
      if (pLexer->bufferID != 0 && pLexer->bufferID == bufferID) {
        pLexer->handleContentChange(line, linesAdded);
      }
    }
  }

  // Ports SimpleLexerBase::WordListSet (instre1/2 → 0,1; type1..7 → 2..8).
  Sci_Position SCI_METHOD Lexer::WordListSet(int n, const char* wl) {
    WordList* wordList = nullptr;
    if (n == 0 || n == 1) {
      if ((size_t)n < instreWordLists.size()) {
        wordList = instreWordLists.at((size_t)n);
      }
    } else if (n < 9) {
      n -= 2;
      if ((size_t)n < typeWordLists.size()) {
        wordList = typeWordLists.at((size_t)n);
      }
    }

    if (wordList != nullptr) {
      WordList newList;
      newList.Set(wl);
      if (newList != *wordList) {
        wordList->Set(wl);
        return 0;
      }
    }
    return -1;
  }

  const char* SCI_METHOD Lexer::GetSubStyleBases() {
    return subStyleBases;
  }

  void SCI_METHOD Lexer::Lex(Sci_PositionU startPos, Sci_Position lengthDoc, int, IDocument* pAccess) {
    Accessor accessor(pAccess, nullptr);
    StyleContext styleContext(startPos, lengthDoc, accessor.StyleAt(startPos - 1), accessor);

    // This state is saved in the line feed character. It can be used to
    // initialize the state of the next line.
    State messageStateLast = static_cast<State>(accessor.StyleAt(startPos - 1));
    for (auto line = accessor.GetLine(startPos); line <= accessor.GetLine(startPos + lengthDoc - 1); ++line) {
      auto tokens = tokenize(accessor, line);
      State messageState = messageStateLast;

      for (auto iterTokens = tokens.begin(); iterTokens != tokens.end(); ++iterTokens) {
        const auto& tokenString = iterTokens->content;

        if (messageState == State::CommentDoc) {
          colorToken(styleContext, *iterTokens, State::CommentDoc);
          if (tokenString == "}") {
            messageState = State::Default;
          }
        } else if (messageState == State::CommentMultiLine) {
          colorToken(styleContext, *iterTokens, State::CommentMultiLine);
          // A multi-line comment ends with "/;" and there can't be spaces in between.
          if (tokenString == ";" && iterTokens != tokens.begin() && std::prev(iterTokens)->content == "/" && iterTokens->startPos == std::prev(iterTokens)->startPos + 1) {
            messageState = State::Default;
          }
        } else if (messageState == State::Comment) {
          colorToken(styleContext, *iterTokens, State::Comment);
        } else if (messageState == State::String) {
          colorToken(styleContext, *iterTokens, State::String);
          if (tokenString == "\"") {
            // This may be an escape for double quote. Check previous tokens.
            int numBackslash = 0;
            auto iterCheck = iterTokens;
            while (iterCheck != tokens.begin()) {
              if ((--iterCheck)->content == "\\") {
                numBackslash++;
              } else {
                break;
              }
            }
            if (numBackslash % 2 == 0) {
              messageState = State::Default;
            }
          }
        } else {
          if (tokenString == "{") {
            colorToken(styleContext, *iterTokens, messageState = State::CommentDoc);
          } else if (tokenString == ";") {
            // A multi-line comment starts with ";/" and there can't be spaces in between.
            if (std::next(iterTokens) != tokens.end() && std::next(iterTokens)->content == "/" && iterTokens->startPos == std::next(iterTokens)->startPos - 1) {
              colorToken(styleContext, *iterTokens, messageState = State::CommentMultiLine);
            } else {
              colorToken(styleContext, *iterTokens, messageState = State::Comment);
            }
          } else if (tokenString == "\"") {
            colorToken(styleContext, *iterTokens, messageState = State::String);
          } else if (iterTokens->tokenType == TokenType::Numeric) {
            colorToken(styleContext, *iterTokens, State::Number);
          } else if (iterTokens->tokenType == TokenType::Identifier) {
            if (!wordListFlowControl.InList(tokenString.c_str()) && isalnum((unsigned char)tokenString.back()) && std::next(iterTokens) != tokens.end() && std::next(iterTokens)->content == "(") {
              // If next token is ( and current token is an identifier but not
              // if/elseif/while, it is a function name.
              colorToken(styleContext, *iterTokens, State::Function);
            } else if (wordListTypes.InList(tokenString.c_str())) {
              colorToken(styleContext, *iterTokens, State::Type);
            } else if (wordListFlowControl.InList(tokenString.c_str())) {
              colorToken(styleContext, *iterTokens, State::FlowControl);
            } else if (wordListKeywords.InList(tokenString.c_str())) {
              // Track property definitions (upstream behavior, minus the
              // compiler-oriented script-name map).
              if (tokenString == "property" && std::next(iterTokens) != tokens.end() && std::next(iterTokens)->content != ";") {
                std::string propertyName = std::next(iterTokens)->content;
                auto iter = std::find_if(propertyLines.begin(), propertyLines.end(),
                  [&](const auto& property) {
                    return property.name == propertyName;
                  }
                );
                if (iter != propertyLines.end()) {
                  if (iter->line < line) {
                    iter = std::find_if(++iter, propertyLines.end(),
                      [&](const auto& property) {
                        return property.name == propertyName && iter->line > line; // Due to line addition
                      }
                    );
                  }
                  if (iter != propertyLines.end() && iter->needRecheck) {
                    iter->line = line;
                    iter->needRecheck = false;
                  }
                } else {
                  PropertyEntry property;
                  property.name = propertyName;
                  property.line = line;
                  propertyLines.push_back(property);
                  propertyNames.insert(propertyName);
                }
              }

              colorToken(styleContext, *iterTokens, State::Keyword);
            } else if (wordListKeywords2.InList(tokenString.c_str())) {
              colorToken(styleContext, *iterTokens, State::Keyword2);
            } else if (wordListOperators.InList(tokenString.c_str())) {
              colorToken(styleContext, *iterTokens, State::Operator);
            } else if (propertyNames.find(tokenString) != propertyNames.end()) {
              colorToken(styleContext, *iterTokens, State::Property);
            } else {
              // macOS subset: no game import directories, so class-name
              // resolution (State::Class) is not available.
              colorToken(styleContext, *iterTokens, State::Default);
            }
          } else if (iterTokens->tokenType == TokenType::Special) {
            if (wordListOperators.InList(iterTokens->content.c_str())) {
              colorToken(styleContext, *iterTokens, State::Operator);
            } else {
              colorToken(styleContext, *iterTokens, State::Default);
            }
          }
        }
      }
      if (messageState == State::Comment || messageState == State::String) {
        messageState = State::Default;
      }
      if (styleContext.ch == '\r') {
        styleContext.Forward();
      }
      if (styleContext.ch == '\n') {
        styleContext.SetState(static_cast<int>(messageState));
        styleContext.Forward();
      }
      messageStateLast = messageState;
    }
    styleContext.Complete();
  }

  void SCI_METHOD Lexer::Fold(Sci_PositionU startPos, Sci_Position lengthDoc, int, IDocument* pAccess) {
    Accessor accessor(pAccess, nullptr);

    int levelPrev = accessor.LevelAt(accessor.GetLine(startPos)) & SC_FOLDLEVELNUMBERMASK;
    for (auto line = accessor.GetLine(startPos); line <= accessor.GetLine(startPos + lengthDoc); ++line) {
      int numFoldOpen = 0;
      int numFoldClose = 0;
      bool hasFoldMiddle = false;
      auto tokens = tokenize(accessor, line);
      for (const Token& token : tokens) {
        if (!isComment(accessor.StyleAt(token.startPos)) && accessor.StyleAt(token.startPos) != static_cast<int>(State::String)) {
          if (wordListFoldOpen.InList(token.content.c_str())) {
            numFoldOpen++;
          } else if (wordListFoldClose.InList(token.content.c_str())) {
            numFoldClose++;
          } else if (wordListFoldMiddle.InList(token.content.c_str())) {
            hasFoldMiddle = true;
          }
        }
      }

      // Skip the lines that have matching start and end keywords.
      int level = levelPrev;
      int levelDelta = numFoldOpen - numFoldClose;
      if (levelDelta > 0) {
        level |= SC_FOLDLEVELHEADERFLAG;
      }
      if (hasFoldMiddle && numFoldOpen == 0 && numFoldClose == 0) {
        level--;
        level |= SC_FOLDLEVELHEADERFLAG;
      }
      accessor.SetLevel(line, level);
      levelPrev += levelDelta;
    }
  }

  // Private methods
  //

  std::vector<Lexer::Token> Lexer::tokenize(Accessor& accessor, Sci_Position line) const {
    std::vector<Token> tokens;
    TokenType previousTokenType = TokenType::Special;
    auto index = accessor.LineStart(line);
    auto indexNext = index;
    int ch = getNextChar(accessor, index, indexNext);
    while (index < accessor.LineEnd(line)) {
      if (ch == '\r' || ch == '\n') {
        break;
      }

      bool processed = false;
      if (ch <= 255) {
        if (std::isblank(ch)) {
          ch = getNextChar(accessor, index, indexNext);
          processed = true;
        } else if (std::isalpha(ch) || ch == '_') {
          Token token;
          token.tokenType = TokenType::Identifier;
          token.startPos = index;
          while (ch <= 255 && (std::isalnum(ch) || ch == '_' || ch == ':')) {
            token.content.push_back((char)std::tolower(ch)); // Papyrus script is case insensitive
            ch = getNextChar(accessor, index, indexNext);
          }
          tokens.push_back(token);
          previousTokenType = token.tokenType;
          processed = true;
        } else if (std::isdigit(ch) || (ch == '-' && previousTokenType == TokenType::Special)) {
          // For a minus sign to be treated as leading minus sign rather than
          // minus operator, previous token cannot be an identifier or a number
          Token token;
          token.tokenType = TokenType::Numeric;
          token.startPos = index;
          bool hasDigit = false;
          while (ch <= 255
            && (std::isdigit(ch)
              || (ch == '-' && index == token.startPos) // leading minus sign
              || (ch == '.' && hasDigit) // decimal point after at least a digit
              || ((ch == 'x' || ch == 'X') && index == token.startPos + 1 && token.content.front() == '0') // 0x
              || (std::isxdigit(ch) && token.content.size() > 1 && std::tolower((unsigned char)token.content.at(1)) == 'x'))) { // hex value after 0x
            token.content.push_back((char)std::tolower(ch));
            if (!hasDigit && std::isdigit(ch)) {
              hasDigit = true;
            }
            ch = getNextChar(accessor, index, indexNext);
          }

          // In the case when the token is a single '-', it's not numeric.
          if (token.content.front() == '-' && token.content.size() == 1) {
            token.tokenType = TokenType::Special;
          }
          tokens.push_back(token);
          previousTokenType = token.tokenType;
          processed = true;
        }
      }

      if (!processed) {
        Token token;
        token.tokenType = TokenType::Special;
        token.startPos = index;
        token.content.push_back((char)ch);
        tokens.push_back(token);
        previousTokenType = token.tokenType;
        ch = getNextChar(accessor, index, indexNext);
      }
    }
    return tokens;
  }

  void Lexer::colorToken(StyleContext& styleContext, Token token, State state) const {
    if (styleContext.currentPos < (Sci_PositionU)token.startPos) {
      // White spaces
      styleContext.SetState(static_cast<int>(State::Default));
      styleContext.Forward(token.startPos - styleContext.currentPos);
    }

    styleContext.SetState(static_cast<int>(state));
    styleContext.Forward(token.content.length());
  }

  int Lexer::getNextChar(Accessor& accessor, Sci_Position& index, Sci_Position& indexNext) const {
    index = indexNext;
    if (accessor.Encoding() != EncodingType::eightBit) {
      Sci_Position length {};
      int ch = accessor.MultiByteAccess()->GetCharacterAndWidth(index, &length);
      indexNext = index + length;
      return ch;
    } else {
      indexNext = index + 1;
      return accessor.SafeGetCharAt(index);
    }
  }

  // Ports Lexer::handleContentChange (property cache maintenance).
  void Lexer::handleContentChange(Sci_Position line, Sci_Position linesAdded) {
    for (auto iter = propertyLines.begin(); iter != propertyLines.end();) {
      if (iter->line >= line) {
        // If property is within the # of lines deleted, or is on the line when
        // changes were made, delete the property. (Lex re-adds it if still there.)
        if ((linesAdded < 0 && iter->line <= line - linesAdded) || (linesAdded == 0 && iter->line == line)) {
          propertyNames.erase(iter->name);
          iter = propertyLines.erase(iter);
          continue;
        }

        if (iter->line == line) {
          iter->needRecheck = true;
        }

        iter->line += linesAdded;
      }
      ++iter;
    }
  }

  // External lexer exports (LexerDefinition.cpp parity)
  //

  extern "C" NPP_EXPORT int SCI_METHOD GetLexerCount() {
    return 1;
  }

  extern "C" NPP_EXPORT void SCI_METHOD GetLexerName(unsigned int index, char* name, int buflength) {
    if (index == 0 && name && buflength > 0) {
      strncpy(name, Lexer::name(), (size_t)buflength - 1);
      name[buflength - 1] = '\0';
    }
  }

  extern "C" NPP_EXPORT LexerFactoryFunction SCI_METHOD GetLexerFactory(unsigned int index) {
    return (index == 0) ? Lexer::factory : nullptr;
  }

  extern "C" NPP_EXPORT Scintilla::ILexer5* SCI_METHOD CreateLexer(const char* name) {
    if (name && strcmp(name, Lexer::name()) == 0) {
      return static_cast<Scintilla::ILexer5*>(Lexer::factory());
    }
    return nullptr;
  }

} // namespace papyrus
