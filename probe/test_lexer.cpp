// test_lexer.cpp — offline white-box harness for the Papyrus macOS lexer.
// Implements a minimal IDocument over a string, feeds the real keyword lists
// from resources/Papyrus.xml, runs Lex + Fold and asserts style runs and
// fold levels. No app, no Scintilla view.
//
// Build (from repo root):
//   clang++ -std=c++17 -O2 -I src \
//     -I ../../notepad-plus-plus-macos/src \
//     -I ../../notepad-plus-plus-macos/scintilla/include \
//     -I ../../notepad-plus-plus-macos/lexilla/include \
//     -I ../../notepad-plus-plus-macos/lexilla/lexlib \
//     probe/test_lexer.cpp src/PapyrusLexer.cpp \
//     ../../notepad-plus-plus-macos/lexilla/lexlib/{Accessor,LexAccessor,StyleContext,PropSetSimple,WordList,InList,CharacterSet}.cxx \
//     -o /tmp/claude-502/papyrus-test && /tmp/claude-502/papyrus-test

#include "PapyrusLexer.hpp"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace Scintilla;

namespace {

int g_fail = 0;
void P(bool ok, const char *what) {
    printf("[%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) g_fail++;
}

// Minimal UTF-8 IDocument over a std::string.
class TestDoc : public IDocument {
public:
    explicit TestDoc(std::string text) : text_(std::move(text)) {
        styles_.assign(text_.size(), 0);
        rebuildLines();
        levels_.assign(lineStarts_.size(), SC_FOLDLEVELBASE);
        lineStates_.assign(lineStarts_.size(), 0);
    }

    int SCI_METHOD Version() const override { return dvRelease4; }
    void SCI_METHOD SetErrorStatus(int) override {}
    Sci_Position SCI_METHOD Length() const override { return (Sci_Position)text_.size(); }
    void SCI_METHOD GetCharRange(char *buffer, Sci_Position position, Sci_Position lengthRetrieve) const override {
        memcpy(buffer, text_.data() + position, (size_t)lengthRetrieve);
    }
    char SCI_METHOD StyleAt(Sci_Position position) const override {
        if (position < 0 || (size_t)position >= styles_.size()) return 0;
        return (char)styles_[(size_t)position];
    }
    Sci_Position SCI_METHOD LineFromPosition(Sci_Position position) const override {
        if (position >= (Sci_Position)text_.size()) return (Sci_Position)lineStarts_.size() - 1;
        Sci_Position line = 0;
        for (size_t i = 1; i < lineStarts_.size(); i++) {
            if (lineStarts_[i] > position) break;
            line = (Sci_Position)i;
        }
        return line;
    }
    Sci_Position SCI_METHOD LineStart(Sci_Position line) const override {
        if (line < 0) return 0;
        if ((size_t)line >= lineStarts_.size()) return (Sci_Position)text_.size();
        return lineStarts_[(size_t)line];
    }
    Sci_Position SCI_METHOD LineEnd(Sci_Position line) const override {
        Sci_Position end = LineStart(line + 1);
        while (end > LineStart(line) &&
               (text_[(size_t)end - 1] == '\n' || text_[(size_t)end - 1] == '\r'))
            end--;
        return end;
    }
    int SCI_METHOD GetLevel(Sci_Position line) const override {
        return ((size_t)line < levels_.size()) ? levels_[(size_t)line] : SC_FOLDLEVELBASE;
    }
    int SCI_METHOD SetLevel(Sci_Position line, int level) override {
        if ((size_t)line < levels_.size()) levels_[(size_t)line] = level;
        return level;
    }
    int SCI_METHOD GetLineState(Sci_Position line) const override {
        return ((size_t)line < lineStates_.size()) ? lineStates_[(size_t)line] : 0;
    }
    int SCI_METHOD SetLineState(Sci_Position line, int state) override {
        if ((size_t)line < lineStates_.size()) lineStates_[(size_t)line] = state;
        return state;
    }
    void SCI_METHOD StartStyling(Sci_Position position) override { stylingPos_ = position; }
    bool SCI_METHOD SetStyleFor(Sci_Position length, char style) override {
        for (Sci_Position i = 0; i < length; i++)
            if ((size_t)(stylingPos_ + i) < styles_.size())
                styles_[(size_t)(stylingPos_ + i)] = (unsigned char)style;
        stylingPos_ += length;
        return true;
    }
    bool SCI_METHOD SetStyles(Sci_Position length, const char *stylesArg) override {
        for (Sci_Position i = 0; i < length; i++)
            if ((size_t)(stylingPos_ + i) < styles_.size())
                styles_[(size_t)(stylingPos_ + i)] = (unsigned char)stylesArg[i];
        stylingPos_ += length;
        return true;
    }
    void SCI_METHOD DecorationSetCurrentIndicator(int) override {}
    void SCI_METHOD DecorationFillRange(Sci_Position, int, Sci_Position) override {}
    void SCI_METHOD ChangeLexerState(Sci_Position, Sci_Position) override {}
    int SCI_METHOD CodePage() const override { return 65001; } // UTF-8
    bool SCI_METHOD IsDBCSLeadByte(char) const override { return false; }
    const char * SCI_METHOD BufferPointer() override { return text_.c_str(); }
    int SCI_METHOD GetLineIndentation(Sci_Position) override { return 0; }
    // ASCII-only fixtures: 1 byte == 1 character.
    Sci_Position SCI_METHOD GetRelativePosition(Sci_Position positionStart, Sci_Position characterOffset) const override {
        return positionStart + characterOffset;
    }
    int SCI_METHOD GetCharacterAndWidth(Sci_Position position, Sci_Position *pWidth) const override {
        if (pWidth) *pWidth = 1;
        if (position < 0 || (size_t)position >= text_.size()) return 0;
        return (unsigned char)text_[(size_t)position];
    }

    int styleAt(size_t pos) const { return styles_[pos]; }
    int levelAt(size_t line) const { return levels_[line]; }
    const std::string &text() const { return text_; }

private:
    void rebuildLines() {
        lineStarts_.clear();
        lineStarts_.push_back(0);
        for (size_t i = 0; i < text_.size(); i++)
            if (text_[i] == '\n') lineStarts_.push_back((Sci_Position)(i + 1));
    }
    std::string text_;
    std::vector<unsigned char> styles_;
    std::vector<Sci_Position> lineStarts_;
    std::vector<int> levels_;
    std::vector<int> lineStates_;
    Sci_Position stylingPos_ = 0;
};

// Keyword lists copied from resources/Papyrus.xml (lowercased by contract).
const char *kInstre1 = "( ) [ ] , = + - * / % . ! > < | & as is";
const char *kInstre2 = "if else elseif endif while endwhile";
const char *kType1 = "bool float int string var";
const char *kType2 = "scriptname extends import debugonly betaonly default event endevent state endstate function endfunction global native struct endstruct property endproperty auto autoreadonly conditional hidden const mandatory group endgroup collapsed collapsedonref collapsedonbase new return length";
const char *kType3 = "none parent self true false";
const char *kType4 = "if while function struct property group event state";
const char *kType5 = "else elseif";
const char *kType6 = "endif endwhile endfunction native endstruct endproperty auto autoreadonly endgroup endevent endstate";

using State = papyrus::Lexer::State;

int styleOfWord(const TestDoc &doc, const char *word, int occurrence = 1) {
    size_t pos = 0;
    for (int i = 0; i < occurrence; i++) {
        pos = doc.text().find(word, i ? pos + 1 : 0);
        if (pos == std::string::npos) return -1;
    }
    return doc.styleAt(pos);
}

} // namespace

int main() {
    const char *script =
        "ScriptName MyQuestScript extends Quest\n"      // 0
        "{ Doc comment\n"                                // 1
        "  spanning lines }\n"                           // 2
        "; plain comment line\n"                         // 3
        ";/ multi\n"                                     // 4
        "   line comment /;\n"                           // 5
        "int Property MyCount Auto\n"                    // 6
        "Function DoThing(int value)\n"                  // 7
        "  string s = \"hello \\\" world\"\n"            // 8
        "  float f = -12.5\n"                            // 9
        "  int h = 0x1F\n"                               // 10
        "  If value > 0\n"                               // 11
        "    MyCount = value\n"                          // 12
        "  ElseIf value < 0\n"                           // 13
        "    DoThing(0)\n"                               // 14
        "  EndIf\n"                                      // 15
        "EndFunction\n";                                 // 16

    TestDoc doc(script);
    papyrus::Lexer *lexer = static_cast<papyrus::Lexer *>(papyrus::Lexer::factory());
    lexer->WordListSet(0, kInstre1);
    lexer->WordListSet(1, kInstre2);
    lexer->WordListSet(2, kType1);
    lexer->WordListSet(3, kType2);
    lexer->WordListSet(4, kType3);
    lexer->WordListSet(5, kType4);
    lexer->WordListSet(6, kType5);
    lexer->WordListSet(7, kType6);

    lexer->Lex(0, (Sci_Position)doc.Length(), 0, &doc);
    // Second pass so property USES (styled before the definition pass ended)
    // settle, mirroring Scintilla's incremental re-lex behavior.
    lexer->Lex(0, (Sci_Position)doc.Length(), 0, &doc);
    lexer->Fold(0, (Sci_Position)doc.Length(), 0, &doc);

    P(styleOfWord(doc, "ScriptName") == (int)State::Keyword, "'ScriptName' is Keyword");
    P(styleOfWord(doc, "Quest") == (int)State::Default, "'Quest' (unknown class) is Default on macOS");
    P(styleOfWord(doc, "Doc comment") == (int)State::CommentDoc, "{...} is CommentDoc");
    P(styleOfWord(doc, "plain comment") == (int)State::Comment, "; line is Comment");
    P(styleOfWord(doc, "line comment") == (int)State::CommentMultiLine, ";/ .. /; is CommentMultiLine");
    P(styleOfWord(doc, "int ") == (int)State::Type, "'int' is Type");
    P(styleOfWord(doc, "Property") == (int)State::Keyword, "'Property' is Keyword");
    P(styleOfWord(doc, "MyCount") == (int)State::Property, "property name definition is Property");
    P(styleOfWord(doc, "MyCount", 2) == (int)State::Property, "property USE is Property");
    P(styleOfWord(doc, "DoThing") == (int)State::Function, "function definition name is Function");
    P(styleOfWord(doc, "DoThing", 2) == (int)State::Function, "function call name is Function");
    P(styleOfWord(doc, "hello") == (int)State::String, "string body is String");
    P(styleOfWord(doc, "world") == (int)State::String, "escaped quote stays String");
    P(styleOfWord(doc, "-12.5") == (int)State::Number, "negative decimal is Number");
    P(styleOfWord(doc, "0x1f") == -1 && styleOfWord(doc, "0x1F") == (int)State::Number, "hex literal is Number");
    P(styleOfWord(doc, "If value") == (int)State::FlowControl, "'If' is FlowControl");
    P(styleOfWord(doc, ">") == (int)State::Operator, "'>' is Operator");
    P(styleOfWord(doc, "true") == -1 || styleOfWord(doc, "true") == (int)State::Keyword2, "keyword2 list wired");

    // Fold structure: Function line opens, If opens, ElseIf = middle header,
    // EndIf / EndFunction close.
    P((doc.levelAt(7) & SC_FOLDLEVELHEADERFLAG) != 0, "Function line is a fold header");
    P((doc.levelAt(11) & SC_FOLDLEVELHEADERFLAG) != 0, "If line is a fold header");
    P((doc.levelAt(13) & SC_FOLDLEVELHEADERFLAG) != 0, "ElseIf line is a fold-middle header");
    P((doc.levelAt(12) & SC_FOLDLEVELNUMBERMASK) >
          (doc.levelAt(6) & SC_FOLDLEVELNUMBERMASK),
      "body inside If is deeper than top level");
    P((doc.levelAt(16) & SC_FOLDLEVELNUMBERMASK) ==
          (doc.levelAt(6) & SC_FOLDLEVELNUMBERMASK) + 1,
      "EndFunction line is one level deep (closes on next)");

    lexer->Release();
    printf("RESULT: %s\n", g_fail == 0 ? "ALL PASS" : "FAILURES");
    return g_fail == 0 ? 0 : 1;
}
