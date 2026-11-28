/*
 * semantic.h - Analisador semântico da linguagem C-
 */
#ifndef SEMANTIC_H
#define SEMANTIC_H

#include "ast.h"

/*
 * Percorre a AST uma única vez: preenche a Tabela de Símbolos, verifica as
 * regras semânticas e anota o tipo_dado de cada nó de expressão.
 *
 * explicar: se diferente de zero, imprime o motivo abaixo de cada erro.
 * Retorna a quantidade de erros semânticos encontrados.
 */
int analisar_semantica(NoAST *raiz, int explicar);

#endif /* SEMANTIC_H */