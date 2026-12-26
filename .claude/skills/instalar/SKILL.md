---
name: instalar
description: Compila, testa e instala o plugin no Stellar Blade, ou mostra o que ele escreveu no log do jogo.
argument-hint: "[log]"
disable-model-invocation: true
---

# Instalar no jogo

Argumento recebido: `$ARGUMENTS`

## Sem argumento: instalar

```bash
.claude/skills/instalar/instalar.sh
```

Chamar `/instalar` já autoriza a cópia do `.cps` para `CPS/Plugins`, e só ela. Não grave, apague nem mova mais nada na pasta do jogo sem perguntar.

- **O build falhou:** mostre o erro. Não copie o `.cps` à mão, porque o que está em `build/` é o do build anterior.
- **O jogo está aberto:** peça ao usuário para fechá-lo. Não encerre o processo.
- **Um AVISO no fim:** repasse e diga o que resolve, sem resolver por conta própria.

No fim, diga que está instalado e o que mudou para conferir no jogo, pelos commits e pelas mudanças ainda sem commit. Lembre que `/instalar log` mostra o resultado depois.

## Com `log`: ver o que aconteceu no jogo

```bash
.claude/skills/instalar/instalar.sh log
```

O horário do log está em UTC. Numa sessão que deu certo aparecem, nesta ordem:

1. `Carregado`, do plugin, e `Loaded`, do CPS.
2. `Luz encontrada: …`, com os valores originais da luz, quando uma fase carrega. No menu inicial do jogo ela pode não aparecer.
3. `Unloaded`, ao fechar o jogo ou desligar o plugin.

Diga o que faltou e explique cada `[warn]` e `[error]` pelo código em `src/character_light.cpp`. Se o plugin foi recusado, o CPS escreve o motivo; a seção "Loading" de `.tools/CPS-SDK/SDK.md` lista os casos.
