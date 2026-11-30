/*
 * main.c - Programa principal do compilador C-.
 *
 * Fluxo: análise léxica e sintática (yyparse) -> AST -> análise semântica
 * (preenche a tabela de símbolos) -> código de três endereços.
 */
#include <stdio.h>
#include <string.h>

#include "ast.h"
#include "codegen.h"
#include "semantic.h"
#include "symtab.h"

int yyparse(void);

extern FILE *yyin;
extern int erros_sintaticos;
extern NoAST *raiz_ast;

/* Mostra como usar o programa. */
static void mostrar_uso(const char *programa)
{
    fprintf(stderr, "Uso: %s [-d] arquivo.cm\n", programa);
    fprintf(stderr, "  -d   mostra o motivo de cada erro semantico\n");
}

/* Lê os argumentos e executa cada fase; grava ast.dot e codigo.tac. */
int main(int argc, char **argv)
{
    int explicar = (argc == 3 && strcmp(argv[1], "-d") == 0);
    int resultado, erros_semanticos;
    const char *caminho;
    FILE *arq_tac;

    if (argc != 2 && !explicar) {
        mostrar_uso(argv[0]);
        return 1;
    }
    if (argc == 2 && strcmp(argv[1], "-d") == 0) {
        mostrar_uso(argv[0]);
        return 1;
    }

    caminho = argv[argc - 1];
    yyin = fopen(caminho, "r");
    if (yyin == NULL) {
        fprintf(stderr, "Nao foi possivel abrir \"%s\".\n", caminho);
        return 1;
    }

    resultado = yyparse();
    fclose(yyin);

    if (resultado != 0 || erros_sintaticos > 0) {
        printf("\nCompilacao interrompida: %d erro(s) sintatico(s).\n", erros_sintaticos);
        liberar_ast(raiz_ast);
        return 1;
    }

    erros_semanticos = analisar_semantica(raiz_ast, explicar);
    if (erros_semanticos > 0) {
        printf("\nCompilacao interrompida: %d erro(s) semantico(s).\n", erros_semanticos);
        liberar_tabela_simbolos();
        liberar_ast(raiz_ast);
        return 1;
    }
    imprimir_tabela_simbolos();

    printf("\n================================================================================\n");
    printf("                     ARVORE SINTATICA ABSTRATA (AST)\n");
    printf("================================================================================\n");
    imprimir_ast(raiz_ast, 0);
    printf("================================================================================\n");

    if (salvar_ast_dot(raiz_ast, "ast.dot") == 0)
        printf("\n[Info] Arquivo Graphviz gerado em \"ast.dot\".\n");

    printf("\n================================================================================\n");
    printf("                 CODIGO INTERMEDIARIO (TRES ENDERECOS)\n");
    printf("================================================================================\n");
    gerar_codigo(raiz_ast, stdout);
    printf("================================================================================\n");

    arq_tac = fopen("codigo.tac", "w");
    if (arq_tac != NULL) {
        gerar_codigo(raiz_ast, arq_tac);
        fclose(arq_tac);
        printf("\n[Info] Codigo intermediario gerado em \"codigo.tac\".\n");
    } else {
        fprintf(stderr, "Nao foi possivel criar \"codigo.tac\".\n");
    }

    liberar_tabela_simbolos();
    liberar_ast(raiz_ast);
    return 0;
}