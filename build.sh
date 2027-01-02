#!/usr/bin/env bash
# Compila o plugin e o teste com o zig, roda o teste e empacota: build/character_light.cps
#   ./build.sh            no WSL. Empacotar precisa do cps_pack.exe, que vem no zip do SDK do CPS, baixado do Nexus
#   ./build.sh --testar   só compila e testa, com o que está no git. É o que o GitHub roda, no Git Bash do Windows
# O caminho do zip pode vir em CPS_SDK_ZIP.
set -euo pipefail
cd "$(dirname "$0")"
pack=1
case "${1:-}" in
    "") ;;
    --testar) pack= ;;
    *) echo "Não conheço a opção $1. Use ./build.sh ou ./build.sh --testar." >&2; exit 2 ;;
esac
sdk=third_party/cps-sdk
case "$(uname -s)" in
    Linux) python=python3 venv_python=.tools/venv/bin/python windows_path="wslpath -w" ;;
    *) python=python venv_python=.tools/venv/Scripts/python.exe windows_path="cygpath -w" ;;
esac
if [ ! -x "$venv_python" ]; then
    "$python" -m venv .tools/venv
    "$venv_python" -m pip install -q ziglang==0.14.1
fi
mkdir -p .tools/include build/obj build/character_light
# O SDK escreve <Windows.h>, e no Linux o nome precisa ser igual. No Windows, este arquivo incluiria a si mesmo.
if [ "$(uname -s)" = Linux ]; then
    echo '#include <windows.h>' > .tools/include/Windows.h
fi
cxx() {
    "$venv_python" -m ziglang c++ -target x86_64-windows-gnu -std=c++20 -O2 -DUNICODE -D_UNICODE -DNOMINMAX \
        -DWIN32_LEAN_AND_MEAN -isystem "$sdk/include" -isystem "$sdk/cpp" -isystem "$sdk/third_party" \
        -isystem .tools/include -Wall -Wextra "$@"
}
# Compila tudo sempre: o cache do zig já pula o que não mudou, e ele percebe também um cabeçalho mudado.
pids=()
for f in src/character_light.cpp src/log.cpp tests/harness.cpp "$sdk/cpp/common.cpp" "$sdk/cpp/ue/ue.cpp"; do
    cxx -c "$f" -o "build/obj/$(basename "$f" .cpp).o" & pids+=($!)
done
for p in "${pids[@]}"; do wait "$p"; done
cxx -shared -s build/obj/{character_light,log,common,ue}.o -o build/character_light/character_light.dll
cxx build/obj/harness.o -o build/harness.exe
build/harness.exe "$($windows_path build/character_light/character_light.dll)"
[ "$pack" ] || exit 0

# O THIRD_PARTY_NOTICES.md cita o que a DLL embute do SDK e do ziglang: conferir ao trocar a versão de um deles.
cp plugin.toml LICENSE THIRD_PARTY_NOTICES.md build/character_light/
packer=.tools/CPS-SDK/bin/cps_pack.exe
if [ ! -f "$packer" ]; then
    zip="${CPS_SDK_ZIP:-$(ls "/mnt/d/Modding/Stellar Blade/Downloads/CPS SDK "*.zip | tail -1)}"
    unzip -q "$zip" -d .tools
fi
chmod +x "$packer" # o zip não guarda essa permissão
(cd build && "../$packer" character_light character_light.cps)
