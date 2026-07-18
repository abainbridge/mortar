// This project's headers
#include "assembler.h"
#include "code_gen.h"
#include "parser.h"
#include "time.h"

// Standard headers
#include <stdio.h>


typedef int(*two_in_one_out)(int, int);



static void run_test(char const *source_code, bool expect_success) {
    bool success = true;
    
    printf("### Code\n%s\n", source_code);
    ast_node_t *ast = parser_parse(source_code);
    if (!ast) {
        success = false;
        goto end;
    }

    printf("\n### Abstract Syntax Tree\n");
    parser_print_ast_node(ast, 0);

    two_in_one_out funcPtr;
    code_gen(ast);

    funcPtr = (two_in_one_out)g_assembler.binary;

    printf("\n### Output\n");
    double start = get_time();
    int result = funcPtr(1, 2);
    double duration = get_time() - start;

    printf("\n### Return value and duration\n");
    printf("    %d %.3fms\n", result, duration * 1e3);

    parser_free_ast(ast);
    printf("\n");

end:
    if (success == expect_success)
        printf("Passed\n\n");
    else
        printf("FAILED !!!\n\n");

    puts("-----------------------------\n");
}

int main() {
//    run_test("{ a = 1; }", false);
//    run_test("{ u8 a; a == a = 1; }", false);

//       run_test(
//          "{\n"
//          "   u64 a; a = 1; u64 b; b = 1; u64 c;\n"
//          "   while (a != 1134903170) {\n"
//          "       puts(\"hello\");\n"
//          "       c = a + b;\n"
//          "       a = b;\n"
//          "       b = c;\n"
//          "   }\n"
//          "}",
//          true);

//     run_test(
//         "{"
//         "   u64 a; a = 1;"
//         "   while (a != 1000000000) {"
//         //        "       puts(\"hello\");"
//         "       a = a + 111;"
//         "   }"
//         "}");

      run_test(
        "{\n"
        "   u64 i; i = 0;\n"
        "   while (i != 3) {\n"
        "       puts(\"Hello\");\n"
        "       i = i + 1;\n"
        "   }\n"
        "}",
        true);

//	  run_test("puts(\"hello\");");

    return 0;
}
