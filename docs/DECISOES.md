# Decisões

O que foi decidido e por quê, para não voltar à discussão sem um motivo novo. Uma decisão que muda outra diz o número dela.

| # | Fase | Decisão | Motivo |
|---|---|---|---|
| 1 | — | O trabalho dos agentes segue um processo escrito: o [AGENTS.md](../AGENTS.md), a [SPEC.md](SPEC.md), a [RUBRIC.md](RUBRIC.md) em três camadas, a segunda respondida por um agente que não escreveu o código, e o [FALHAS.md](FALHAS.md) | O teste roda com um motor de mentira numa thread só. Um erro de thread ou de memória passa por ele e fecha o jogo de quem instalou |
| 2 | — | A parte MIT do SDK do CPS 1.2.0 fica no git, em `third_party/cps-sdk/`. O `cps_pack.exe` não, e por isso o GitHub compila e testa, mas não empacota | O SDK só sai no Nexus, e sem ele o GitHub não teria como compilar. A licença não cobre o `cps_pack.exe`, e o repositório é público |
| 3 | — | O agente só grava na pasta do jogo e na dos mods, `/mnt/d/Games/Stellar Blade` e `/mnt/d/Modding/Stellar Blade`, com o OK do usuário. Release e tag também pedem. O `/instalar` já é o OK para copiar o `.cps` | São arquivos da pessoa, fora do git, e uma versão publicada pode já ter sido baixada |
| 4 | — | A falta do teste no jogo não impede o merge. Vira pendência no [PLANO.md](PLANO.md#ver-no-jogo) e barra a release | O merge não chega a ninguém, e a release chega. Dá para testar várias mudanças numa partida só |
| 5 | — | O OK do usuário na conversa basta para o merge: o `gh pr merge` não pede outra confirmação | A regra da `main` no GitHub exige o **Testes OK** e um PR, também do administrador. O GitHub não sabe se houve o OK: quem garante isso é a regra do [AGENTS.md](../AGENTS.md#fluxo-de-trabalho-no-git) |
| 6 | — | O `THIRD_PARTY_NOTICES.md` passa pelo revisor e pelos testes, ao contrário dos outros `.md` da raiz | Ele vai dentro do `.cps`, e é o que cumpre as licenças do que a DLL embute |
| 7 | — | O projeto tem uma skill de publicação, a `/release`. Um roteiro de teste no jogo fica para quando os passos se repetirem | A 1.0.0 saiu à mão, sem changelog, e uma versão publicada não volta |
| 8 | — | A página do plugin fica só em Plugins, sem ícone na barra lateral | Com o ícone, o Esc do menu do CPS voltava sempre para ela, qualquer que fosse a página aberta. Nenhum outro plugin instalado usava a barra. O preço é um clique a mais para chegar aos ajustes |
