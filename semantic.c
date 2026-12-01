/*
 * semantic.c - Analisador semântico da linguagem C-
 *
 * A AST é percorrida na ordem do código-fonte:
 *   - declarações entram na Tabela de Símbolos (em pré-ordem);
 *   - tipos de expressões são calculados dos filhos para o pai (pós-ordem).
 */
#include <stdio.h>
#include <string.h>

#include "semantic.h"
#include "symtab.h"

/* Informações sobre a função que está sendo analisada */
typedef struct {
    const NoAST *funcao; /* nó DECL_FUN atual (nome e tipo de retorno) */
    int cont_blocos;     /* numera os blocos internos: f.bloco1, f.bloco2... */
    int tem_return;      /* 1 se algum return foi encontrado */
} Contexto;

static int num_erros = 0;
static int mostrar_motivo = 0;

static TipoDado analisar_expressao(NoAST *no);
static void analisar_lista_comandos(NoAST *no, Contexto *ctx);

/* ------------------------------------------------------------------------- */
/* Funções auxiliares                                                        */
/* ------------------------------------------------------------------------- */

static void erro_semantico(const char *id, int linha, const char *motivo)
{
    num_erros++;
    /* Nós OP, ATRIB e CONST não têm nome: evita passar NULL ao printf */
    printf("ERRO SEMANTICO: identificador \"%s\" - LINHA: %d\n", id ? id : "?", linha);
    if (mostrar_motivo)
        printf("    motivo: %s\n", motivo);
}

/* Declara no escopo atual; recusa nomes repetidos NESTE escopo. */
static Simbolo *declarar(const NoAST *no, CategoriaSimbolo categoria, int tamanho)
{
    if (find_sym_current(no->nome) != NULL) {
        erro_semantico(no->nome, no->linha, "declaracao duplicada no mesmo escopo");
        return NULL;
    }
    return declare_sym(no->nome, categoria, no->tipo_dado, tamanho, no->linha);
}

/*
  Exige que uma expressão produza um inteiro.
*/
static void exigir_inteiro(const NoAST *expr, TipoDado tipo)
{
    if (tipo == VOID)
        erro_semantico(expr->nome, expr->linha, "funcao void usada como valor");
    else if (tipo == INT_VETOR)
        erro_semantico(expr->nome, expr->linha, "vetor usado sem indice");
}

/* ------------------------------------------------------------------------- */
/* Expressões: cada função devolve o tipo da subárvore                       */
/* ------------------------------------------------------------------------- */

static TipoDado analisar_variavel(NoAST *no)
{
    Simbolo *s = find_sym(no->nome);

    if (s == NULL) {
        erro_semantico(no->nome, no->linha, "identificador nao declarado");
        return ERRO;
    }
    if (s->categoria == FUNCAO) {
        erro_semantico(no->nome, no->linha, "funcao usada como variavel");
        return ERRO;
    }
    if (s->tipo == VOID) 
        return ERRO;

    if (s->categoria == VAR_VETOR || s->categoria == PAR_VETOR)
        return INT_VETOR;
    return INT;
}

static TipoDado analisar_acesso_vetor(NoAST *no)
{
    TipoDado tipo = INT;
    Simbolo *s = find_sym(no->nome);

    if (s == NULL) {
        erro_semantico(no->nome, no->linha, "identificador nao declarado");
        tipo = ERRO;
    } else if (s->categoria != VAR_VETOR && s->categoria != PAR_VETOR) {
        erro_semantico(no->nome, no->linha, "identificador indexado nao e um vetor");
        tipo = ERRO;
    } else if (s->tipo == VOID) {
        tipo = ERRO;
    }

    /* O índice é verificado mesmo se o vetor estiver errado */
    exigir_inteiro(no->filho[0], analisar_expressao(no->filho[0]));
    return tipo;
}

static TipoDado analisar_atribuicao(NoAST *no)
{
    TipoDado destino = analisar_expressao(no->filho[0]);
    TipoDado origem = analisar_expressao(no->filho[1]);

    if (destino == INT_VETOR) {
        erro_semantico(no->filho[0]->nome, no->linha,
                       "nao e possivel atribuir a um vetor inteiro");
        return ERRO;
    }
    exigir_inteiro(no->filho[1], origem);
    return (destino == INT && origem == INT) ? INT : ERRO;
}

static TipoDado analisar_operacao(NoAST *no)
{
    TipoDado esq = analisar_expressao(no->filho[0]);
    TipoDado dir = analisar_expressao(no->filho[1]);

    exigir_inteiro(no->filho[0], esq);
    exigir_inteiro(no->filho[1], dir);

    return (esq == INT && dir == INT) ? INT : ERRO;
}

static TipoDado analisar_chamada(NoAST *no)
{
    Simbolo *s = find_sym(no->nome);
    int num_args = 0;

    if (s == NULL) {
        erro_semantico(no->nome, no->linha, "funcao nao declarada");
    } else if (s->categoria != FUNCAO) {
        erro_semantico(no->nome, no->linha, "identificador chamado nao e uma funcao");
        s = NULL;
    }

    for (NoAST *arg = no->filho[0]; arg != NULL; arg = arg->prox)
        num_args++;

    ParamInfo *param = NULL;
    if (s != NULL) {
        if (num_args != s->num_params)
            erro_semantico(no->nome, no->linha, "numero de argumentos incorreto");
        else
            param = s->params;
    }

    /* Analisa todos os argumentos e compara cada um com seu parâmetro */
    for (NoAST *arg = no->filho[0]; arg != NULL; arg = arg->prox) {
        TipoDado tipo = analisar_expressao(arg);
        if (param != NULL) {
            if (tipo != ERRO && tipo != param->tipo)
                erro_semantico(no->nome, arg->linha, "tipo de argumento incompativel");
            param = param->prox;
        }
    }

    return (s != NULL) ? s->tipo : ERRO;
}

static TipoDado analisar_expressao(NoAST *no)
{
    TipoDado tipo = ERRO;

    if (no == NULL)
        return ERRO;

    switch (no->tipo_no) {
        case CONST:   tipo = INT;                        break;
        case VAR:     tipo = analisar_variavel(no);      break;
        case VETOR:   tipo = analisar_acesso_vetor(no);  break;
        case ATRIB:   tipo = analisar_atribuicao(no);    break;
        case OP:      tipo = analisar_operacao(no);      break;
        case CHAMADA: tipo = analisar_chamada(no);       break;
        default:                                         break;
    }

    no->tipo_dado = tipo; /* anotação da árvore */
    return tipo;
}


/* Declarações de variáveis e comandos                                       */


static void analisar_declaracao_var(NoAST *no)
{
    int eh_vetor = (no->tipo_no == DECL_VETOR);

    if (no->tipo_dado == VOID)
        erro_semantico(no->nome, no->linha, "variavel nao pode ser do tipo void");
    if (eh_vetor && no->val <= 0)
        erro_semantico(no->nome, no->linha, "tamanho do vetor deve ser positivo");

    if (no->filho[0] != NULL) {
        TipoDado tipo_init = analisar_expressao(no->filho[0]);
        exigir_inteiro(no->filho[0], tipo_init);
    }

    declarar(no, eh_vetor ? VAR_VETOR : VARIAVEL, eh_vetor ? no->val : 0);
}

static void analisar_return(NoAST *no, Contexto *ctx)
{
    NoAST *valor = no->filho[0];
    TipoDado tipo = (valor != NULL) ? analisar_expressao(valor) : VOID;

    ctx->tem_return = 1;

    if (ctx->funcao->tipo_dado == VOID) {
        if (valor != NULL)
            erro_semantico(ctx->funcao->nome, no->linha,
                           "funcao void nao pode retornar valor");
    } else if (valor == NULL) {
        erro_semantico(ctx->funcao->nome, no->linha,
                       "funcao int exige return com valor");
    } else {
        exigir_inteiro(valor, tipo);
    }
}


static void analisar_bloco(NoAST *no, Contexto *ctx)
{
    char nome[64];

    ctx->cont_blocos++;
    snprintf(nome, sizeof(nome), "%s.bloco%d", ctx->funcao->nome, ctx->cont_blocos);

    enter_scope(nome);
    for (NoAST *d = no->filho[0]; d != NULL; d = d->prox)
        analisar_declaracao_var(d);
    analisar_lista_comandos(no->filho[1], ctx);
    leave_scope();
}

static void analisar_comando(NoAST *no, Contexto *ctx)
{
    if (no == NULL) /* comando vazio ";" */
        return;

    switch (no->tipo_no) {
        case BLOCO:
            analisar_bloco(no, ctx);
            break;

        case IF:
            exigir_inteiro(no->filho[0], analisar_expressao(no->filho[0]));
            analisar_comando(no->filho[1], ctx);
            analisar_comando(no->filho[2], ctx);
            break;

        case WHILE:
            exigir_inteiro(no->filho[0], analisar_expressao(no->filho[0]));
            analisar_comando(no->filho[1], ctx);
            break;

        case RETURN:
            analisar_return(no, ctx);
            break;

        default: 
            analisar_expressao(no);
            break;
    }
}

static void analisar_lista_comandos(NoAST *no, Contexto *ctx)
{
    for (; no != NULL; no = no->prox)
        analisar_comando(no, ctx);
}

/* ------------------------------------------------------------------------- */
/* Funções e programa                                                        */
/* ------------------------------------------------------------------------- */

static void analisar_funcao(NoAST *no)
{
    Contexto ctx = { no, 0, 0 };

    /* A função é declarada ANTES do corpo, o que permite recursão */
    Simbolo *sym = declarar(no, FUNCAO, 0);

    enter_scope(no->nome);

    for (NoAST *p = no->filho[0]; p != NULL; p = p->prox) {
        int eh_vetor = (p->tipo_no == PARAM_VETOR);

        if (p->tipo_dado == VOID)
            erro_semantico(p->nome, p->linha, "parametro nao pode ser do tipo void");

        declarar(p, eh_vetor ? PAR_VETOR : PARAMETRO, 0);
        adicionar_param_simbolo(sym, eh_vetor ? INT_VETOR : INT);
    }

    
    NoAST *corpo = no->filho[1];
    for (NoAST *d = corpo->filho[0]; d != NULL; d = d->prox)
        analisar_declaracao_var(d);
    analisar_lista_comandos(corpo->filho[1], &ctx);

    if (no->tipo_dado == INT && !ctx.tem_return)
        erro_semantico(no->nome, no->linha, "funcao int sem nenhum return");

    leave_scope();
}

/* A última declaração do programa deve ser: void main(void) */
static void verificar_main(const NoAST *raiz)
{
    const NoAST *ultima = NULL;
    const NoAST *fn_main = NULL;

    for (const NoAST *d = raiz; d != NULL; d = d->prox) {
        ultima = d;
        if (d->tipo_no == DECL_FUN && strcmp(d->nome, "main") == 0)
            fn_main = d;
    }

    if (fn_main == NULL)
        erro_semantico("main", ultima ? ultima->linha : 0,
                       "programa sem a funcao main");
    else if (fn_main->tipo_dado != VOID || fn_main->filho[0] != NULL)
        erro_semantico("main", fn_main->linha,
                       "main deve ser declarada como void main(void)");
    else if (fn_main != ultima)
        erro_semantico("main", fn_main->linha,
                       "main deve ser a ultima declaracao do programa");
}

int analisar_semantica(NoAST *raiz, int explicar)
{
    num_erros = 0;
    mostrar_motivo = explicar;

    init_symtab(); /* escopo global + input() e output() */

    for (NoAST *d = raiz; d != NULL; d = d->prox) {
        if (d->tipo_no == DECL_FUN)
            analisar_funcao(d);
        else
            analisar_declaracao_var(d);
    }

    verificar_main(raiz);
    return num_erros;
}