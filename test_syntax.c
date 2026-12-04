/* test_syntax.c -- kilo's first tests.
 *
 * Kilo is a single-file program, so the tests include kilo.c directly
 * with main() renamed out of the way, then drive editorUpdateSyntax()
 * on hand-built rows. No terminal is needed: nothing here touches
 * raw mode or the screen.
 *
 * Build and run:
 *     gcc -o test_syntax test_syntax.c -Wall -W -pedantic -std=c99
 *     ./test_syntax
 *
 * The tests pin the fix for the tab-indented // comment bug: the old
 * code did memset(row->hl+i, HL_COMMENT, row->size-i) where i is a
 * RENDER offset (tabs already expanded) but row->size is the RAW
 * length. With tabs before the comment the highlight came up short,
 * and with enough tabs (3 tabs + a short comment) size-i went
 * negative and the memset smashed the heap -- kilo died with SIGSEGV
 * just by opening the file.
 */

#define main kilo_main_disabled
#include "kilo.c"
#undef main

#include <assert.h>

/* Minimal editor state: just enough for editorInsertRow() /
 * editorUpdateRow() / editorUpdateSyntax() to run. */
static void reset_editor(void) {
    memset(&E, 0, sizeof(E));
    E.syntax = &HLDB[0]; /* C / C++ syntax */
}

/* The render offset where the first '/' of a // comment lands. */
static int comment_at(erow *row) {
    for (int i = 0; i < row->rsize - 1; i++)
        if (row->render[i] == '/' && row->render[i+1] == '/') return i;
    return -1;
}

/* Every render char from the // to the end of the line must be a comment. */
static void check_comment_full(const char *text) {
    reset_editor();
    editorInsertRow(0, (char *)text, strlen(text));
    erow *row = &E.row[0];
    int at = comment_at(row);
    assert(at >= 0);
    for (int i = at; i < row->rsize; i++)
        assert(row->hl[i] == HL_COMMENT);
    printf("ok: full // highlight: \"%s\" (render %d chars, comment at %d)\n",
           text, row->rsize, at);
    editorDelRow(0);
}

static void check_plain_code_unaffected(void) {
    reset_editor();
    editorInsertRow(0, "int x = 42;", 11);
    erow *row = &E.row[0];
    /* "int" is a C type keyword, "42" a number, the rest normal. */
    assert(row->hl[0] == HL_KEYWORD2);
    assert(row->hl[8] == HL_NUMBER);
    assert(row->hl[9] == HL_NUMBER);
    assert(row->hl[4] == HL_NORMAL);
    printf("ok: plain code line highlighting unchanged\n");
    editorDelRow(0);
}

static void check_trailing_comment(void) {
    reset_editor();
    editorInsertRow(0, "int x; // trail", 15);
    erow *row = &E.row[0];
    int at = comment_at(row);
    assert(at == 7);
    assert(row->hl[0] == HL_KEYWORD2); /* code part still a keyword */
    for (int i = at; i < row->rsize; i++)
        assert(row->hl[i] == HL_COMMENT);
    printf("ok: trailing // comment fully highlighted, code part intact\n");
    editorDelRow(0);
}

static void check_multiline_comment(void) {
    reset_editor();
    editorInsertRow(0, "/* note */ int x;", 17);
    erow *row = &E.row[0];
    for (int i = 0; i < 10; i++)
        assert(row->hl[i] == HL_MLCOMMENT);
    assert(row->hl[11] == HL_KEYWORD2); /* "int" after the comment */
    printf("ok: /* */ comment highlighting unchanged\n");
    editorDelRow(0);
}

int main(void) {
    /* The crash case first: on the old code this segfaults the process. */
    check_comment_full("\t\t\t// x");
    check_comment_full("\t// hello world");
    check_comment_full("\t\t// deep comment");
    check_comment_full("// plain comment");
    check_plain_code_unaffected();
    check_trailing_comment();
    check_multiline_comment();
    printf("all syntax tests passed\n");
    return 0;
}
