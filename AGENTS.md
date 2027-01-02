# Regras para agentes (e para quem contribui)

Plugin em C++ do CPS (Custom Plugin System) para Stellar Blade. Liga, desliga e ajusta a luz que ilumina a EVE, pelo menu
do CPS ou pelo F9. Ele roda dentro do jogo de quem o instalou: um erro aqui pode fechar o jogo dessa pessoa.

## Sempre

- Depois de cada mudança no código, rode `./build.sh`: compila, testa e empacota em poucos segundos, ou em um minuto na primeira vez. O `./build.sh --testar` para antes de empacotar, e é o que o GitHub roda.
- Só toque no jogo na thread dele: no `on_tick`, no `on_event`, no `on_toggle` e no `cps_plugin_unload`. O `cps_plugin_load` roda na thread de início do CPS, e o `draw`, na de renderização: o `draw` só muda `settings`, com a trava `mutex`, e o tick aplica. O teste tem uma thread só e não acusa. Quem confere é o item 2.7 da [rubrica](docs/RUBRIC.md#itens).
- Todo ajuste novo da luz é guardado em `Light` antes da primeira mudança e devolvido no `restore()`. Ponha a propriedade também no motor de mentira do `tests/harness.cpp`: a conferência "a luz volta a ser a do jogo" compara a memória inteira da luz.
- Não renomeie nem mude o sentido de uma chave do `settings.json` sem continuar a ler a antiga. Confere: "os ajustes de quem já usava a 1.0.0 continuam valendo".
- Ao trocar a versão do SDK, copie os arquivos para `third_party/cps-sdk/` sem mudá-los e confira, um a um, os deslocamentos de memória do `parameter()`, em `src/character_light.cpp`, e do `tests/harness.cpp` com os do `cpp/ue/ue.cpp` novo. O teste repete os números do código, e passa mesmo com os dois errados. Atualize também o `THIRD_PARTY_NOTICES.md` e o `min_cps_version`.
- O que só dá para ver no jogo e ainda não foi visto entra em [Ver no jogo](docs/PLANO.md#ver-no-jogo), como `- [ ]`. Não impede o merge, mas a `/release` não publica enquanto houver um aberto.
- Se o comportamento mudou, atualize na mesma tarefa o documento dele e, se diverge do plano, o [docs/DECISOES.md](docs/DECISOES.md).
- Tudo o que chega a quem usa o plugin é em inglês: o menu, os avisos, o log, o `plugin.toml`, o `README.md`, o `CHANGELOG.md` e as notas de cada versão. O resto do repositório, com os comentários e os commits, é em português. O teste só acusa acento, e só no menu, nos avisos, na tecla e no log que ele provoca: o resto, confira lendo.
- Rascunhos e scripts de uso único ficam em `scratch/`, fora do git.
- Para ler código, ache o trecho com uma busca e leia só ele. Arquivo inteiro, só se for mudar boa parte dele. Isso não vale para a saída dos testes nem para o `revisor`, que lê a mudança toda.

## Perguntar antes

- Gravar, mover ou apagar algo em `/mnt/d/Games/Stellar Blade` ou `/mnt/d/Modding/Stellar Blade`. Ler é livre. O `/instalar`, chamado pelo usuário, já autoriza a cópia do `.cps`, e só ela.
- Criar, mudar ou apagar uma release ou uma tag. O caminho é a `/release`.
- Acrescentar ou atualizar uma dependência.
- Merge na `main` e qualquer ação sem volta. O push de uma branch e o PR dela não precisam de OK.

## Nunca

- Não grave na pasta do jogo ou na dos mods por um caminho que o hook não vê, como `D:\`, uma variável ou um script.
- Nenhum binário vai para o git: nem o `cps_pack.exe`, que não é aberto, nem o zip do SDK, nem nada do jogo. O repositório é público. O `git ls-files '*.exe' '*.dll' '*.lib' '*.zip' '*.cps' '*.pak'` não lista nada, e o GitHub confere.
- Não pule, apague nem afrouxe um teste, nem silencie um aviso, para a conferência passar. Corrija a causa.
- Não contorne a regra da `main` no GitHub, com `--admin` ou de outro jeito, nem a afrouxe.
- Nenhuma senha, chave ou token vai para o git.

## Fluxo de trabalho no git

- Uma branch por alteração, `<tipo>/<assunto>`, sempre a partir da `main`.
- Um commit por mudança relevante, em [Conventional Commits](https://www.conventionalcommits.org/pt-br/).
- Toda branch chega à `main` por um PR, com o [modelo](.github/PULL_REQUEST_TEMPLATE.md).
- O push e o PR vêm quando a mudança está pronta: depois que o `revisor` aprova ou, se a camada 2 não se aplica, depois da camada 1. Entre uma rodada e outra, só commit: o revisor lê o que está aqui. Cada push roda todos os testes do GitHub de novo, e só vale o resultado do último commit. Junte num push só as correções do que o GitHub acusar. O hook [push.py](.claude/hooks/push.py) recusa o push antes da hora, e o que não vem num comando só dele: não o contorne.
- O merge é `gh pr merge <número> --squash`, e só depois do OK do usuário. O OK vale para o PR de que ele falou, também quando vem antes da hora, como "quando aprovar, pode fazer o merge": não peça outro na conversa. Antes do merge, confira que o **Testes OK** passou no último commit e que nenhum código ficou [sem revisão](docs/RUBRIC.md#nenhum-código-sem-revisão).
- Depois do merge, apague a branch, aqui e no GitHub, se o PR consta como `MERGED` e nenhum commit ficou de fora.

## Onde está cada coisa

| Arquivo | Para quê |
|---|---|
| [docs/SPEC.md](docs/SPEC.md) | O que construir e por quê, com os cenários de aceite e o teste de cada um |
| [docs/PLANO.md](docs/PLANO.md) | Como construir, em fases |
| [docs/RUBRIC.md](docs/RUBRIC.md) | Critérios de aceite, em sim ou não |
| [docs/FALHAS.md](docs/FALHAS.md) | Tentativas em aberto e o que nenhum teste acusa |
| [docs/FALHAS_TRATADAS.md](docs/FALHAS_TRATADAS.md) | O que falhou e já foi resolvido, por parte |
| [docs/DECISOES.md](docs/DECISOES.md) | O que foi decidido, e por quê |
| [CHANGELOG.md](CHANGELOG.md) | O que mudou em cada versão, para quem usa. Quem escreve é a `/release` |
| [third_party/cps-sdk/](third_party/cps-sdk/LEIA-ME.md) | A parte aberta do SDK do CPS, sem mudanças |

## Peso do processo

| Mudança | Como reconhecer | Onde fica o plano | Camadas da [rubrica](docs/RUBRIC.md) |
|---|---|---|---|
| Documentação | Só mudam o `docs/`, fora os cenários da SPEC.md, o `README.md`, o `CHANGELOG.md`, o `AGENTS.md` e o `CLAUDE.md`. O `THIRD_PARTY_NOTICES.md` vai dentro do `.cps`, e não conta | Na conversa | 1, só com o `scripts/conferir_docs.py` |
| Ajuste | Nenhum cenário novo ou mudado, e nada do que é de risco | Na conversa | 1 e 3 |
| De risco | Mexe em `src/`, no `build.sh`, no `plugin.toml`, no `third_party/`, no `THIRD_PARTY_NOTICES.md`, ou no que barra um erro sozinho: um hook, o `settings.json` ou os testes do GitHub | Na conversa | 1, 2 e 3 |
| Feature | Cria ou muda um cenário da SPEC.md | SPEC.md, e PLANO.md se tem mais de uma fase | 1, 2 e 3 |

Quem decide são [os comandos da rubrica](docs/RUBRIC.md#quando-a-camada-2-se-aplica), e não o tamanho da mudança nem o `feat` ou `fix` do commit.

## Protocolo do loop

Vale para toda mudança no código. Num ajuste sem fase, o pedido do usuário faz o papel dela.

**Antes de editar**

- Leia a fase, o [docs/FALHAS.md](docs/FALHAS.md) e, no [docs/FALHAS_TRATADAS.md](docs/FALHAS_TRATADAS.md), só a seção da parte que vai mudar.
- Numa feature, escreva primeiro os cenários na SPEC.md e procure neles o que falta: casos de borda, erros, queda no meio. Pergunte ao usuário o que mudaria o plano, uma pergunta por vez, com a resposta que você sugere.
- Escreva em uma frase o objetivo da tentativa.

**Ao editar**

- Comece por um teste que falha pelo motivo certo.
- Faça a menor mudança que resolve, uma por tentativa.

**Para avaliar**

- Rode a camada 1 da rubrica. Se ela falhar, não siga para a 2.
- Faça o commit na branch e, se a camada 2 se aplica, entregue-a ao agente `revisor`, que não viu a implementação. Da 2ª rodada em diante, passe também o último commit revisto e os "não" que reprovaram.
- Só um defeito reprova. As lacunas são corrigidas uma vez e conferidas pela camada 1.
- A camada 3 roda uma vez, no fim.

**Se falhar**

- Registre em docs/FALHAS.md e tente de novo, sem pedir permissão. Erro de compilação ou de digitação corrigido na hora não conta como tentativa.
- Da 2ª tentativa em diante numa feature, use um subagente novo, que recebe só a fase, os arquivos e a última falha.

**Pare e chame o usuário se**

- a rubrica não melhorar em 3 tentativas, ou chegar a 5 no total;
- a spec for ambígua ou se contradisser;
- o próximo passo não tiver volta, ou a resposta depender de algo que só ele confere.

No chat, um resumo de até 250 palavras: o que mudou, por quê e o que ainda falha. O código fica nos arquivos.

## Cada erro vira uma trava

Corrigir o agente na conversa resolve só naquele dia. Descubra primeiro onde está a falha:

- **Fez outra coisa, parou cedo ou repetiu a mesma tentativa:** mude o objetivo, a rubrica ou o registro em docs/FALHAS.md.
- **O comando não rodou, faltou permissão ou o tempo acabou:** conserte a ferramenta ou a configuração. Insistir no pedido não adianta.

Depois, ponha a trava no primeiro destes lugares em que ela couber:

1. um teste ou uma regra do linter;
2. um hook em `.claude/hooks/` ou uma permissão no `.claude/settings.json`;
3. um item na RUBRIC.md;
4. uma regra neste arquivo.

Uma trava só conta depois de ter sido vista falhando. Um procedimento que se repete pela terceira vez vira uma skill em `.claude/skills/`.
