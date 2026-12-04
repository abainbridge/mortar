// This project's headers
#include "assembler.h"
#include "code_gen.h"
#include "parser.h"
#include "runner.h"
#include "time.h"

// Standard headers
#include <stdio.h>


typedef enum {
    NONE,
    PARSE,
    OUT_OF_BOUNDS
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

static void run_test(char const *source_code, fail_type_t expected_failure) {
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

    code_gen(ast);
    double start = get_time();
    int result = runner_run(g_assembler.entry_point, g_assembler.binary_size);
    double duration = get_time() - start;

    if (g_runtime_exception_code == RUNNER_EXCEPTION_OUT_OF_BOUNDS) {
        printf("Out of bounds exception\n");
        failure = OUT_OF_BOUNDS;
        goto end;
    }

    printf("\n### Output\n");

    printf("\n### Return value and duration\n");
    printf("    %d %.3fms\n", result, duration * 1e3);

    parser_free_ast(ast);
    printf("\n");

end:
    if (failure == expected_failure)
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
    run_test("{", PARSE);
    run_test("}", PARSE);
    run_test("{ }", NONE);
    run_test("{ ; }", NONE);

    // Expressions
    run_test("{ 1 }", PARSE);
    run_test("{ 1; }", NONE);
    run_test("{ 1 1; }", PARSE);
    run_test("{ 1 = 1; }", PARSE);
    run_test("{ u8 a; a == a; }", NONE);
    run_test("{ u8 a; a = a == a; }", NONE);
    run_test("{ u8 a; a = a + a == a; }", NONE);
    run_test("{ u8 a; a = (1 + 2; }", PARSE);
    run_test("{ u8 a; a = 1 +; }", PARSE);
    run_test("{ (); }", PARSE);
    run_test("{ 1 ++ 2; }", PARSE);

    run_test("{ puts(\"hello\"); }", NONE);

    // Variable Declarations
    run_test("{ u8 a }", PARSE);
    run_test("{ u8 a; }", NONE);
    run_test("{ u2 a; }", PARSE);
    run_test("{ u8 ; }", PARSE);

    // Assignment
    run_test("{ u8 a; a = 2; }", NONE);
    run_test("{ u8 a; a == a = 1; }", PARSE);
    run_test("{ u8 a; 1 = a; }", PARSE);
    run_test("{ u8 a; a = a = 2; }", PARSE);
    run_test("{ u8 a; (a + b) = 1; }", PARSE);

    // While statement
    run_test("{ while () {} }", PARSE);
    run_test("{ while 1 {} }", PARSE);
    run_test("{ u8 a; a = 0; while (a) ; }", NONE);
    run_test("{ while (0) ; }", NONE);

    // Arrays
    run_test("{ u8[] a; a.append(6); a.append(7); a[1]; }", NONE);
    run_test("{ u64[] a; a.append(1234); a[0]; }", NONE);
    run_test("{ u8[] a; a.append(6); a[0] = 2; }", NONE);
    run_test("{ u64[] a; a.append(6); a.append(7); a[1] = 2; }", NONE);
    run_test("{ u8[] a; a[0]; }", OUT_OF_BOUNDS);
    run_test("{ u8[] a; a[0] = 2; }", OUT_OF_BOUNDS);

    // Semantic analysis tests
    run_test("{ a = 1; }", PARSE);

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
         NONE);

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
