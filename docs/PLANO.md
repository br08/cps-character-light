# Como construir

O quê e o porquê estão na [SPEC.md](SPEC.md). O motivo de cada escolha, no [DECISOES.md](DECISOES.md).

## Arquitetura

- `src/character_light.cpp`: o plugin inteiro. O menu (`draw`), na thread de renderização, e o F9 (`on_toggle`) só mudam `settings`, com uma trava. O `tick`, na thread do jogo, acha as luzes, aplica os ajustes e grava o `settings.json` um segundo depois da última mudança.
- `src/log.cpp`: o log do SDK, sem o que só compila com o compilador da Microsoft.
- `third_party/cps-sdk/`: a parte aberta do SDK do CPS, sem mudanças.
- `tests/harness.cpp`: carrega a DLL fora do jogo, com um CPS e um motor de mentira, que usam a mesma organização de memória do motor de verdade.
- `build.sh`: compila com o zig para Windows, testa e empacota. O GitHub só compila e testa.

## Riscos

| Risco | O que o evita |
|---|---|
| Tocar no jogo na thread errada, que o teste não acusa | Item 2.7 da [rubrica](RUBRIC.md#itens) |
| A luz não voltar a ser a original | O teste compara a memória inteira da luz, e o item 2.8 |
| O SDK ou o jogo mudar a organização da memória | Item 2.9, e o teste no jogo |
| Uma versão nova perder os ajustes de quem já usa | O teste com o arquivo da 1.0.0, e o item 2.10 |

## Fases

Nenhuma em andamento. Cada fase só termina quando a verificação de todos os passos passa. Marque cada passo nessa hora. O formato:

```markdown
### F<número> — <nome da fase>

- Spec: os cenários da SPEC.md que a fase atende
- Limites: só o que vale nesta fase e não está no AGENTS.md
- [ ] 1. Cenários e testes. Verificação: os testes rodam e falham por falta da implementação
- [ ] 2. Implementação. Verificação: camada 1 da RUBRIC.md
- [ ] 3. Revisão. Verificação: camadas 2 e 3
- Medida: quantas tentativas, quanto tempo e o que o revisor reprovou
```

## Pendências

O que falta conferir, e o que cada coisa espera.

### Ver no jogo

Cada linha diz o que mudou, o que fazer no jogo e o que se deve ver. Quando o usuário contar o que viu, apague-a. A `/release` não publica enquanto houver um `- [ ]` aqui.

- [ ] O plugin saiu da barra lateral do menu. Abra o menu com o F10, vá a outra página e aperte Esc: o menu não deve ir para o Character Light Control. Os ajustes devem abrir em Plugins > Character Light Control. Veja também se o primeiro F10 depois de atualizar abre o menu normalmente: o CPS pode ter guardado, como última página, a que deixou de existir.
