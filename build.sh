#!/usr/bin/env bash
# Compila o plugin e o teste no WSL, roda o teste e empacota: build/character_light.cps
# Precisa do SDK do CPS (o .zip baixado do Nexus, ou o caminho dele em CPS_SDK_ZIP).
set -euo pipefail
cd "$(dirname "$0")"
zip="${CPS_SDK_ZIP:-$(ls "/mnt/d/Modding/Stellar Blade/Downloads/CPS SDK "*.zip | tail -1)}"
sdk=.tools/CPS-SDK
[ -d "$sdk" ] || unzip -q "$zip" -d .tools
chmod +x "$sdk/bin/cps_pack.exe" # o zip não guarda essa permissão
if [ ! -x .tools/venv/bin/python ]; then
    python3 -m venv .tools/venv
    .tools/venv/bin/pip install -q ziglang==0.14.1
fi
# O SDK escreve <Windows.h>, e no Linux o nome precisa ser igual.
mkdir -p .tools/include build/obj build/character_light
echo '#include <windows.h>' > .tools/include/Windows.h
cxx() {
    .tools/venv/bin/python -m ziglang c++ -target x86_64-windows-gnu -std=c++20 -O2 -DUNICODE -D_UNICODE -DNOMINMAX \
        -DWIN32_LEAN_AND_MEAN -isystem "$sdk/include" -isystem "$sdk/cpp" -isystem "$sdk/third_party" \
        -isystem .tools/include -Wall -Wextra "$@"
}
pids=()
for f in src/character_light.cpp src/log.cpp tests/harness.cpp "$sdk/cpp/common.cpp" "$sdk/cpp/ue/ue.cpp"; do
    o="build/obj/$(basename "$f" .cpp).o"
    if [ "$f" -nt "$o" ]; then cxx -c "$f" -o "$o" & pids+=($!); fi
done
for p in "${pids[@]}"; do wait "$p"; done
cxx -shared -s build/obj/{character_light,log,common,ue}.o -o build/character_light/character_light.dll
cxx build/obj/harness.o -o build/harness.exe
# O THIRD_PARTY_NOTICES.md cita o que a DLL embute do SDK e do ziglang: conferir ao trocar a versão de um deles.
cp plugin.toml LICENSE THIRD_PARTY_NOTICES.md build/character_light/
build/harness.exe "$(wslpath -w build/character_light/character_light.dll)"
(cd build && "../$sdk/bin/cps_pack.exe" character_light character_light.cps)
