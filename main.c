// This project's headers
#include "assembler.h"
#include "check_program.h"
#include "code_gen.h"
#include "parser.h"
#include "runner.h"
#include "time.h"

// Standard headers
#include <stdio.h>


enum { RV_ANY = 519015369 }; // Random number not returned by any test code.


typedef enum {
    NONE,
    PARSE,
    PROG_CHECK,
    OUT_OF_BOUNDS,
    RETURN_VAL
} fail_type_t;


static void print_with_line_numbers(char const *str) {
    if (!strchr(str, '\n')) {
        puts(str);
        return;
    }
    int line_num = 1;
    char const *start = str;
    char const *end;

    while ((end = strchr(start, '\n')) != NULL) {
        printf("%4d  %.*s\n", line_num++, (int)(end - start), start);
        start = end + 1;
    }

    // Print the final line if the string doesn't end in a newline
    if (*start != '\0') {
        printf("%4d  %s\n", line_num, start);
    }
}

static void run_test(char const *source_code, fail_type_t expected_failure,
                     int expected_return_val) {
    fail_type_t failure = NONE;

    printf("### Code\n");
    print_with_line_numbers(source_code);
    ast_node_t *ast = parser_parse(source_code);
    if (!ast) {
        failure = PARSE;
        goto end;
    }

    printf("\n### Abstract Syntax Tree\n");
    parser_print_ast_node(ast, 0);

    if (!check_program(ast)) {
        failure = PROG_CHECK;
        goto end;
    }

    code_gen(ast);

    printf("\n### Output\n");
    double start = get_time();
    int return_val = runner_run(g_assembler.entry_point, g_assembler.binary_size);
    double duration = get_time() - start;

    if (g_runtime_exception_code == RUNNER_EXCEPTION_OUT_OF_BOUNDS) {
        printf("Out of bounds exception\n");
        failure = OUT_OF_BOUNDS;
        goto end;
    }

    printf("\n### Return value and duration\n");
    printf("%d %.3fms\n", return_val, duration * 1e3);

    printf("\n");

    if (expected_return_val != RV_ANY && return_val != expected_return_val) {
        printf("Wrong return val. Got %d, expected %d\n", return_val, expected_return_val);
        failure = RETURN_VAL;
        goto end;
    }

end:
    parser_free(ast);

    if (failure == expected_failure)
        printf("Passed\n\n");
    else {
        printf("FAILED !!!\n\n");
        exit(0);
    }

    puts("-----------------------------\n");
}

int main() {
    // ******
    // Parser
    // ******

    // Simple blocks
    run_test("{", PARSE, RV_ANY);
    run_test("}", PARSE, RV_ANY);
    run_test("{ }", NONE, RV_ANY);
    run_test("{ ; }", NONE, RV_ANY);

    // Expressions
    run_test("{ 1 }", PARSE, RV_ANY);
    run_test("{ 12345; }", NONE, 12345);
    run_test("{ 1 1; }", PARSE, RV_ANY);
    run_test("{ 1 = 1; }", PARSE, RV_ANY);
    run_test("{ 1 == 1; }", NONE, 1);
    run_test("{ 1 < 2; }", NONE, 1);
    run_test("{ 1 >= 2; }", NONE, 0);
    run_test("{ u8 a; a == a; }", NONE, RV_ANY);
    run_test("{ u8 a; a = a == a; }", NONE, RV_ANY);
    run_test("{ u8 a; a = a + a == a; }", NONE, RV_ANY);
    run_test("{ u8 a; a = (1 + 2; }", PARSE, RV_ANY);
    run_test("{ u8 a; a = 1 +; }", PARSE, RV_ANY);
    run_test("{ (); }", PARSE, RV_ANY);
    run_test("{ 1 ++ 2; }", PARSE, RV_ANY);
    run_test("{ 1 + (2 + (3 + 4)); }", NONE, 10);

    // Variable Declarations
    run_test("{ u8 a }", PARSE, RV_ANY);
    run_test("{ u8 a; }", NONE, RV_ANY);
    run_test("{ u2 a; }", PARSE, RV_ANY);
    run_test("{ u8 ; }", PARSE, RV_ANY);
    run_test("{ u8 a = 2 + 3; }", NONE, 5);
    run_test("{ string[] lines; }", NONE, RV_ANY);
    run_test("{ u8[][] lines; }", PARSE, RV_ANY);

    // Assignment
    run_test("{ u8 a; a == a = 1; }", PARSE, RV_ANY);
    run_test("{ u8 a; 1 = a; }", PARSE, RV_ANY);
    run_test("{ u8 a; a = a = 2; }", PARSE, RV_ANY);
    run_test("{ u8 a; (a + b) = 1; }", PARSE, RV_ANY);

    // While statement
    run_test("{ while () {} }", PARSE, RV_ANY);
    run_test("{ while 1 {} }", PARSE, RV_ANY);
    run_test("{ u8 a = 0; while (a) ; }", NONE, RV_ANY);
    run_test("{ while (0) ; }", NONE, RV_ANY);

    // Function calls
    run_test("{ u8[] a; a.123(\"hello\"); }", PARSE, RV_ANY);
    run_test("{ printf(\"%d\\n%c%s\", 123, 72, \"ello\"); }", NONE, RV_ANY);

    // Arrays
    run_test("{ u8[] a; a.append(6); a.append(7); a[1]; }", NONE, 7);
    run_test("{ u64[] a; a.append(1234); a[0]; }", NONE, 1234);
    run_test("{ u8[] a; a.append(6); a[0] = 2; }", NONE, RV_ANY);
    run_test("{ u64[] a; a.append(6); a.append(7); a[1] = 2; }", NONE, RV_ANY);
    run_test("{ u8[] a; a[0]; }", OUT_OF_BOUNDS, RV_ANY);
    run_test("{ u8[] a; a[0] = 2; }", OUT_OF_BOUNDS, RV_ANY);
    run_test("{ u8[] a; u64[] b; a.append(6); b.append(7); a[0] + b[0]; }", NONE, 13);

    // Strings
    run_test("{ string a = \"foo\"; print(a); }", NONE, 3);
    run_test("{ string[] a; a.append(\"foo\"); print(a[0]); }", NONE, 3);
    run_test("{ string s = \"Hello\"; s[0] = 80; s[2] = 90; s[1]; }", NONE, 'e');
    run_test("{ string s = \"Hello\"; s = \"World\"; print(s); s[1]; }", NONE, 'o');


    // *****************
    // Semantic analysis
    // *****************

    run_test("{ { u8 a; } a; }", PROG_CHECK, RV_ANY);
    run_test("{ a = 1; }", PROG_CHECK, RV_ANY);
    run_test("{ u8 a; u8 a; }", PROG_CHECK, RV_ANY);
    run_test("{ 1 + \"hello\"; }", PROG_CHECK, RV_ANY);
    run_test("{ string a = 1; }", PROG_CHECK, RV_ANY);
    run_test("{ printff(\"a\"); }", PROG_CHECK, RV_ANY);
    run_test("{ printf(); }", PROG_CHECK, RV_ANY);
    run_test("{ \"foo\".append(40); }", PROG_CHECK, RV_ANY);
    run_test("{ u8[] a; a.append(6, 1); }", PROG_CHECK, RV_ANY);
    run_test("{ u8[] a; a.append(); }", PROG_CHECK, RV_ANY);
    run_test("{ u8[] a; a.foo(\"hello\"); }", PROG_CHECK, RV_ANY);
    run_test("{ missing().append(); }", PROG_CHECK, RV_ANY);
    run_test("{ printf(1); }", PROG_CHECK, RV_ANY);
    run_test("{ printf(\"%d\", 1, 2); }", PROG_CHECK, RV_ANY);
    run_test("{ printf(\"%d\", \"foo\"); }", PROG_CHECK, RV_ANY);
    run_test("{ printf(\"%s\", 1); }", PROG_CHECK, RV_ANY);


    // *****************
    // System tests
    // *****************

    run_test(
         "{\n"
         "   u64 a = 1; u64 b = 1; u64 c;\n"
         "   while (a != 1134903170) {\n"
         "       printf(\"hello %d\\n\", a);\n"
         "       c = a + b;\n"
         "       a = b; # Looks, a comment\n"
         "       b = c;\n"
         "   }\n"
         "   # Another comment\n"
         "   c;\n"
         "}",
         NONE, 1836311903);

    return 0;
}
