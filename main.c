// This project's headers
#include "assembler.h"
#include "code_gen.h"
#include "parser.h"
#include "runner.h"
#include "time.h"

// Standard headers
#include <stdio.h>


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

static void run_test(char const *source_code, bool expect_success) {
    bool success = true;

    printf("### Code\n");
    print_with_line_numbers(source_code);
    ast_node_t *ast = parser_parse(source_code);
    if (!ast) {
        success = false;
        goto end;
    }

    printf("\n### Abstract Syntax Tree\n");
    parser_print_ast_node(ast, 0);

    code_gen(ast);
    double start = get_time();
    int result = runner_run(g_assembler.entry_point, g_assembler.binary_size);
    double duration = get_time() - start;

    if (g_runtime_exception_code == RUNNER_EXCEPTION_OUT_OF_BOUNDS) {
        printf("Out of bounds exception\n");
        success = false;
        goto end;
    }

    printf("\n### Output\n");

    printf("\n### Return value and duration\n");
    printf("    %d %.3fms\n", result, duration * 1e3);

    parser_free_ast(ast);
    printf("\n");

end:
    if (success == expect_success)
        printf("Passed\n\n");
    else {
        printf("FAILED !!!\n\n");
        exit(0);
    }

    puts("-----------------------------\n");
}


int main() {
    //
    // Parser tests

    // Simple blocks
    run_test("{", false);
    run_test("}", false);
    run_test("{ }", true);
    run_test("{ ; }", true);

    // Expressions
    run_test("{ 1 }", false);
    run_test("{ 1; }", true);
    run_test("{ 1 1; }", false);
    run_test("{ 1 = 1; }", false);
    run_test("{ u8 a; a == a; }", true);
    run_test("{ u8 a; a = a == a; }", true);
    run_test("{ u8 a; a = a + a == a; }", true);
    run_test("{ u8 a; a = (1 + 2; }", false);
    run_test("{ u8 a; a = 1 +; }", false);
    run_test("{ (); }", false);
    run_test("{ 1 ++ 2; }", false);

    run_test("{ puts(\"hello\"); }", true);

    // Variable Declarations
    run_test("{ u8 a }", false);
    run_test("{ u8 a; }", true);
    run_test("{ u2 a; }", false);
    run_test("{ u8 ; }", false);

    // Assignment
    run_test("{ u8 a; a = 2; }", true);
    run_test("{ u8 a; a == a = 1; }", false);
    run_test("{ u8 a; 1 = a; }", false);
    run_test("{ u8 a; a = a = 2; }", false);
    run_test("{ u8 a; (a + b) = 1; }", false);

    // While statement
    run_test("{ while () {} }", false);
    run_test("{ while 1 {} }", false);
    run_test("{ u8 a; a = 0; while (a) ; }", true);
    run_test("{ while (0) ; }", true);

    // Arrays
    run_test("{ u8[] a; a.append(6); a.append(7); a[1]; }", true);
    run_test("{ u64[] a; a.append(1234); a[0]; }", true);
    run_test("{ u8[] a; a.append(6); a[0] = 2; }", true);
    run_test("{ u64[] a; a.append(6); a.append(7); a[1] = 2; }", true);
    run_test("{ u8[] a; a[0]; }", false);
    run_test("{ u8[] a; a[0] = 2; }", false);

    // Semantic analysis tests
    run_test("{ a = 1; }", false);

    // System tests
    run_test(
         "{\n"
         "   u64 a; a = 1; u64 b; b = 1; u64 c;\n"
         "   while (a != 1134903170) {\n"
         "       puts(\"hello\");\n"
         "       c = a + b;\n"
         "       a = b;\n"
         "       b = c;\n"
         "   }\n"
         "}",
         true);

//     run_test(
//         "{"
//         "   u64 a; a = 1;"
//         "   while (a != 1000000000) {"
//         //        "       puts(\"hello\");"
//         "       a = a + 111;"
//         "   }"
//         "}");

//       run_test(
//         "{\n"
//         "   u64 i;\n"
//         "   while (i != 3) {\n"
//         "       puts(\"Hello\");\n"
//         "       i = i + 1;\n"
//         "   }\n"
//         "}",
//         true);

    return 0;
}
