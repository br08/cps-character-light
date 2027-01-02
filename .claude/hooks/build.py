"""Compila e testa o plugin quando o Claude vai encerrar, se algo mudou desde o último build que passou.

O build.sh só empacota depois que o teste passa, então a data do .cps diz até quando o código foi conferido.
Se falhar, o Claude recebe o erro e continua. Se falhar de novo logo depois, ele encerra e o aviso vai para o usuário.
"""
import json
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PACKAGE = ROOT / "build/character_light.cps"


def changed():
    packed = ("build.sh", "plugin.toml", "LICENSE", "THIRD_PARTY_NOTICES.md")
    sources = [*(ROOT / name for name in packed), *(f for folder in ("src", "tests", "third_party") for f in ROOT.glob(f"{folder}/**/*"))]
    return not PACKAGE.exists() or any(s.stat().st_mtime > PACKAGE.stat().st_mtime for s in sources)


def build():
    """O que o build.sh disse, sem as conferências que passaram, ou None se deu tudo certo."""
    run = subprocess.run(["./build.sh"], cwd=ROOT, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                         encoding="utf-8", errors="replace")
    if run.returncode == 0:
        return None
    lines = [line for line in run.stdout.splitlines() if not line.startswith(("  ok  ", "       [log"))]
    return "\n".join(lines[:80])


def main():
    call = json.load(sys.stdin)
    if not changed():
        return None
    if not (ROOT / ".tools/venv").exists():  # numa cópia nova, o primeiro build baixa o compilador
        return {"systemMessage": "O código mudou e não foi testado: falta preparar o .tools. Rode ./build.sh uma vez."}
    error = build()
    if error is None:
        return {"systemMessage": "O plugin compilou e passou no teste."}
    if call.get("stop_hook_active"):
        return {"systemMessage": f"O ./build.sh continua falhando:\n{error}"}
    return {"decision": "block",
            "reason": "O ./build.sh falhou. Se foi pelo que você mudou, corrija e rode-o de novo. Se foi por uma mudança do "
                      f"usuário, não mexa nela: diga a ele o que falhou.\n\n{error}"}


if answer := main():
    print(json.dumps(answer))
