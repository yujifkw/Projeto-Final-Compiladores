/*
 * codegen.c - Gerador de código intermediário (três endereços) da linguagem C-
 *
 * A AST é linearizada em instruções com no máximo um operador e dois operandos:
 *   t1 = a + b               operação binária
 *   x = t1                   cópia
 *   t2 = i * 4               deslocamento em bytes do índice de um vetor
 *   t3 = v[t2]   v[t2] = x   leitura / escrita em vetor
 *   ifFalse t1 goto _L1      desvio condicional
 *   goto _L2                 desvio incondicional
 *   param x   t4 = call f, 1   return t4   sub-rotinas
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

#include "codegen.h"

#define TAM_OPERANDO 64 /* tamanho máximo do texto de um operando */
#define TAM_INT      4  /* bytes ocupados por um inteiro (deslocamento em vetores) */

static FILE *out;          /* arquivo onde o código é escrito */
static NoAST *raiz_prog;   /* raiz da AST (para evitar colisão com nomes do usuário) */
static int cont_temp = 0;  /* último temporário criado: t1, t2, ... */
static int cont_rotulo = 0; /* último rótulo criado: _L1, _L2, ... */

static void gerar_expressao(NoAST *no, char *res);
static void gerar_comando(NoAST *no);

/* ------------------------------------------------------------------------- */
/* Funções auxiliares                                                        */
/* ------------------------------------------------------------------------- */

/* Verifica se um identificador com esse nome existe na AST do programa */
static int id_existe_na_ast(const NoAST *no, const char *nome)
{
    for (; no != NULL; no = no->prox) {
        if (no->nome != NULL && strcmp(no->nome, nome) == 0)
            return 1;
        for (int i = 0; i < 3; i++) {
            if (id_existe_na_ast(no->filho[i], nome))
                return 1;
        }
    }
    return 0;
}

/* Escreve o nome de um temporário novo em "nome" (t1, t2, ...) sem colidir com IDs */
static void novo_temp(char *nome)
{
    do {
        snprintf(nome, TAM_OPERANDO, "t%d", ++cont_temp);
    } while (id_existe_na_ast(raiz_prog, nome));
}

/* Escreve o nome de um rótulo novo em "nome" (_L1, _L2, ...) sem colidir com IDs */
static void novo_rotulo(char *nome)
{
    do {
        snprintf(nome, TAM_OPERANDO, "_L%d", ++cont_rotulo);
    } while (id_existe_na_ast(raiz_prog, nome));
}

/* Emite uma instrução (indentada), no estilo de printf */
static void emitir(const char *formato, ...)
{
    va_list args;

    fprintf(out, "    ");
    va_start(args, formato);
    vfprintf(out, formato, args);
    va_end(args);
    fprintf(out, "\n");
}

/* Emite um rótulo (sem indentação) */
static void emitir_rotulo(const char *rotulo)
{
    fprintf(out, "%s:\n", rotulo);
}

/* Calcula o deslocamento em bytes de v[indice] e o escreve em "desloc" */
static void gerar_deslocamento(NoAST *indice, char *desloc)
{
    char idx[TAM_OPERANDO];

    gerar_expressao(indice, idx);
    novo_temp(desloc);
    emitir("%s = %s * %d", desloc, idx, TAM_INT);
}

/* ------------------------------------------------------------------------- */
/* Expressões: o operando que guarda o resultado é escrito em "res"          */
/* ------------------------------------------------------------------------- */

static void gerar_atribuicao(NoAST *no, char *res)
{
    NoAST *destino = no->filho[0];
    char valor[TAM_OPERANDO];

    if (destino->tipo_no == VETOR) {
        char desloc[TAM_OPERANDO];
        gerar_deslocamento(destino->filho[0], desloc);
        gerar_expressao(no->filho[1], valor);
        emitir("%s[%s] = %s", destino->nome, desloc, valor);
    } else {
        gerar_expressao(no->filho[1], valor);
        emitir("%s = %s", destino->nome, valor);
    }
    /* O valor da atribuição é o valor atribuído: permite a = b = 3 */
    snprintf(res, TAM_OPERANDO, "%s", valor);
}

static void gerar_chamada(NoAST *no, char *res)
{
    int num_args = 0;

    for (NoAST *arg = no->filho[0]; arg != NULL; arg = arg->prox)
        num_args++;

    if (num_args > 0) {
        char (*valores)[TAM_OPERANDO] = malloc((size_t)num_args * sizeof(*valores));
        if (valores == NULL) {
            fprintf(stderr, "Erro fatal: falha de alocacao na geracao de codigo.\n");
            exit(EXIT_FAILURE);
        }

        /* Primeiro avalia todos os argumentos (evita intercalar params em chamadas aninhadas) */
        int i = 0;
        for (NoAST *arg = no->filho[0]; arg != NULL; arg = arg->prox) {
            gerar_expressao(arg, valores[i]);
            i++;
        }

        /* Depois emite todos os "param" em sequencia, colados no "call" */
        for (i = 0; i < num_args; i++)
            emitir("param %s", valores[i]);

        free(valores);
    }

    if (no->tipo_dado == VOID) {
        /* Função void: não há valor de retorno para guardar */
        emitir("call %s, %d", no->nome, num_args);
        res[0] = '\0';
    } else {
        novo_temp(res);
        emitir("%s = call %s, %d", res, no->nome, num_args);
    }
}

static void gerar_expressao(NoAST *no, char *res)
{
    char esq[TAM_OPERANDO], dir[TAM_OPERANDO], desloc[TAM_OPERANDO];

    switch (no->tipo_no) {
        case CONST: /* a própria constante é o operando */
            snprintf(res, TAM_OPERANDO, "%d", no->val);
            break;

        case VAR: /* o próprio nome é o operando (vale também para vetor sem índice) */
            snprintf(res, TAM_OPERANDO, "%s", no->nome);
            break;

        case VETOR: /* v[i]  ->  t1 = i * 4 ; t2 = v[t1] */
            gerar_deslocamento(no->filho[0], desloc);
            novo_temp(res);
            emitir("%s = %s[%s]", res, no->nome, desloc);
            break;

        case OP: /* esq op dir  ->  t = esq op dir (filhos primeiro: pós-ordem) */
            gerar_expressao(no->filho[0], esq);
            gerar_expressao(no->filho[1], dir);
            novo_temp(res);
            emitir("%s = %s %s %s", res, esq, no->op, dir);
            break;

        case ATRIB:
            gerar_atribuicao(no, res);
            break;

        case CHAMADA:
            gerar_chamada(no, res);
            break;

        default:
            res[0] = '\0';
            break;
    }
}

/* ------------------------------------------------------------------------- */
/* Comandos                                                                  */
/* ------------------------------------------------------------------------- */

static void gerar_lista_comandos(NoAST *no)
{
    for (; no != NULL; no = no->prox)
        gerar_comando(no);
}

/*
 * if (c) A else B         if (c) A
 *     t = c                   t = c
 *     ifFalse t goto Lelse    ifFalse t goto Lfim
 *     A                       A
 *     goto Lfim             Lfim:
 *   Lelse:
 *     B
 *   Lfim:
 */
static void gerar_if(NoAST *no)
{
    char cond[TAM_OPERANDO], l_falso[TAM_OPERANDO], l_fim[TAM_OPERANDO];

    gerar_expressao(no->filho[0], cond);
    novo_rotulo(l_falso);
    emitir("ifFalse %s goto %s", cond, l_falso);
    gerar_comando(no->filho[1]);

    if (no->filho[2] != NULL) {
        novo_rotulo(l_fim);
        emitir("goto %s", l_fim);
        emitir_rotulo(l_falso);
        gerar_comando(no->filho[2]);
        emitir_rotulo(l_fim);
    } else {
        emitir_rotulo(l_falso);
    }
}

/*
 * while (c) A
 *   Linicio:
 *     t = c
 *     ifFalse t goto Lfim
 *     A
 *     goto Linicio
 *   Lfim:
 */
static void gerar_while(NoAST *no)
{
    char cond[TAM_OPERANDO], l_inicio[TAM_OPERANDO], l_fim[TAM_OPERANDO];

    novo_rotulo(l_inicio);
    novo_rotulo(l_fim);

    emitir_rotulo(l_inicio);
    gerar_expressao(no->filho[0], cond);
    emitir("ifFalse %s goto %s", cond, l_fim);
    gerar_comando(no->filho[1]);
    emitir("goto %s", l_inicio);
    emitir_rotulo(l_fim);
}

static void gerar_declaracoes_var(NoAST *no)
{
    char valor[TAM_OPERANDO];

    for (; no != NULL; no = no->prox) {
        if (no->tipo_no == DECL_VAR && no->filho[0] != NULL) {
            gerar_expressao(no->filho[0], valor);
            emitir("%s = %s", no->nome, valor);
        }
    }
}

static void gerar_comando(NoAST *no)
{
    char valor[TAM_OPERANDO];

    if (no == NULL) /* comando vazio ";" */
        return;

    switch (no->tipo_no) {
        case BLOCO:
            /* Emite eventuais inicializações nas declarações locais e depois os comandos */
            gerar_declaracoes_var(no->filho[0]);
            gerar_lista_comandos(no->filho[1]);
            break;

        case IF:
            gerar_if(no);
            break;

        case WHILE:
            gerar_while(no);
            break;

        case RETURN:
            if (no->filho[0] != NULL) {
                gerar_expressao(no->filho[0], valor);
                emitir("return %s", valor);
            } else {
                emitir("return");
            }
            break;

        default: /* comando de expressão: x = 1; f(x); ... */
            gerar_expressao(no, valor);
            break;
    }
}

/* ------------------------------------------------------------------------- */
/* Funções e programa                                                        */
/* ------------------------------------------------------------------------- */

static void gerar_funcao(NoAST *no)
{
    NoAST *ultimo = no->filho[1]->filho[1]; /* primeiro comando do corpo */

    emitir_rotulo(no->nome);

    gerar_comando(no->filho[1]); /* corpo da função (um BLOCO) */

    /* Função void pode terminar sem return: o retorno fica explícito no código */
    while (ultimo != NULL && ultimo->prox != NULL)
        ultimo = ultimo->prox;
    if (no->tipo_dado == VOID && (ultimo == NULL || ultimo->tipo_no != RETURN))
        emitir("return");

    fprintf(out, "\n");
}

void gerar_codigo(NoAST *raiz, FILE *saida)
{
    int teve_init_global = 0;

    out = saida;
    raiz_prog = raiz;
    cont_temp = 0;
    cont_rotulo = 0;

    /* Se houver variáveis globais com inicialização, emite antes das funções */
    for (NoAST *d = raiz; d != NULL; d = d->prox) {
        if (d->tipo_no == DECL_VAR && d->filho[0] != NULL) {
            char valor[TAM_OPERANDO];
            gerar_expressao(d->filho[0], valor);
            emitir("%s = %s", d->nome, valor);
            teve_init_global = 1;
        }
    }
    if (teve_init_global)
        fprintf(out, "\n");

    for (NoAST *d = raiz; d != NULL; d = d->prox) {
        if (d->tipo_no == DECL_FUN)
            gerar_funcao(d);
    }
}
