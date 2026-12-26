#!/usr/bin/env bash
# Compila, testa e copia o plugin para o jogo. Com "log", mostra o que ele escreveu na última vez que o jogo abriu.
# A pasta do jogo pode vir em STELLAR_BLADE_DIR.
set -euo pipefail
cd "$(dirname "$0")/../../.."
win64="${STELLAR_BLADE_DIR:-/mnt/d/Games/Stellar Blade}/SB/Binaries/Win64"
plugins="$win64/CPS/Plugins"
installed="$plugins/character_light.cps"

fail() {
    echo "$1" >&2
    exit 1
}

[ -d "$plugins" ] || fail "Não achei $plugins. O CPS está instalado? Outra pasta do jogo pode vir em STELLAR_BLADE_DIR."

if [ "${1:-}" = log ]; then
    [ -f "$installed" ] || fail "O plugin não está instalado."
    [ "$win64/CPS/CPS.log" -nt "$installed" ] || fail "O jogo não foi aberto desde a última instalação."
    # Sem a lista de DLLs carregadas, que também cita o plugin
    grep -aF character_light "$win64/CPS/CPS.log" | grep -avF 'CPS\Cache\' || fail "O CPS.log não cita o plugin."
    exit
fi

# Se o teste falha, o .cps do build anterior continua em build/: por isso só se copia depois de um build que passou.
./build.sh | grep -v -e '^  ok  ' -e '^       \[log' || fail "O build falhou. Nada foi copiado."

running=$(tasklist.exe /FI "IMAGENAME eq SB-Win64-Shipping.exe") || fail "Não deu para saber se o jogo está aberto. Nada foi copiado."
if grep -qaiF SB-Win64-Shipping <<<"$running"; then
    fail "O jogo está aberto. Nada foi copiado."
fi

cp build/character_light.cps "$installed"
cmp build/character_light.cps "$installed"
echo "Instalado em $installed"

if [ -d "$plugins/character_light" ]; then
    echo "AVISO: o CPS vai usar a pasta $plugins/character_light, e não o .cps."
fi
if [ -e "$win64/ue4ss/Mods/CharacterLightControl/enabled.txt" ]; then
    echo "AVISO: o script CharacterLightControl do UE4SS está ligado e mexe na mesma luz."
fi
