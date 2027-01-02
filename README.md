# Character Light Control para o CPS

Plugin do CPS (Custom Plugin System) para Stellar Blade que liga, desliga e ajusta a luz que ilumina a EVE.
Faz o que o script CharacterLightControl do UE4SS fazia, pelo menu do CPS, em Plugins > Character Light Control.
A única tecla é o F9 (ligar ou desligar), que pode ser trocada em Settings > Modify Hotkeys.

- **Compilar e testar:** `./build.sh`, no WSL. O resultado é `build/character_light.cps`. Para empacotar, precisa do SDK
  do CPS (página do CPS no Nexus); o caminho do zip pode vir em `CPS_SDK_ZIP`. Sem o SDK, `./build.sh --testar` compila
  e testa.
- **Instalar:** copiar o `.cps` para `SB/Binaries/Win64/CPS/Plugins`, com o jogo fechado.
- **Desligar o script do UE4SS:** os dois mexem na mesma luz. O plugin avisa se o script estiver ligado.
- **Configuração:** `CPS/Configs/CharacterLightControl/settings.json`.

O teste (`tests/harness.cpp`) carrega a DLL fora do jogo, com um motor e um CPS de mentira.

Duas diferenças em relação ao script: a cor aplicada é exatamente a escolhida (o script a clareava), e descarregar
o plugin devolve a luz original do jogo.

O que mudou em cada versão está no [CHANGELOG.md](CHANGELOG.md). Quem for mudar o código começa pelo [AGENTS.md](AGENTS.md).
