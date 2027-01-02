---
name: release
description: Publica uma versão do plugin no GitHub, com o número, o CHANGELOG.md, o ensaio do .cps e a parada para o OK do usuário antes do que não tem volta. Use quando pedirem para lançar, publicar ou soltar uma versão, fazer uma release ou escrever o changelog de uma. Não é para instalar o plugin no jogo, que é a /instalar, nem para publicar no Nexus.
---

# Publicar uma versão

A versão sai da `main`, depois de um PR com o número e o changelog. Siga o [AGENTS.md](../../../AGENTS.md) no que não está aqui.

## 1. O que mudou

```bash
git fetch origin --tags
git log --format='%h %s' "$(git describe --tags --abbrev=0 origin/main)..origin/main"
sed -n '/^### Ver no jogo/,$p' docs/PLANO.md
```

- **Há um `- [ ]` em "Ver no jogo":** pare aqui. Diga ao usuário o que falta ver e sugira `/instalar`. Só apague a linha depois que ele contar o que viu.
- **Nada do que mudou chega a quem usa** (só documentos, testes ou o processo): diga isso e pergunte se ele quer a versão mesmo assim.

## 2. O PR da versão

1. Crie a branch `chore/release-X.Y.Z` a partir da `origin/main`.
2. Escolha o número: o do meio sobe com algo novo, e o último, só com correções. O primeiro só sobe se os ajustes de quem já usa deixam de valer, e isso o usuário decide.
3. Mude a `version` no `plugin.toml`. É o único lugar: o `1.0.0` do `tests/harness.cpp` é de mentira.
4. Escreva no `CHANGELOG.md`, acima da versão anterior, a seção `## X.Y.Z — AAAA-MM-DD`, em inglês, com a data de hoje e um item por mudança, para quem joga e não para quem programa. Cada commit da lista do passo 1 entra, ou você diz ao usuário por que ficou de fora.
5. Siga o fluxo normal: `./build.sh`, `revisor`, push, PR e merge com o OK do usuário.

## 3. O ensaio

Na `main` atualizada, sem nada por commitar:

```bash
python3 .claude/skills/release/release.py ensaiar
```

Ele para se a tag já existe, se o número é menor que o último, se falta a seção do changelog, se há algo por ver no jogo ou se o commit não é o da `origin/main`. Corrija a causa e não publique à mão. Se passa, mostra as notas e o resumo do `.cps`.

## 4. A parada

Mostre ao usuário o número, o commit, as notas inteiras e o que ficou de fora do changelog. Diga que o próximo comando cria a tag e a release, públicas na hora, e **espere o OK**. Ele vale para o que foi mostrado: se algo mudar, ensaie e pergunte de novo.

## 5. Publicar

Sem compilar de novo: o `.cps` que sai é o do ensaio. Com a tag e o commit que o ensaio mostrou:

```bash
gh release create vX.Y.Z build/character_light.cps --target <commit inteiro> --title "Character Light Control X.Y.Z" --notes-file build/release/notas.md
```

O Claude Code pede a confirmação deste comando, mesmo depois do OK.

## 6. Conferir

```bash
python3 .claude/skills/release/release.py conferir
```

Ele baixa o `.cps` publicado e compara com o do ensaio. Passe ao usuário o endereço da release. Publicar no Nexus, se ele quiser, é com ele.

## Se parar no meio

- **Antes do passo 5:** nada foi publicado. Recomece pelo ensaio.
- **A tag saiu, mas a release não, ou saiu sem o `.cps`:** veja com `gh release view vX.Y.Z` e mostre ao usuário. Com o OK dele, `gh release upload vX.Y.Z build/character_light.cps`, e confira.
- **Saiu algo errado:** não apague a release nem mova a tag, porque alguém já pode ter baixado. Proponha uma versão nova com a correção.
