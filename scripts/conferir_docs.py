"""Confere os documentos que as pessoas e os agentes seguem. Um link quebrado ou um cenário sem teste passaria despercebido.

    python3 scripts/conferir_docs.py        sai com 1 se algo está errado

O que confere: os links dos .md, o teste que cada cenário da spec cita, as falhas já resolvidas que ficaram no FALHAS.md,
os hooks do settings.json, o que sobrou dos modelos do harness e se o resultado único do GitHub depende de todos os jobs.
"""
import json
import re
import subprocess
import sys
from pathlib import Path

RAIZ = Path(__file__).resolve().parent.parent
RESULTADO = "Testes OK"
SPEC, PLANO, FALHAS = "docs/SPEC.md", "docs/PLANO.md", "docs/FALHAS.md"
IGNORADAS = ()  # pastas com documentos de terceiros, como "vendor/"

BLOCO = re.compile(r"^(```|~~~).*?^\1", re.M | re.S)
LINK = re.compile(r"\]\(<?([^)>\s]+)>?(?:\s+\"[^\"]*\")?\)")
TITULO = re.compile(r"^#{1,6} +(.+?)\s*#*$", re.M)
CENARIO = re.compile(r"^\*\*Cenário: (?P<nome>[^*\n]+)\*\*(?P<corpo>.*?)(?=^\*\*Cenário: |^#|\Z)", re.M | re.S)
TESTE = re.compile(r"^- Testes?:(.*(?:\n  .*)*)", re.M)
TENTATIVA = re.compile(r"^### (?P<fase>F\d+)(?:, etapa (?P<etapa>\d+))?, tentativa \d+", re.M)
SOBRA = re.compile(r"<<[A-Z][A-Z_]+>>")


class Projeto:
    def __init__(self, raiz):
        self.raiz = Path(raiz)
        r = subprocess.run(["git", "-c", "core.quotePath=false", "ls-files", "-co", "--exclude-standard"], cwd=raiz,
                           capture_output=True, text=True, encoding="utf-8", check=True)
        self.arquivos = [f for f in r.stdout.splitlines() if not f.startswith(IGNORADAS or "\0") and (self.raiz / f).is_file()]

    def texto(self, nome):
        caminho = self.raiz / nome
        return caminho.read_text(encoding="utf-8", errors="replace") if caminho.is_file() else ""

    def documentos(self):
        return [f for f in self.arquivos if f.endswith(".md")]


def ancoras(texto):
    """Os endereços que o GitHub dá aos títulos: minúsculas, sem pontuação e com hífens no lugar dos espaços."""
    nomes = set()
    for titulo in TITULO.findall(BLOCO.sub("", texto)):
        titulo = re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", titulo).strip().lower()
        base = "".join(c for c in titulo if c.isalnum() or c in " -_").replace(" ", "-")
        nome, n = base, 0
        while nome in nomes:
            n += 1
            nome = f"{base}-{n}"
        nomes.add(nome)
    return nomes


def links(p):
    for doc in p.documentos():
        texto = re.sub(r"`[^`\n]*`", "", BLOCO.sub("", p.texto(doc)))
        for alvo in LINK.findall(texto):
            if re.match(r"[a-z][a-z0-9+.-]*:|//|/", alvo, re.I):
                continue
            caminho, _, ancora = alvo.partition("#")
            destino = (p.raiz / doc).parent / caminho.replace("%20", " ") if caminho else p.raiz / doc
            if not destino.exists():
                yield f"{doc}: {alvo} não existe"
            elif ancora and destino.suffix == ".md" and ancora not in ancoras(destino.read_text(encoding="utf-8", errors="replace")):
                yield f"{doc}: {alvo} aponta para um título que não existe"


def existe_teste(p, citado, codigo):
    """O teste pode ser citado pelo arquivo, pelo nome ou pelos dois: a::b, Classe.metodo, arquivo › nome."""
    if citado in p.arquivos:
        return True
    arquivo, separador, nome = re.sub(r"\s+[›>]\s+", "::", citado).partition("::")
    if separador and arquivo in p.arquivos:
        return all(parte in p.texto(arquivo) for parte in nome.split("::"))
    partes = [citado] if " " in citado else re.split(r"::|[.#]", citado)
    return any(all(parte in texto for parte in partes) for texto in codigo)


def cenarios(p):
    """Só se confere que o teste existe. Se ele cobre mesmo o cenário, quem diz é o revisor."""
    texto = p.texto(SPEC)
    codigo = [p.texto(f) for f in p.arquivos if "test" in f.lower() or "spec" in f.lower() if not f.endswith(".md")]
    for cenario in CENARIO.finditer(BLOCO.sub("", texto)):
        nome, linha = cenario["nome"].strip(), TESTE.search(cenario["corpo"])
        citados = re.findall(r"`([^`]+)`", linha[1]) if linha else []
        if not citados and not (linha and re.match(r"\s*a escrever\b", linha[1])):
            yield f"{SPEC}: o cenário \"{nome}\" não cita nenhum teste"
        for citado in citados:
            if not existe_teste(p, citado, codigo):
                yield f"{SPEC}: o cenário \"{nome}\" cita {citado}, que não existe"


def a_escrever(p):
    return [c["nome"].strip() for c in CENARIO.finditer(BLOCO.sub("", p.texto(SPEC))) if re.search(r"^- Testes?:\s*a escrever\b", c["corpo"], re.M)]


def falhas(p):
    """O FALHAS.md é lido inteiro antes de cada mudança, e por isso só tem o que está em aberto."""
    texto, plano = BLOCO.sub("", p.texto(FALHAS)), p.texto(PLANO)
    for linha in texto.splitlines():
        if "*Hoje:*" in linha:
            yield f"{FALHAS}: já foi tratada, e o lugar dela é o FALHAS_TRATADAS.md: {linha[:80]}"
    for tentativa in TENTATIVA.finditer(texto):
        fase = re.search(rf"^### {tentativa['fase']}\b.*?(?=^### |\Z)", plano, re.M | re.S)
        if not fase:
            yield f"{FALHAS}: {tentativa[0][4:]} é de uma fase que não está no {PLANO}"
        elif tentativa["etapa"] and re.search(rf"^- \[x\] {tentativa['etapa']}\. ", fase[0], re.M):
            yield f"{FALHAS}: {tentativa[0][4:]} é de uma etapa já pronta no {PLANO}"
        elif "- [" in fase[0] and "- [ ]" not in fase[0]:
            yield f"{FALHAS}: {tentativa[0][4:]} é de uma fase já pronta no {PLANO}"


def sobras(p):
    for f in p.arquivos:
        if f.endswith((".md", ".yml", ".yaml", ".json")) and (achado := SOBRA.search(p.texto(f))):
            yield f"{f}: falta preencher {achado[0]}"


def hooks(p):
    """Um hook que não existe não barra nada, e ninguém percebe."""
    nome = ".claude/settings.json"
    if not (texto := p.texto(nome)):
        return
    try:
        eventos = json.loads(texto).get("hooks", {})
    except ValueError as e:
        yield f"{nome}: não é um JSON válido ({e})"
        return
    for hook in (h for grupos in eventos.values() for g in grupos for h in g.get("hooks", [])):
        for citado in re.findall(r"\.claude/hooks/[\w./-]+", " ".join([hook.get("command", ""), *hook.get("args", [])])):
            if not (p.raiz / citado).is_file():
                yield f"{nome}: {citado} não existe"


def resultado_unico(p):
    """O job que a regra da branch principal exige tem de sair em todo PR e depender de todos os outros."""
    for f in p.arquivos:
        if not re.match(r"\.github/workflows/.*\.ya?ml$", f) or not re.search(rf"^    name: [\"']?{re.escape(RESULTADO)}[\"']?\s*$", p.texto(f), re.M):
            continue
        texto = re.sub(r"^\s*#.*\n", "", p.texto(f), flags=re.M)
        gatilho, _, jobs = texto.partition("\njobs:")
        if re.search(r"^    (?:paths|paths-ignore|branches-ignore):", gatilho, re.M) or not re.search(r"\bpull_request\b", gatilho):
            yield f"{f}: o {RESULTADO} tem de sair em todo PR, sem filtro; sem ele, o PR fica preso"
        partes = {m[1]: m[2] for m in re.finditer(r"^  ([\w-]+):[ ]*\n(.*?)(?=^  [\w-]+:[ ]*\n|\Z)", jobs, re.M | re.S)}
        final = next(j for j, corpo in partes.items() if RESULTADO in corpo and re.search(rf"^    name: .*{re.escape(RESULTADO)}", corpo, re.M))
        depende = re.search(r"^    needs:(.*(?:\n      .*)*)", partes[final], re.M)
        fora = partes.keys() - {final} - set(re.findall(r"[\w-]+", depende[1] if depende else ""))
        if fora:
            yield f"{f}: o {RESULTADO} não depende de {', '.join(sorted(fora))}, que pode falhar sem barrar nada"
        if not re.search(r"^    if: .*always\(\)", partes[final], re.M):
            yield f"{f}: sem if: always(), o {RESULTADO} é pulado quando um job falha, e o GitHub aceita um pulado"


def conferir(raiz):
    p = Projeto(raiz)
    return [problema for parte in (links, cenarios, falhas, sobras, hooks, resultado_unico) for problema in parte(p)], a_escrever(p)


if __name__ == "__main__":
    problemas, faltam = conferir(RAIZ)
    print("\n".join(problemas) if problemas else "Documentos conferidos: nada errado.")
    if faltam:
        print(f"Cenários com o teste a escrever: {'; '.join(faltam)}")
    sys.exit(bool(problemas))
