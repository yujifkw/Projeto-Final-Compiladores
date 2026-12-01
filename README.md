# Compilador C− (Projeto Final de Compiladores)

Compilador desenvolvido em **C** utilizando **Flex** e **Bison** para a linguagem **C− (C-Minus)**, conforme especificação da disciplina de Compiladores e Apêndice A do livro *Compiler Construction: Principles and Practice* (Kenneth C. Louden).

---

## Estado Atual do Projeto

| Módulo | Status | Arquivos |
| :--- | :---: | :--- |
| **1. Analisador Léxico (Scanner)** | Concluído | `scanner.l` |
| **2. Analisador Sintático (Parser) + AST** | Concluído | `parser.y`, `ast.h`, `ast.c` |
| **3. Tabela de Símbolos** | Concluído | `symtab.h`, `symtab.c` |
| **4. Analisador Semântico** | Concluído | `semantic.h`, `semantic.c` |
| **5. Código Intermediário (3 Endereços)** | Concluído | `codegen.h`, `codegen.c` |
| **6. Programa principal** | Concluído | `main.c` |

---

## Estrutura do Repositório

- `scanner.l` — Analisador léxico em Flex (palavras-chave, identificadores, números com checagem de overflow, operadores, delimitadores e comentários `/* ... */` com detecção de comentário não fechado).
- `parser.y` — Analisador sintático em Bison com recuperação de erros (`error ;`) e construção da AST.
- `ast.h` / `ast.c` — Estrutura `NoAST`, criação e encadeamento de nós, impressão textual indentada, exportação para Graphviz (`ast.dot`) e liberação de memória.
- `symtab.h` / `symtab.c` — Tabela de Símbolos com pilha de escopos (`enter_scope` / `leave_scope`), histórico completo para exibição, funções pré-definidas `input()` e `output()` e impressão formatada.
- `semantic.h` / `semantic.c` — Analisador semântico: percorre a AST uma vez, preenche a Tabela de Símbolos, verifica as regras de escopo e tipos e anota o tipo de cada expressão.
- `codegen.h` / `codegen.c` — Gerador de código intermediário: lineariza a AST em código de três endereços (temporários `t1, t2...`, rótulos `_L1, _L2...`, `ifFalse`/`goto`, `param`/`call`/`return` e acesso a vetores com deslocamento em bytes).
- `main.c` — Programa principal: lê os argumentos (`-d` e o arquivo `.cm`), chama o parser, o analisador semântico e o gerador de código, imprime a tabela de símbolos, a AST e o código intermediário e grava `ast.dot` e `codigo.tac`.
- `Makefile` — Script de compilação compatível com Linux (`make`) e Windows (`mingw32-make` + WinFlexBison).
- `tests/` — Programas de exemplo e testes em C− (`gcd.cm`, `sort.cm`, `erro_lexico.cm`, `erro_sintatico.cm`, `erro_semantico.cm`, `erro_main.cm`).

---

## Pré-requisitos

- **GCC** (suporte a C99)
- **Flex** e **Bison** (no Windows: **WinFlexBison** e `mingw32-make`)
- **Make**
- **Graphviz** *(opcional, para gerar a imagem `ast.png` a partir do `ast.dot`)*

---

## Compilação e Execução

### Linux / WSL
```bash
make
./cminus tests/gcd.cm
./cminus -d tests/erro_semantico.cm   # -d mostra o motivo de cada erro semântico
```

### Windows (PowerShell / MinGW)
```powershell
mingw32-make
.\cminus.exe tests\gcd.cm
.\cminus.exe -d tests\erro_semantico.cm   # -d mostra o motivo de cada erro semântico
```

### Gerar imagem da AST (`ast.png`)
Após executar o compilador em um arquivo `.cm` válido (o que gera `ast.dot`), use o **Graphviz** para renderizar a árvore em PNG:
```bash
dot -Tpng ast.dot -o ast.png
```
*(No Windows, caso `dot` não esteja no `PATH`, instale com `winget install Graphviz.Graphviz` e adicione `C:\Program Files\Graphviz\bin` ao `PATH`, ou execute `& "C:\Program Files\Graphviz\bin\dot.exe" -Tpng ast.dot -o ast.png`.)*

Para remover os arquivos gerados pela compilação (`.o`, `parser.tab.c`, `parser.tab.h`, `lex.yy.c`, `ast.dot`, `codigo.tac` e executável):
```bash
make clean          # Linux
mingw32-make clean  # Windows
```

---

## Saídas e Tratamento de Erros

Quando as análises léxica, sintática e semântica são concluídas sem erros, o compilador exibe e gera:
1. **Tabela de Símbolos** completa no terminal (incluindo `input`, `output` e todos os escopos globais, de função e blocos internos).
2. **Árvore Sintática Abstrata (AST)** em formato textual indentado no terminal.
3. **Arquivo `ast.dot`** no formato Graphviz para visualização gráfica da AST.
4. **Código Intermediário** em três endereços no terminal e no arquivo `codigo.tac`.

Em caso de erro, as mensagens seguem o padrão especificado:
- **Erro Léxico** (interrompe imediatamente a compilação):
  ```text
  ERRO LEXICO: "lexema" - LINHA: X
  ```
- **Erro Sintático** (com tentativa de recuperação até `;`):
  ```text
  ERRO SINTATICO: token inesperado "token", esperado "token" - LINHA: X
  ```
- **Erro Semântico** (a análise continua para reportar todos; tabela e AST não são impressas):
  ```text
  ERRO SEMANTICO: identificador "id" - LINHA: X
  ```

---

## Regras Semânticas Verificadas

- Identificador usado sem declaração anterior.
- Declaração duplicada no mesmo escopo (parâmetros e locais da função compartilham o escopo).
- `void` em variável ou parâmetro; vetor de tamanho zero.
- Operandos, índices, condições, atribuições e retornos precisam ser `int`.
- Uso coerente de variável, vetor e função.
- Número e tipo dos argumentos, incluindo `input()` e `output(int)`.
- `return` compatível com o tipo da função; função `int` precisa ter ao menos um `return` (não há análise de todos os caminhos).
- A última declaração deve ser `void main(void)`.

---

## Casos de Teste Disponíveis (`tests/`)

| Arquivo | Descrição |
| :--- | :--- |
| `tests/gcd.cm` | Algoritmo de Euclides para MDC (Louden, Apêndice A.3) |
| `tests/sort.cm` | Ordenação por seleção com vetores e blocos aninhados (Louden, Apêndice A.3) |
| `tests/erro_lexico.cm` | Teste de detecção de caractere inválido e interrupção imediata |
| `tests/erro_sintatico.cm` | Teste de detecção de erro sintático e recuperação |
| `tests/erro_semantico.cm` | Um erro de cada categoria semântica principal |
| `tests/erro_main.cm` | `main` fora da última posição |