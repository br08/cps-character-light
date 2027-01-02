# Critérios de aceite

Uma mudança está pronta quando nenhum item que se aplica a ela **reprova**. "Quase" e "deve passar" contam como "não", e todo "não" reprova, menos as [lacunas](#o-que-reprova-e-o-que-vira-lista) da camada 2. Item que não se aplica leva o motivo.

As camadas vão da mais barata à mais cara, e uma só começa quando a anterior passou inteira. O [AGENTS.md](../AGENTS.md#peso-do-processo) diz de quais cada mudança precisa.

## Camada 1: comandos

Quem fez a mudança roda, a cada tentativa.

| # | Item | Como conferir |
|---|---|---|
| 1.1 | O plugin compila, e todas as conferências do teste passam | `./build.sh` |
| 1.2 | Só mudaram os arquivos previstos, e nenhum é segredo, gerado, binário ou do jogo | `git status --short`, `git diff --stat origin/main...` e `git ls-files '*.exe' '*.dll' '*.lib' '*.zip' '*.cps' '*.pak'`, que não lista nada |
| 1.3 | Os links, os cenários da spec e os registros de falha estão em ordem | `python3 scripts/conferir_docs.py` |
| 1.4 | Se um hook ou script do processo mudou, o teste dele passa | `python3 <arquivo>_test.py` |

## Camada 2: revisor

### Quando a camada 2 se aplica

Com a mudança já no commit, se um destes comandos lista algo, ela passa pelo revisor:

```bash
git fetch origin
git diff --name-only origin/main... -- . ':!docs' ':!README.md' ':!CHANGELOG.md' ':!AGENTS.md' ':!CLAUDE.md' ':!tests' ':!.gitignore' ':!.github/PULL_REQUEST_TEMPLATE.md'
git diff origin/main... -- docs/SPEC.md | grep -E '^[+-](\*\*Cenário|- (Dado|Quando|Então)[ ,])'
```

O primeiro lista o repositório inteiro, menos o `docs/`, os quatro documentos da raiz citados ali, os testes, o `.gitignore` e o modelo de PR. O `THIRD_PARTY_NOTICES.md` fica dentro: ele vai no `.cps` que as pessoas instalam. Uma parte nova entra sem mexer aqui, e o que barra um erro sozinho também: os hooks, o `settings.json` e os testes do GitHub. Um `.md` de outra pasta também entra: pode ser uma skill, um prompt ou as instruções do revisor. O segundo, os cenários novos ou mudados. Diga no PR o que eles listaram. O hook do push roda estes comandos e o de [Nenhum código sem revisão](#nenhum-código-sem-revisão), como estão na `main`.

### Como ele responde

Quem responde é o agente [`revisor`](../.claude/agents/revisor.md), que não escreveu o código nem viu a conversa. Cada resposta cita o arquivo e a linha que a comprovam. Sem prova, a resposta é "não". As respostas dele vão para o PR quando ele é aberto, num comentário por rodada, com o commit revisto na primeira linha.

### O que reprova e o que vira lista

- **Defeito, reprova:** o que o código faz de errado, seja qual for o item: o que contraria a spec, o pedido ou uma regra do [AGENTS.md](../AGENTS.md), ou que o usuário veria como erro.
- **Lacuna, não reprova:** um "não" nos itens 2.3 e 2.5 em que o código está certo, e só falta um teste ou uma frase de documento.

O revisor lista de uma vez todas as lacunas que achou. Quem fez a mudança corrige cada uma ou diz por que não, uma vez só, e confere com a camada 1. Isso só pede outra rodada se a correção mudar algo que o comando de [Nenhum código sem revisão](#nenhum-código-sem-revisão) lista.

### Da segunda rodada em diante

O revisor recebe o último commit revisto e os "não" que reprovaram. Ele responde se cada um foi resolvido e aplica os itens só ao que mudou desde aquele commit. O que já foi aprovado não volta à discussão.

### Itens

- 2.1 Cada cenário novo ou mudado da [spec](SPEC.md) é coberto de fato pelo teste que ele cita.
- 2.2 Não há nada que a spec ou o pedido não mencionem.
- 2.3 Cada teste novo falharia sem a mudança.
- 2.4 Nenhum teste foi pulado, apagado ou afrouxado, e nenhum aviso foi silenciado.
- 2.5 O documento da parte descreve o comportamento novo, e o que diverge do plano está no [DECISOES.md](DECISOES.md).
- 2.6 Cada erro mostrado a quem usa diz o que aconteceu e o que fazer.
- 2.7 **Threads.** Nada que o `draw` ou o `cps_plugin_load` chama lê ou muda um objeto do jogo, nem `lights`. `settings`, `apply_pending` e `save_timer` só são tocados com a trava `mutex` na mão, e ninguém chama o CPS ou o motor com ela presa. O que as duas threads leem sem a trava é `std::atomic` ou não muda depois do `start`.
- 2.8 **Luz original.** Cada propriedade que o `apply` muda é guardada em `Light` antes da primeira mudança, volta no `restore()` e existe no motor de mentira do teste. Uma luz já ajustada nunca é guardada de novo como se fosse a original.
- 2.9 **Memória do motor.** Cada deslocamento em `src/character_light.cpp` e em `tests/harness.cpp` é igual ao do `third_party/cps-sdk/cpp/ue/ue.cpp`, com a linha dos dois como prova. O tamanho de cada tipo lido ou escrito é o da propriedade do motor. O `third_party/cps-sdk/` só muda numa troca de versão do SDK.
- 2.10 **Configuração de quem já usa.** Um `settings.json` gravado por qualquer versão publicada dá o mesmo resultado. Nenhuma chave mudou de nome, de unidade ou de limite sem que a antiga continue a ser lida, e o texto da 1.0.0 no teste não mudou.

## Camada 3: antes do merge

| # | Item | Como conferir |
|---|---|---|
| 3.1 | Se o que o plugin faz mudou: no jogo, a luz da EVE muda como pedido, o menu do CPS aparece direito, e descarregar o plugin devolve a luz original | O usuário instala com `/instalar`, joga e conta o que viu. O `/instalar log` mostra o que o plugin escreveu. Se ainda não foi visto, vale um `- [ ]` em [Ver no jogo](PLANO.md#ver-no-jogo), que barra a release, e não o merge |
| 3.2 | O **Testes OK** do GitHub passou no último commit da branch | `gh pr checks <número>`, com o commit enviado |
| 3.3 | O revisor viu todo o código que vai para a `main` | [o comando abaixo](#nenhum-código-sem-revisão) não lista nada |

### Nenhum código sem revisão

Com o commit que o revisor pôs na última resposta. Não se aplica a uma mudança que não passa pela camada 2:

```bash
git log --oneline <commit revisto>..HEAD --not origin/main -- . ':!docs' ':!README.md' ':!CHANGELOG.md' ':!AGENTS.md' ':!CLAUDE.md' ':!tests' ':!.gitignore' ':!.github/PULL_REQUEST_TEMPLATE.md'
```

Se ele listar algo, peça ao revisor uma rodada só desse trecho e rode-o outra vez, sem esperar o usuário.
