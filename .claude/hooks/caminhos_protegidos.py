"""Pede a confirmação do usuário antes de uma chamada que mudaria um caminho protegido. Ler continua livre.

Os caminhos ficam em .claude/protegidos.json, cada um com o motivo, que aparece na pergunta:

    {"caminhos": [{"caminho": "/srv/producao", "motivo": "É o site no ar."}]}

Valem caminhos absolutos, com ~ ou relativos à raiz do projeto. Um comando que cita um deles só passa direto se todos os
programas daquele trecho estão em LEITORES: um programa desconhecido pergunta. O que ele não vê é um programa que grave lá
por conta própria, sem o caminho no comando. Conferir depois de mudar: python3 .claude/hooks/caminhos_protegidos_test.py
"""
import json
import os
import re
import sys

LEITORES = {"[", "[[", "test", "ls", "cat", "head", "tail", "less", "stat", "file", "du", "df", "wc", "grep", "egrep", "rg", "echo", "printf", "diff",
            "cmp", "md5sum", "sha256sum", "cut", "tr", "sort", "uniq", "pwd", "cd", "tree", "realpath", "readlink", "basename", "dirname", "jq", "find"}
PREFIXOS = {"sudo", "env", "command", "time", "nice", "nohup", "then", "do", "else", "if", "while", "!", "{", "("}
# O find lê, mas com estas opções apaga, grava ou chama outro programa
FIND_GRAVA = re.compile(r"\s-(?:delete|exec|execdir|ok|okdir|fprint\w*|fls)\b")
SEPARADORES = re.compile(r"&&|\|\||[;\n]|(?<!>)&(?!>|\d)")
REDIRECIONA = re.compile(r"(?<![0-9&])>{1,2}|[1&]>{1,2}(?!&)")
INOFENSIVO = re.compile(r"\d?>{1,2}\s*(?:&\s*\d|/dev/null)|&>\s*/dev/null")


def raiz():
    return os.environ.get("CLAUDE_PROJECT_DIR") or os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def protegidos(pasta):
    """Cada caminho com o motivo. Uma lista ilegível tem de aparecer, e não deixar tudo passar."""
    with open(os.path.join(pasta, ".claude", "protegidos.json"), encoding="utf-8") as arquivo:
        return [(absoluto(c["caminho"], pasta), c["caminho"], c.get("motivo", "")) for c in json.load(arquivo)["caminhos"]]


def absoluto(caminho, pasta):
    return os.path.normpath(os.path.join(pasta, os.path.expanduser(caminho)))


def dentro(caminho, protegido):
    return any(c == protegido or c.startswith(protegido.rstrip("/") + "/") for c in (caminho, os.path.realpath(caminho)))


def citados(trecho, atual, lista):
    """Os protegidos que o trecho cita, ou todos os que contêm a pasta atual."""
    sem_aspas = re.sub(r"[\"']|\\(?=\s)", "", trecho).replace("${HOME}", "~").replace("$HOME", "~")
    palavras = [absoluto(p, atual) for p in re.split(r"[\s=:,()<>]+", sem_aspas) if p]
    for protegido in lista:
        caminho, escrito, _ = protegido
        casa = os.path.expanduser("~")
        formas = {caminho, caminho.replace(casa, "~", 1) if caminho.startswith(casa + "/") else caminho, escrito if os.path.isabs(escrito) else caminho}
        if dentro(atual, caminho) or any(dentro(p, caminho) for p in palavras) or any(re.search(re.escape(f) + r"(?![\w.-])", sem_aspas) for f in formas):
            yield protegido


def so_le(trecho):
    palavras = trecho.split()
    while palavras and (palavras[0] in PREFIXOS or re.match(r"\w+=", palavras[0])):
        palavras.pop(0)
    if REDIRECIONA.search(INOFENSIVO.sub("", trecho)):
        return False
    programa = os.path.basename(palavras[0].strip("({\"'")) if palavras else "echo"
    return programa in LEITORES and not (programa == "find" and FIND_GRAVA.search(trecho)) and "$(" not in trecho and "`" not in trecho


def executa(trecho):
    """Se ele recebe nomes ou comandos pelo pipe e faz com eles algo além de ler. O trecho de antes não mostra isso."""
    palavras = [p for p in trecho.split() if p != "sudo"]
    if not palavras or palavras[0] != "xargs":
        return bool(palavras) and palavras[0] in {"parallel", "bash", "sh", "zsh", "while"}
    resto = [p for p in palavras[1:] if not re.match(r"-|\d+$|\{\}$", p)]
    return not resto or os.path.basename(resto[0]) not in LEITORES


def comando(texto, atual, lista):
    for trecho in SEPARADORES.split(texto):
        # Depois de um cd, os caminhos relativos do resto do comando partem da pasta nova
        mudou = re.match(r"\s*cd\s+(\"[^\"]+\"|'[^']+'|(?:\\.|\S)+)", trecho)
        partes = trecho.split("|")
        for i, parte in enumerate(partes):
            for protegido in citados(parte, atual, lista):
                if not so_le(parte) or any(executa(p) for p in partes[i + 1:]):
                    return protegido
        if mudou:
            atual = absoluto(re.sub(r"[\"']|\\(?=\s)", "", mudou[1]).replace("$HOME", "~"), atual)
    return None


def perguntar(chamada, pasta):
    entrada, atual = chamada.get("tool_input") or {}, chamada.get("cwd") or pasta
    lista = protegidos(pasta)
    if chamada.get("tool_name") in {"Edit", "Write", "NotebookEdit"}:
        alvo = absoluto(entrada.get("file_path") or entrada.get("notebook_path") or "", atual)
        achado = next((p for p in lista if dentro(alvo, p[0])), None)
    else:
        achado = comando(entrada.get("command") or "", atual, lista)
    return f"Isto pode mudar {achado[1]}, que é protegido. {achado[2]}".strip() if achado else None


def responder(chamada, pasta):
    try:
        motivo = perguntar(chamada, pasta)
    except (OSError, ValueError, KeyError, TypeError) as e:
        motivo = f"Não consegui ler .claude/protegidos.json ({e}), e por isso não sei se isto muda um caminho protegido."
    return motivo and {"hookSpecificOutput": {"hookEventName": "PreToolUse", "permissionDecision": "ask", "permissionDecisionReason": motivo}}


if __name__ == "__main__":
    if resposta := responder(json.load(sys.stdin), raiz()):
        print(json.dumps(resposta))
