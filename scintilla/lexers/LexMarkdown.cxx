/******************************************************************
 *  LexMarkdown.cxx
 *
 *  A simple Markdown lexer for scintilla.
 *
 *  Includes highlighting for some extra features from the
 *  Pandoc implementation; strikeout, using '#.' as a default
 *  ordered list item marker, and delimited code blocks.
 *
 *  Limitations:
 *
 *  Standard indented code blocks are not highlighted at all,
 *  as it would conflict with other indentation schemes. Use
 *  delimited code blocks for blanket highlighting of an
 *  entire code block.  Embedded HTML is not highlighted either.
 *  Blanket HTML highlighting has issues, because some Markdown
 *  implementations allow Markdown markup inside of the HTML. Also,
 *  there is a following blank line issue that can't be ignored,
 *  explained in the next paragraph. Embedded HTML and code
 *  blocks would be better supported with language specific
 *  highlighting.
 *
 *  The highlighting aims to accurately reflect correct syntax,
 *  but a few restrictions are relaxed. Delimited code blocks are
 *  highlighted, even if the line following the code block is not blank.
 *  Requiring a blank line after a block, breaks the highlighting
 *  in certain cases, because of the way Scintilla ends up calling
 *  the lexer.
 *
 *  Written by Jon Strait - jstrait@moonloop.net
 *
 *  Changed for Notepad3, each place is marked with [Notepad3]:
 *  - Lines starting with three backticks delimit code blocks, like
 *    "~~~" does. The fence that opened a block, its character and its
 *    length, is kept in the line state: only a line of the same
 *    character, at least as long, with only whitespace after it closes
 *    the block. This applies to "~~~" as well.
 *  - The text of "#" headers is highlighted, not only the "#".
 *    A header needs a space after its "#" characters.
 *  - Underscores inside of words are not emphasis.
 *  - Inline styles end at an empty line.
 *
 *  The License.txt file describes the conditions under which this
 *  software may be distributed.
 *
 *****************************************************************/

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>
#include <assert.h>

#include "ILexer.h"
#include "Scintilla.h"
#include "SciLexer.h"

#include "WordList.h"
#include "LexAccessor.h"
#include "Accessor.h"
#include "StyleContext.h"
#include "CharacterSet.h"
#include "LexerModule.h"

#ifdef SCI_NAMESPACE
using namespace Scintilla;
#endif

static inline bool IsNewline(const int ch) {
    return (ch == '\n' || ch == '\r');
}

// True if can follow ch down to the end with possibly trailing whitespace
static bool FollowToLineEnd(const int ch, const int state, const unsigned int endPos, StyleContext &sc) {
    unsigned int i = 0;
    while (sc.GetRelative(++i) == ch)
        ;
    // Skip over whitespace
    while (IsASpaceOrTab(sc.GetRelative(i)) && sc.currentPos + i < endPos)
        ++i;
    if (IsNewline(sc.GetRelative(i)) || sc.currentPos + i == endPos) {
        sc.Forward(i);
        sc.ChangeState(state);
        sc.SetState(SCE_MARKDOWN_LINE_BEGIN);
        return true;
    }
    else return false;
}

// [Notepad3] Letters, digits and all non-ASCII bytes are parts of words
static inline bool IsWordPart(const int ch) {
    return (ch >= 0x80 || ch < 0 || (ch >= '0' && ch <= '9') ||
            (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z'));
}

// [Notepad3] The states that are started and ended inside of a line
static inline bool IsInlineState(const int state) {
    return (state == SCE_MARKDOWN_STRONG1 || state == SCE_MARKDOWN_STRONG2 ||
            state == SCE_MARKDOWN_EM1 || state == SCE_MARKDOWN_EM2 ||
            state == SCE_MARKDOWN_CODE || state == SCE_MARKDOWN_CODE2 ||
            state == SCE_MARKDOWN_STRIKEOUT);
}

// [Notepad3] Three or more fence characters (backticks or tildes) that are
// the first characters of their line, apart from whitespace; after
// backticks, no further backtick on the line. *pLen gets their number.
// Returns 0 if this is not such a fence, 1 if only whitespace follows it
// (it can open or close a block), 2 if text follows it (it can only open one)
static int FenceAt(const unsigned int docLength, StyleContext &sc, int ch, int *pLen) {
    int i = 0;
    while ((--i + (int)sc.currentPos) >= 0 && !IsNewline(sc.GetRelative(i))) {
        if (!IsASpaceOrTab(sc.GetRelative(i)))
            return 0;
    }
    unsigned int j = 0;
    while (sc.currentPos + j < docLength && sc.GetRelative(j) == ch)
        ++j;
    if (j < 3)
        return 0;
    *pLen = (int)j;
    int kind = 1;
    for (; sc.currentPos + j < docLength && !IsNewline(sc.GetRelative(j)); ++j) {
        if (ch == '`' && sc.GetRelative(j) == '`')
            return 0;
        if (!IsASpaceOrTab(sc.GetRelative(j)))
            kind = 2;
    }
    return kind;
}

// [Notepad3] The fence of a code block as line state: its kind (1 for
// tildes, 2 for backticks) and its length
static inline int MakeFence(int kind, int len) {
    return kind | (len << 2);
}
static inline int FenceKind(int fence) {
    return fence & 3;
}
static inline int FenceLen(int fence) {
    return fence >> 2;
}

// [Notepad3] True at the start of a line with nothing but whitespace
static bool IsBlankLine(const unsigned int docLength, StyleContext &sc) {
    unsigned int j = 0;
    while (sc.currentPos + j < docLength && IsASpaceOrTab(sc.GetRelative(j)))
        ++j;
    return (sc.currentPos + j >= docLength || IsNewline(sc.GetRelative(j)));
}

// [Notepad3] Set the state on the whole header line: the token characters,
// which have to be followed by whitespace, and the text up to the newline
static void SetStateAndZoom(const int state, const int length, const int /*token*/, StyleContext &sc) {
    const int chAfter = sc.GetRelative(length);
    if (!IsASpaceOrTab(chAfter) && !IsNewline(chAfter) && sc.More()) {
        // Not a header, e.g. "#hashtag". The caller moves on from here.
        sc.Forward(length);
        sc.SetState(SCE_MARKDOWN_DEFAULT);
        return;
    }
    sc.SetState(state);
    while (sc.More() && !IsNewline(sc.ch))
        sc.Forward();
    sc.SetState(SCE_MARKDOWN_LINE_BEGIN);
}

// Does the previous line have more than spaces and tabs?
static bool HasPrevLineContent(StyleContext &sc) {
    int i = 0;
    // Go back to the previous newline
    while ((--i + (int)sc.currentPos) >= 0 && !IsNewline(sc.GetRelative(i)))
        ;
    while ((--i + (int)sc.currentPos) >= 0) {
        if (IsNewline(sc.GetRelative(i)))
            break;
        if (!IsASpaceOrTab(sc.GetRelative(i)))
            return true;
    }
    return false;
}

static bool IsValidHrule(const unsigned int endPos, StyleContext &sc) {
    int c, count = 1;
    unsigned int i = 0;
    while (++i) {
        c = sc.GetRelative(i);
        if (c == sc.ch)
            ++count;
        // hit a terminating character
        else if (!IsASpaceOrTab(c) || sc.currentPos + i == endPos) {
            // Are we a valid HRULE
            if ((IsNewline(c) || sc.currentPos + i == endPos) &&
                    count >= 3 && !HasPrevLineContent(sc)) {
                sc.SetState(SCE_MARKDOWN_HRULE);
                sc.Forward(i);
                sc.SetState(SCE_MARKDOWN_LINE_BEGIN);
                return true;
            }
            else {
                sc.SetState(SCE_MARKDOWN_DEFAULT);
		return false;
            }
        }
    }
    return false;
}

static void ColorizeMarkdownDoc(unsigned int startPos, int length, int initStyle,
                               WordList **, Accessor &styler) {
    unsigned int endPos = startPos + length;
    int precharCount = 0;
    // Don't advance on a new loop iteration and retry at the same position.
    // Useful in the corner case of having to start at the beginning file position
    // in the default state.
    bool freezeCursor = false;

    // [Notepad3] The fence of the code block the lexer is in, see MakeFence(),
    // 0 if not known. Each line of a block has it as line state.
    const unsigned int docLength = styler.Length();
    int fence = 0;
    if (initStyle == SCE_MARKDOWN_CODEBK) {
        const int line = styler.GetLine(startPos);
        if (line > 0)
            fence = styler.GetLineState(line - 1);
        if ((FenceKind(fence) != 1 && FenceKind(fence) != 2) || FenceLen(fence) < 3)
            fence = 0;
    }

    StyleContext sc(startPos, length, initStyle, styler);

    while (sc.More()) {
        // [Notepad3]
        if (sc.atLineStart) {
            styler.SetLineState(styler.GetLine(sc.currentPos),
                                (sc.state == SCE_MARKDOWN_CODEBK) ? fence : 0);
            // Emphasis, code and the like, left open, end at an empty line
            if (IsInlineState(sc.state) && IsBlankLine(docLength, sc))
                sc.SetState(SCE_MARKDOWN_LINE_BEGIN);
        }
        // [Notepad3] A line of backticks opens a code block
        int fenceLen = 0;
        if (sc.ch == '`' && sc.state != SCE_MARKDOWN_CODEBK && FenceAt(docLength, sc, '`', &fenceLen)) {
            sc.SetState(SCE_MARKDOWN_CODEBK);
            fence = MakeFence(2, fenceLen);
            styler.SetLineState(styler.GetLine(sc.currentPos), fence);
            sc.Forward();
            continue;
        }

        // Skip past escaped characters
        if (sc.ch == '\\') {
            sc.Forward();
            continue;
        }

        // A blockquotes resets the line semantics
        if (sc.state == SCE_MARKDOWN_BLOCKQUOTE)
            sc.SetState(SCE_MARKDOWN_LINE_BEGIN);

        // Conditional state-based actions
        if (sc.state == SCE_MARKDOWN_CODE2) {
            if (sc.Match("``") && sc.GetRelative(-2) != ' ') {
                sc.Forward(2);
                sc.SetState(SCE_MARKDOWN_DEFAULT);
            }
        }
        else if (sc.state == SCE_MARKDOWN_CODE) {
            if (sc.ch == '`' && sc.chPrev != ' ')
                sc.ForwardSetState(SCE_MARKDOWN_DEFAULT);
        }
        /* De-activated because it gets in the way of other valid indentation
         * schemes, for example multiple paragraphs inside a list item.
        // Code block
        else if (sc.state == SCE_MARKDOWN_CODEBK) {
            bool d = true;
            if (IsNewline(sc.ch)) {
                if (sc.chNext != '\t') {
                    for (int c = 1; c < 5; ++c) {
                        if (sc.GetRelative(c) != ' ')
                            d = false;
                    }
                }
            }
            else if (sc.atLineStart) {
                if (sc.ch != '\t' ) {
                    for (int i = 0; i < 4; ++i) {
                        if (sc.GetRelative(i) != ' ')
                            d = false;
                    }
                }
            }
            if (!d)
                sc.SetState(SCE_MARKDOWN_LINE_BEGIN);
        }
        */
        // Strong
        else if (sc.state == SCE_MARKDOWN_STRONG1) {
            if (sc.Match("**") && sc.chPrev != ' ') {
                sc.Forward(2);
                sc.SetState(SCE_MARKDOWN_DEFAULT);
            }
        }
        else if (sc.state == SCE_MARKDOWN_STRONG2) {
            if (sc.Match("__") && sc.chPrev != ' ') {
                sc.Forward(2);
                sc.SetState(SCE_MARKDOWN_DEFAULT);
            }
        }
        // Emphasis
        else if (sc.state == SCE_MARKDOWN_EM1) {
            if (sc.ch == '*' && sc.chPrev != ' ')
                sc.ForwardSetState(SCE_MARKDOWN_DEFAULT);
        }
        else if (sc.state == SCE_MARKDOWN_EM2) {
            // [Notepad3] not at an underscore inside of a word
            if (sc.ch == '_' && sc.chPrev != ' ' && !IsWordPart(sc.chNext))
                sc.ForwardSetState(SCE_MARKDOWN_DEFAULT);
        }
        else if (sc.state == SCE_MARKDOWN_CODEBK) {
            // [Notepad3] closed by a fence of the same character, at least as
            // long as the one that opened the block, with nothing after it
            int closeLen = 0;
            if ((sc.ch == '~' || sc.ch == '`') &&
                    FenceAt(docLength, sc, sc.ch, &closeLen) == 1 &&
                    (fence == 0 ||
                     (FenceKind(fence) == ((sc.ch == '~') ? 1 : 2) && closeLen >= FenceLen(fence)))) {
                int i = 1;
                while (!IsNewline(sc.GetRelative(i)) && sc.currentPos + i < endPos)
                    i++;
                sc.Forward(i);
                sc.SetState(SCE_MARKDOWN_DEFAULT);
                fence = 0;
            }
        }
        else if (sc.state == SCE_MARKDOWN_STRIKEOUT) {
            if (sc.Match("~~") && sc.chPrev != ' ') {
                sc.Forward(2);
                sc.SetState(SCE_MARKDOWN_DEFAULT);
            }
        }
        else if (sc.state == SCE_MARKDOWN_LINE_BEGIN) {
            // Header
            if (sc.Match("######"))
                SetStateAndZoom(SCE_MARKDOWN_HEADER6, 6, '#', sc);
            else if (sc.Match("#####"))
                SetStateAndZoom(SCE_MARKDOWN_HEADER5, 5, '#', sc);
            else if (sc.Match("####"))
                SetStateAndZoom(SCE_MARKDOWN_HEADER4, 4, '#', sc);
            else if (sc.Match("###"))
                SetStateAndZoom(SCE_MARKDOWN_HEADER3, 3, '#', sc);
            else if (sc.Match("##"))
                SetStateAndZoom(SCE_MARKDOWN_HEADER2, 2, '#', sc);
            else if (sc.Match("#")) {
                // Catch the special case of an unordered list
                if (sc.chNext == '.' && IsASpaceOrTab(sc.GetRelative(2))) {
                    precharCount = 0;
                    sc.SetState(SCE_MARKDOWN_PRECHAR);
                }
                else
                    SetStateAndZoom(SCE_MARKDOWN_HEADER1, 1, '#', sc);
            }
            // Code block
            else if (sc.Match("~~~")) {
                if (!HasPrevLineContent(sc)) {
                    sc.SetState(SCE_MARKDOWN_CODEBK);
                    // [Notepad3]
                    int tildes = 3;
                    FenceAt(docLength, sc, '~', &tildes);
                    fence = MakeFence(1, tildes);
                    styler.SetLineState(styler.GetLine(sc.currentPos), fence);
                }
                else
                    sc.SetState(SCE_MARKDOWN_DEFAULT);
            }
            else if (sc.ch == '=') {
                if (HasPrevLineContent(sc) && FollowToLineEnd('=', SCE_MARKDOWN_HEADER1, endPos, sc))
                    ;
                else
                    sc.SetState(SCE_MARKDOWN_DEFAULT);
            }
            else if (sc.ch == '-') {
                if (HasPrevLineContent(sc) && FollowToLineEnd('-', SCE_MARKDOWN_HEADER2, endPos, sc))
                    ;
                else {
                    precharCount = 0;
                    sc.SetState(SCE_MARKDOWN_PRECHAR);
                }
            }
            else if (IsNewline(sc.ch))
                sc.SetState(SCE_MARKDOWN_LINE_BEGIN);
            else {
                precharCount = 0;
                sc.SetState(SCE_MARKDOWN_PRECHAR);
            }
        }

        // The header lasts until the newline
        else if (sc.state == SCE_MARKDOWN_HEADER1 || sc.state == SCE_MARKDOWN_HEADER2 ||
                sc.state == SCE_MARKDOWN_HEADER3 || sc.state == SCE_MARKDOWN_HEADER4 ||
                sc.state == SCE_MARKDOWN_HEADER5 || sc.state == SCE_MARKDOWN_HEADER6) {
            if (IsNewline(sc.ch))
                sc.SetState(SCE_MARKDOWN_LINE_BEGIN);
        }

        // New state only within the initial whitespace
        if (sc.state == SCE_MARKDOWN_PRECHAR) {
            // Blockquote
            if (sc.ch == '>' && precharCount < 5)
                sc.SetState(SCE_MARKDOWN_BLOCKQUOTE);
            /*
            // Begin of code block
            else if (!HasPrevLineContent(sc) && (sc.chPrev == '\t' || precharCount >= 4))
                sc.SetState(SCE_MARKDOWN_CODEBK);
            */
            // HRule - Total of three or more hyphens, asterisks, or underscores
            // on a line by themselves
            else if ((sc.ch == '-' || sc.ch == '*' || sc.ch == '_') && IsValidHrule(endPos, sc))
                ;
            // Unordered list
            else if ((sc.ch == '-' || sc.ch == '*' || sc.ch == '+') && IsASpaceOrTab(sc.chNext)) {
                sc.SetState(SCE_MARKDOWN_ULIST_ITEM);
                sc.ForwardSetState(SCE_MARKDOWN_DEFAULT);
            }
            // Ordered list
            else if (IsADigit(sc.ch)) {
                int digitCount = 0;
                while (IsADigit(sc.GetRelative(++digitCount)))
                    ;
                if (sc.GetRelative(digitCount) == '.' &&
                        IsASpaceOrTab(sc.GetRelative(digitCount + 1))) {
                    sc.SetState(SCE_MARKDOWN_OLIST_ITEM);
                    sc.Forward(digitCount + 1);
                    sc.SetState(SCE_MARKDOWN_DEFAULT);
                }
            }
            // Alternate Ordered list
            else if (sc.ch == '#' && sc.chNext == '.' && IsASpaceOrTab(sc.GetRelative(2))) {
                sc.SetState(SCE_MARKDOWN_OLIST_ITEM);
                sc.Forward(2);
                sc.SetState(SCE_MARKDOWN_DEFAULT);
            }
            else if (sc.ch != ' ' || precharCount > 2)
                sc.SetState(SCE_MARKDOWN_DEFAULT);
            else
                ++precharCount;
        }

        // New state anywhere in doc
        if (sc.state == SCE_MARKDOWN_DEFAULT) {
            // [Notepad3] A tilde fence on the first line of the document opens a
            // code block, not strikeout: retry it at once as the start of a line
            if (sc.atLineStart && sc.Match("~~~") && !HasPrevLineContent(sc)) {
                sc.SetState(SCE_MARKDOWN_LINE_BEGIN);
                continue;
            }
            if (sc.atLineStart && sc.ch == '#') {
                sc.SetState(SCE_MARKDOWN_LINE_BEGIN);
                freezeCursor = true;
            }
            // Links and Images
            if (sc.Match("![") || sc.ch == '[') {
                int i = 0, j = 0, k = 0;
                int len = endPos - sc.currentPos;
                while (i < len && (sc.GetRelative(++i) != ']' || sc.GetRelative(i - 1) == '\\'))
                    ;
                if (sc.GetRelative(i) == ']') {
                    j = i;
                    if (sc.GetRelative(++i) == '(') {
                        while (i < len && (sc.GetRelative(++i) != ')' || sc.GetRelative(i - 1) == '\\'))
                            ;
                        if (sc.GetRelative(i) == ')')
                            k = i;
                    }
                    else if (sc.GetRelative(i) == '[' || sc.GetRelative(++i) == '[') {
                        while (i < len && (sc.GetRelative(++i) != ']' || sc.GetRelative(i - 1) == '\\'))
                            ;
                        if (sc.GetRelative(i) == ']')
                            k = i;
                    }
                }
                // At least a link text
                if (j) {
                    sc.SetState(SCE_MARKDOWN_LINK);
                    sc.Forward(j);
                    // Also has a URL or reference portion
                    if (k)
                        sc.Forward(k - j);
                    sc.ForwardSetState(SCE_MARKDOWN_DEFAULT);
                }
            }
            // Code - also a special case for alternate inside spacing
            if (sc.Match("``") && sc.GetRelative(3) != ' ') {
                sc.SetState(SCE_MARKDOWN_CODE2);
                sc.Forward();
            }
            else if (sc.ch == '`' && sc.chNext != ' ') {
                sc.SetState(SCE_MARKDOWN_CODE);
            }
            // Strong
            else if (sc.Match("**") && sc.GetRelative(2) != ' ') {
                sc.SetState(SCE_MARKDOWN_STRONG1);
                sc.Forward();
           }
            // [Notepad3] underscores inside of words are not markup
            else if (sc.ch == '_' && IsWordPart(sc.chPrev))
                ;
            else if (sc.Match("__") && sc.GetRelative(2) != ' ') {
                sc.SetState(SCE_MARKDOWN_STRONG2);
                sc.Forward();
            }
            // Emphasis
            else if (sc.ch == '*' && sc.chNext != ' ')
                sc.SetState(SCE_MARKDOWN_EM1);
            else if (sc.ch == '_' && sc.chNext != ' ')
                sc.SetState(SCE_MARKDOWN_EM2);
            // Strikeout
            else if (sc.Match("~~") && sc.GetRelative(2) != ' ') {
                sc.SetState(SCE_MARKDOWN_STRIKEOUT);
                sc.Forward();
            }
            // Beginning of line
            else if (IsNewline(sc.ch))
                sc.SetState(SCE_MARKDOWN_LINE_BEGIN);
        }
        // Advance if not holding back the cursor for this iteration.
        if (!freezeCursor)
            sc.Forward();
        freezeCursor = false;
    }
    sc.Complete();
}

LexerModule lmMarkdown(SCLEX_MARKDOWN, ColorizeMarkdownDoc, "markdown");
