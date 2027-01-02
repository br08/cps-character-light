# Falhas em aberto

Leia antes de escolher uma abordagem. O que já foi resolvido está no [FALHAS_TRATADAS.md](FALHAS_TRATADAS.md), dividido por partes: leia lá a seção da parte que vai mudar.

## Tentativas em andamento

Nenhuma.

Pelo [protocolo do loop](../AGENTS.md#protocolo-do-loop), cada tentativa que falha entra aqui na hora, em poucas linhas:

```markdown
### F1, etapa 2, tentativa 1: FALHOU
- Mudança: o que foi alterado, e em que arquivo
- Resultado: o teste ou o item da rubrica que reprovou, com a mensagem
- Causa: por que falhou
- Não repetir: o que a próxima tentativa não deve fazer
- Próxima ideia: o que tentar em seguida
```

Ao fechar a etapa, apague o que já virou teste e leve o resto para o [FALHAS_TRATADAS.md](FALHAS_TRATADAS.md), em uma linha. O `scripts/conferir_docs.py` acusa o que ficar no lugar errado.

## O que nenhum teste acusa

Erros que se repetem e que só quem lê percebe. Confira cada um antes de chamar o revisor.

- Um "todo" ou "cada" num documento, sem procurar a exceção.
- Um cenário que diz mais do que o teste dele confere.
- Uma lacuna apontada e corrigida só no lugar em que apareceu, sem procurar as iguais.

## Ainda sem explicação

Nada.

## Descartado sem tentar

Não proponha de novo sem um motivo novo. Nada, por enquanto.
