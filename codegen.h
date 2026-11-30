/*
 * codegen.h - Gerador de código intermediário (três endereços) da linguagem C-
 */
#ifndef CODEGEN_H
#define CODEGEN_H

#include <stdio.h>
#include "ast.h"

void gerar_codigo(NoAST *raiz, FILE *saida);

#endif /* CODEGEN_H */
