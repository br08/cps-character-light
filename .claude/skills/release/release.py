"""Confere e ensaia uma versão antes de publicar, e confere o que foi publicado. Não publica nada.

    python3 .claude/skills/release/release.py ensaiar    sai com 1 se algo impede a versão; senão compila, testa e empacota
    python3 .claude/skills/release/release.py conferir   baixa a versão publicada e a compara com a do ensaio

O número da versão sai só do plugin.toml. O ensaio deixa em build/release/ as notas e o resumo do que foi conferido.
Conferir depois de mudar: python3 .claude/skills/release/release_test.py
"""
import hashlib
import json
import re
import subprocess
import sys
import tempfile
import tomllib
import zipfile
from datetime import date
from pathlib import Path

RAIZ = Path(__file__).resolve().parents[3]
PACOTE = "build/character_light.cps"
NOTAS, RESUMO = "build/release/notas.md", "build/release/resumo.json"
DENTRO = {"plugin.toml", "character_light.dll", "LICENSE", "THIRD_PARTY_NOTICES.md"}
INSTALAR = """
## Instalação

1. Tenha o CPS (Custom Plugin System) {cps} ou mais novo instalado.
2. Com o jogo fechado, copie `character_light.cps` para `SB/Binaries/Win64/CPS/Plugins`, na pasta do jogo.
3. Se você usa o script CharacterLightControl do UE4SS, desligue-o: os dois mexem na mesma luz.

As configurações ficam em `CPS/Configs/CharacterLightControl/settings.json`, e uma versão nova as mantém.
"""


def git(raiz, *args):
    r = subprocess.run(["git", *args], cwd=raiz, capture_output=True, text=True, encoding="utf-8")
    if r.returncode:
        raise SystemExit(f"git {' '.join(args)} falhou: {r.stderr.strip()}")
    return r.stdout.strip()


def numeros(versao):
    return tuple(int(n) for n in versao.removeprefix("v").split("."))


def secao(changelog, versao):
    """A data e o texto da versão no CHANGELOG.md, ou None."""
    m = re.search(rf"^## {re.escape(versao)} — (\d{{4}}-\d\d-\d\d)\n(.*?)(?=^## |\Z)", changelog, re.M | re.S)
    return m and (m[1], m[2].strip())


def pendentes(plano):
    """O que falta ver no jogo. Sem a seção não dá para saber, e isso também impede."""
    m = re.search(r"^### Ver no jogo\n(.*?)(?=^#{1,3} |\Z)", plano, re.M | re.S)
    if not m:
        return ['o docs/PLANO.md não tem mais a seção "Ver no jogo"']
    return [f"falta ver no jogo: {linha}" for linha in re.findall(r"^\s*[-*] \[ \] *(.*)", m[1], re.M)]


def impedimentos(raiz):
    """Tudo o que impede a versão, de uma vez."""
    plugin = tomllib.loads((raiz / "plugin.toml").read_text(encoding="utf-8"))
    versao, tag = plugin["version"], f"v{plugin['version']}"
    if not re.fullmatch(r"\d+\.\d+\.\d+", versao):
        return [f"a versão do plugin.toml, {versao}, não está no formato 1.2.3"]
    git(raiz, "fetch", "-q", "origin", "main")
    achados = []
    if git(raiz, "status", "--porcelain"):
        achados.append("há mudanças sem commit")
    if git(raiz, "rev-parse", "HEAD") != git(raiz, "rev-parse", "origin/main"):
        achados.append("este commit não é o da origin/main: a versão sai da main, depois do merge")
    # As tags daqui podem estar atrasadas: valem as do GitHub, e também as que só existem aqui
    tags = set(re.findall(r"refs/tags/(v\d+\.\d+\.\d+)$", git(raiz, "ls-remote", "--tags", "origin"), re.M))
    tags |= set(re.findall(r"^v\d+\.\d+\.\d+$", git(raiz, "tag"), re.M))
    if tag in tags:
        achados.append(f"a tag {tag} já existe: mude a version do plugin.toml")
    elif tags and numeros(tag) < max(map(numeros, tags)):
        achados.append(f"a {tag} é menor que a última, {max(tags, key=numeros)}")
    texto = secao((raiz / "CHANGELOG.md").read_text(encoding="utf-8"), versao)
    if not texto:
        achados.append(f'o CHANGELOG.md não tem a seção "## {versao} — AAAA-MM-DD"')
    else:
        try:
            if date.fromisoformat(texto[0]) > date.today():
                achados.append(f"a data da {versao} no CHANGELOG.md está no futuro")
        except ValueError:
            achados.append(f"a data da {versao} no CHANGELOG.md não existe: {texto[0]}")
        if not re.search(r"^[-*] ", texto[1], re.M):
            achados.append(f"a seção da {versao} no CHANGELOG.md não lista nenhuma mudança")
    return achados + pendentes((raiz / "docs/PLANO.md").read_text(encoding="utf-8"))


def resumo_de(arquivo):
    return hashlib.sha256(Path(arquivo).read_bytes()).hexdigest()


def conferir_pacote(pacote, versao):
    with zipfile.ZipFile(pacote) as z:
        nomes, dentro = set(z.namelist()), tomllib.loads(z.read("plugin.toml").decode("utf-8"))["version"]
    if nomes != DENTRO:
        raise SystemExit(f"O .cps tem {sorted(nomes)}, e deveria ter {sorted(DENTRO)}.")
    if dentro != versao:
        raise SystemExit(f"O .cps é da versão {dentro}, e não da {versao}.")


def ensaiar(raiz):
    if achados := impedimentos(raiz):
        raise SystemExit("A versão não pode sair:\n" + "\n".join(f"- {a}" for a in achados))
    r = subprocess.run(["./build.sh"], cwd=raiz, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                       encoding="utf-8", errors="replace")
    if r.returncode:
        raise SystemExit(f"O ./build.sh falhou:\n{r.stdout[-4000:]}")
    plugin = tomllib.loads((raiz / "plugin.toml").read_text(encoding="utf-8"))
    versao = plugin["version"]
    conferir_pacote(raiz / PACOTE, versao)
    (raiz / NOTAS).parent.mkdir(parents=True, exist_ok=True)
    _, texto = secao((raiz / "CHANGELOG.md").read_text(encoding="utf-8"), versao)
    (raiz / NOTAS).write_text(texto + "\n" + INSTALAR.format(cps=plugin["min_cps_version"]), encoding="utf-8")
    dados = {"tag": f"v{versao}", "commit": git(raiz, "rev-parse", "HEAD"), "sha256": resumo_de(raiz / PACOTE)}
    (raiz / RESUMO).write_text(json.dumps(dados, indent=2) + "\n", encoding="utf-8")
    print(f"Pronta para sair: {dados['tag']}\ncommit {dados['commit']}\n{PACOTE}, sha256 {dados['sha256']}\n\n{(raiz / NOTAS).read_text(encoding='utf-8')}")


def conferir(raiz):
    if not (raiz / RESUMO).exists():
        raise SystemExit("Não há ensaio com que comparar: o build/release/ não existe.")
    dados = json.loads((raiz / RESUMO).read_text(encoding="utf-8"))
    tag = dados["tag"]
    no_github = re.findall(rf"^(\w+)\s+refs/tags/{re.escape(tag)}(?:\^\{{\}})?$", git(raiz, "ls-remote", "--tags", "origin"), re.M)
    if dados["commit"] not in no_github:
        raise SystemExit(f"A tag {tag} no GitHub aponta para {no_github or 'nada'}, e não para {dados['commit']}.")
    with tempfile.TemporaryDirectory() as pasta:
        r = subprocess.run(["gh", "release", "download", tag, "--pattern", "character_light.cps", "--dir", pasta], cwd=raiz, capture_output=True, text=True)
        if r.returncode:
            raise SystemExit(f"Não consegui baixar a {tag}: {r.stderr.strip()}")
        if (baixado := resumo_de(Path(pasta) / "character_light.cps")) != dados["sha256"]:
            raise SystemExit(f"O .cps publicado não é o do ensaio: {baixado}, e não {dados['sha256']}.")
    print(f"A {tag} está no GitHub, no commit {dados['commit'][:7]}, com o mesmo .cps do ensaio.")


if __name__ == "__main__":
    acoes = {"ensaiar": ensaiar, "conferir": conferir}
    if len(sys.argv) != 2 or sys.argv[1] not in acoes:
        raise SystemExit(__doc__)
    acoes[sys.argv[1]](RAIZ)
